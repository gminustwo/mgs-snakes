"""Builds the game's functions from a decompilation instead of from its machine code.

    decomp.py <decompilation> <gen dir of the release> [--files N] [--keep FILE] [--only FILE] [--clang CLANG]

The decompilation is this repository's decomp/ (or another folder like it: src/, include/, config/, tools/). clang turns its
C into LLVM's intermediate code for the console's processor; this program writes that as C++ functions with the
recompiled ones' interface (`void f_XXXXXXXX(Ctx&)`): the same guest memory, stack and registers at calls, so hooks, save
states, interrupts and functions that stay recompiled work with them unchanged.

Needs Python 3.8 and a clang with the PowerPC target.

Reads  <gen>/interface.txt (mgsrecomp): which registers the recompiled code hands to each function and reads after it.
       <gen>/linked.dol (mgsrecomp): the game's program with its module, from your disc.
       config/grades.json of the decompilation: how each function did in its checker; only those that passed are used.
       config/statics*.txt and accepted.txt of the decompilation: where variables without a name are, functions read by hand.
Writes <gen>/decomp_NN.cpp, <gen>/decomp.h (the functions replaced) and <gen>/decomp.txt (the ones kept, with the reason).
"""
import argparse
import bisect
import collections
import concurrent.futures as cf
import hashlib
import json
import os
import re
import struct
import subprocess
import sys

GOOD = ('matching', 'exact', 'equivalent', 'mocked', 'rounding')
DATA = 0x8F090000        # guest address of the constants the compiler made (runtime.h kDecompData)
DATA_MAX = 0x40000
PIPE = 0xCC008000


class Skip(Exception):
    """Something this program doesn't translate: the function stays recompiled."""


# ---- reading the intermediate code -----------------------------------------------------------------------------------
OPEN, CLOSE = '([{<', ')]}>'


def split_top(s, sep=','):
    out, depth, cur, quote = [], 0, [], False
    for ch in s:
        if ch == '"':
            quote = not quote
        if not quote:
            if ch in OPEN:
                depth += 1
            elif ch in CLOSE:
                depth -= 1
            elif ch == sep and depth == 0:
                out.append(''.join(cur).strip())
                cur = []
                continue
        cur.append(ch)
    last = ''.join(cur).strip()
    if last:
        out.append(last)
    return out


def balanced(s, i):
    """The end of the bracket that opens at s[i]."""
    depth, quote = 0, False
    for k in range(i, len(s)):
        ch = s[k]
        if ch == '"':
            quote = not quote
        if quote:
            continue
        if ch in OPEN:
            depth += 1
        elif ch in CLOSE:
            depth -= 1
            if depth == 0:
                return k + 1
    raise Skip('brackets')


NAME = r'(?:"[^"]*"|[-\w.$]+)'


def take_type(s):
    """(type, rest)"""
    s = s.lstrip()
    m = re.match(r'(?:void|ptr|float|double|half|i\d+|label|metadata|token|%' + NAME + r'|\.\.\.)', s)
    if m:
        t, rest = m[0], s[m.end():]
    elif s[0] in '[{<':
        e = balanced(s, 0)
        t, rest = s[:e], s[e:]
    else:
        raise Skip('type ' + s[:30])
    if rest.lstrip().startswith('(') and not rest.startswith(' (') and t != 'ptr':
        e = balanced(rest, 0)
        t, rest = t + rest[:e], rest[e:]
    return t, rest


CONST_OPS = ('getelementptr', 'inttoptr', 'ptrtoint', 'add', 'sub', 'trunc', 'bitcast', 'addrspacecast', 'xor')
LITERAL = re.compile(r'(?:%' + NAME + r'|@' + NAME + r'|[-+]?\d[\d.]*(?:e[-+]?\d+)?|f?0x[0-9A-Fa-f]+|[-+]?inf|[-+]?[qs]?nan(?:\([^)]*\))?|true|false|null|'
                     r'undef|poison|zeroinitializer|splat)(?![\w(])')


def take_value(s):
    """The value at the start of s after any attributes: (text, attributes, rest)"""
    attrs = []
    s = s.lstrip()
    while s:
        if s[0] in '[{<' or s.startswith('c"'):
            e = s.index('"', 2) + 1 if s[0] == 'c' else balanced(s, 0)
            return s[:e], attrs, s[e:]
        m = re.match(r'f?0x[0-9A-Fa-f]+', s) or LITERAL.match(s)
        if m:
            if m[0] == 'splat':
                raise Skip('splat')
            return m[0], attrs, s[m.end():]
        m = re.match(r'([\w]+)', s)
        if not m:
            raise Skip('value ' + s[:40])
        w = m[1]
        if w in CONST_OPS:
            i = s.index('(')
            e = balanced(s, i)
            return s[:e], attrs, s[e:]
        s = s[m.end():]
        if s.startswith('('):
            e = balanced(s, 0)
            w, s = w + s[:e], s[e:]
        elif w == 'align':
            s = re.sub(r'^\s*\d+', '', s)
        attrs.append(w)
        s = s.lstrip()
    raise Skip('no value')


class Module:
    def __init__(self, text):
        self.types, self.globals, self.alias, self.fns, self.decl = {}, {}, {}, {}, {}
        self.size_memo = {}
        lines, i = text.split('\n'), 0
        while i < len(lines):
            ln = lines[i]
            i += 1
            if ln.startswith('%') and ' = type ' in ln:
                n, t = ln.split(' = type ', 1)
                self.types[n] = t.strip()
            elif ln.startswith('@'):
                m = re.match(r'@(' + NAME + r') = (.*)$', ln)
                name, body = m[1].strip('"'), m[2]
                a = re.search(r'\balias\b', body)
                if a and not re.search(r'\b(?:global|constant)\b', body[:a.start()]):
                    self.alias[name] = re.search(r'@(' + NAME + r')', body)[1].strip('"')
                    continue
                g = re.search(r'\b(global|constant)\s+', body)
                t, rest = take_type(body[g.end():])
                self.globals[name] = dict(external='external' in body[:g.start()].split(), constant=g[1] == 'constant', type=t,
                                          public=not {'internal', 'private'} & set(body[:g.start()].split()),
                                          init=rest.strip(), align=int((re.search(r'align (\d+)\s*(?:#\d+)?$', rest) or [0, 4])[1]))
            elif ln.startswith('define'):
                body = []
                while lines[i] != '}':
                    body.append(lines[i])
                    i += 1
                i += 1
                f = self.header(ln)
                f['body'] = body
                self.fns[f['name']] = f
            elif ln.startswith('declare'):
                try:
                    f = self.header(ln)
                except Skip:
                    continue
                self.decl[f['name']] = f

    def header(self, ln):
        m = re.search(r'@(' + NAME + r')\(', ln)
        head, at = ln[:m.start()], m.end() - 1
        e = balanced(ln, at)
        params, variadic = [], False
        for p in split_top(ln[at + 1:e - 1]):
            if p == '...':
                variadic = True
                continue
            t, rest = take_type(p)
            name = re.search(r'(%' + NAME + r')$', rest)
            params.append((t, name[1] if name else None, rest))
        ret = None
        words = re.sub(r'\w+\([^()]*\)', ' ', head).split()
        for w in reversed(words):
            if re.fullmatch(r'void|ptr|float|double|i\d+|%\S+|\S*[\]}>]', w):
                ret = w
                break
        if ret and ret[-1] in ']}>':
            k = min(x for x in (head.find('['), head.find('{'), head.find('<')) if x >= 0)
            ret = head[k:].strip()
        return dict(name=m[1].strip('"'), ret=ret, params=params, variadic=variadic, internal=' internal ' in head or ' private ' in head,
                    once='linkonce' in head, head=head)

    # -- types: (size, alignment), as the console's compiler lays them out
    def layout(self, t):
        if t not in self.size_memo:
            self.size_memo[t] = self._layout(t)
        return self.size_memo[t]

    def _layout(self, t):
        m = re.fullmatch(r'i(\d+)', t)
        if m:
            n = int(m[1])
            b = 1 if n <= 8 else 2 if n <= 16 else 4 if n <= 32 else 8
            return b, b
        if t in ('ptr', 'float'):
            return 4, 4
        if t == 'double':
            return 8, 8
        if t[0] == '%':
            return self.layout(self.types[t])
        if t[0] == '[':
            n, _, e = t[1:-1].partition(' x ')
            s, a = self.layout(e.strip())
            return int(n) * s, a
        if t[:2] == '<{' or t[0] == '{':
            packed = t[0] == '<'
            off, big = 0, 1
            for f in split_top(t[2:-2] if packed else t[1:-1]):
                s, a = self.layout(f)
                a = 1 if packed else a
                off, big = (off + a - 1) // a * a + s, max(big, a)
            return (off + big - 1) // big * big, big
        if t[0] == '<':
            n, _, e = t[1:-1].partition(' x ')
            s = int(n) * self.layout(e.strip())[0]
            p = 1
            while p < s:
                p *= 2
            return p, p
        raise Skip('layout of ' + t)

    def fields(self, t):
        if t[0] == '%':
            return self.fields(self.types[t])
        packed, out, off = t[0] == '<', [], 0
        for f in split_top(t[2:-2] if packed else t[1:-1]):
            s, a = self.layout(f)
            a = 1 if packed else a
            off = (off + a - 1) // a * a
            out.append((off, f))
            off += s
        return out

    def resolve(self, t):
        while t[0] == '%':
            t = self.types[t]
        return t


def number(v, t):
    """A float constant's value."""
    m = re.fullmatch(r'(f?)0x([0-9A-Fa-f]+)', v)
    if m:
        return struct.unpack('>f', int(m[2], 16).to_bytes(4, 'big'))[0] if m[1] and len(m[2]) <= 8 else \
            struct.unpack('>d', int(m[2], 16).to_bytes(8, 'big'))[0]
    if 'nan' in v or 'inf' in v:
        return float(re.sub(r'[qs]nan.*', 'nan', v))
    return 0.0 if v in ('zeroinitializer', 'undef', 'poison') else float(v)


CTYPE = {'i1': 'bool', 'i8': 'u8', 'i16': 'u16', 'i32': 'u32', 'i64': 'u64', 'ptr': 'u32', 'float': 'float', 'double': 'double',
         '<3 x float>': 'V3F', '<3 x i32>': 'V3I', '<4 x float>': 'V4F', '<4 x i32>': 'V4I'}


def ctype(t):
    if t in CTYPE:
        return CTYPE[t]
    m = re.fullmatch(r'i(\d+)', t)
    if m and int(m[1]) < 64:
        return 'u32' if int(m[1]) < 32 else 'u64'
    raise Skip('type ' + t)


def pieces(t):
    """[(offset, bits, how far left)] for a whole number whose bytes are not 1, 2, 4 or 8, such as i24; else nothing."""
    m = re.fullmatch(r'i(\d+)', t)
    n = (int(m[1]) + 7) // 8 if m else 1
    if n in (1, 2, 4, 8) or n > 8:
        return []
    out, at = [], 0
    for b in (4, 2, 1):
        if n - at >= b:
            out.append((at, 8 * b, 8 * (n - at - b)))
            at += b
    return out


def width(t):
    m = re.fullmatch(r'i(\d+)', t)
    if not m:
        raise Skip('width of ' + t)
    return int(m[1])


def wrap(e, t):
    """An integer result cut to its type's width."""
    n = width(t)
    return e if n in (32, 64) else f'u8({e})' if n == 8 else f'u16({e})' if n == 16 else f'(({e}) & 1)' if n == 1 else f'(({e}) & {(1 << n) - 1:#x}u)'


def signed(e, t):
    n = width(t)
    if n in (8, 16, 32, 64):
        return f's{n}({e})'
    return f'(s32(u32({e}) << {32 - n}) >> {32 - n})' if n < 32 else f'(s64(u64({e}) << {64 - n}) >> {64 - n})'


# ---- the decompilation's names ---------------------------------------------------------------------------------------
class Names:
    """The game's program with the decompilation's names, and what each unit calls things: most files have statics of their own,
    and copies of the headers' small functions."""

    def __init__(self, root):
        sys.path.insert(0, os.path.join(root, 'tools'))
        os.environ.setdefault('MGS_DOL', os.path.join(root, 'orig', 'linked.dol'))
        from dol import Game
        self.game = Game()
        self.guessed = set()    # (those need contents that agree)
        self.statics = {}       # {(file, function or -, variable): address}, where the decompilation worked it out
        # Those found by reading the game's code (statics_hand.txt). After the name: once:<address> for a static that the game sets
        # the first time its function runs (the address of the byte that says so), registers for one the game keeps in registers.
        self.once, self.registers = {}, set()
        for name in ('statics.txt', 'statics_hand.txt'):
            path = os.path.join(root, 'config', name)
            for ln in open(path, encoding='utf-8') if os.path.exists(path) else ():
                at, unit, fn, var, *q = ln.partition('#')[0].split() or [''] * 4
                if not at:
                    continue
                if q == ['registers']:
                    self.registers.add((unit, var))
                    continue
                self.statics[unit, fn, var] = int(at, 16)
                self.guessed.discard(int(at, 16))
                if q and q[0].startswith('once:'):
                    self.once[unit, fn, var] = int(q[0].partition(':')[2], 16)
                elif q:
                    self.guessed.add(int(at, 16))

    def learn(self, unit, module):
        """{symbol: address} for what a unit has or uses."""
        self.game.enter(unit)
        memo = {}
        for s in [*module.globals, *module.fns, *module.decl, *module.alias]:
            fn, dot, var = s.rpartition('.')
            if s.startswith('.'):
                memo[s] = None
            elif dot:       # a function's static variable
                memo[s] = self.game.own.get(var) if fn in module.fns else None
            else:
                memo[s] = self.game.find(s)
        return memo


# ---- one function ----------------------------------------------------------------------------------------------------
class Fn:
    def __init__(self, unit, f):
        self.u, self.m, self.f, self.out = unit, unit.m, f, []
        self.var, self.typ, self.direct = {}, {}, set()
        self.negated = {}       # values made by turning another one around: name -> what that one is
        self.frame, self.area, self.calls, self.slots = 0, 0, False, 0
        self.careful = unit.careful
        self.needs = set()      # functions of the unit called natively
        self.sites = None
        self.save = None        # where a function with a variable number of arguments keeps the registers it got

    # -- values
    def name(self, v):
        if v not in self.var:
            self.var[v] = 'v' + re.sub(r'\W', '_', v[1:].strip('"')) + ('' if re.fullmatch(r'%[\w]+', v) else f'_{len(self.var)}')
        return self.var[v]

    def const(self, v, t):
        """The number an integer or pointer constant is, or None."""
        if v in ('null', 'false', 'zeroinitializer', 'undef', 'poison'):
            return 0
        if v == 'true':
            return 1
        if re.fullmatch(r'-?\d+', v):
            return int(v) & ((1 << (32 if t == 'ptr' else width(t))) - 1)
        if v[0] == '@':
            return self.u.address(v[1:].strip('"'))
        m = re.match(r'(\w+)[^(]*\((.*)\)$', v, re.S)
        if m and m[1] == 'getelementptr':
            args = split_top(m[2])
            base, idx = self.typed(args[1]), [self.typed(a) for a in args[2:]]
            b = self.const(base[1], 'ptr')
            off = 0
            for k, x in self.steps(args[0], idx):
                c = self.const(*reversed(x)) if isinstance(x, tuple) else x
                if c is None:
                    return None
                n = width(x[0]) if isinstance(x, tuple) else 32
                off += k * (c - (1 << n) if c >> (n - 1) & 1 and isinstance(x, tuple) else c)
            return (b + off) & 0xFFFFFFFF
        if m and m[1] in ('inttoptr', 'ptrtoint', 'bitcast', 'trunc'):
            a, _, to = m[2].rpartition(' to ')
            t2, x = self.typed(a)
            return self.const(x, t2) & ((1 << (32 if to.strip() == 'ptr' else width(to.strip()))) - 1)
        if m and m[1] in ('add', 'sub', 'xor'):
            a, b = (self.const(*reversed(self.typed(x))) for x in split_top(m[2]))
            return (a + b if m[1] == 'add' else a - b if m[1] == 'sub' else a ^ b) & 0xFFFFFFFF
        return None

    def typed(self, s):
        t, rest = take_type(s)
        v, _, _ = take_value(rest)
        return t, v

    def val(self, v, t):
        if v[0] == '%':
            return self.name(v)
        if t in ('float', 'double'):
            x = number(v, t)
            if t == 'float':
                return f'bflt({struct.unpack(">I", struct.pack(">f", x))[0]:#010x}u)'
            return f'bdbl({struct.unpack(">Q", struct.pack(">d", x))[0]:#018x}ull)'
        if t[0] == '<':
            if v in ('zeroinitializer', 'undef', 'poison'):
                return f'{ctype(t)}{{}}'
            return f'{ctype(t)}{{' + ', '.join(self.val(*reversed(self.typed(x))) for x in split_top(v[1:-1])) + '}'
        c = self.const(v, t)
        if c is None:
            raise Skip('constant ' + v[:60])
        if t == 'i1':
            return 'true' if c else 'false'
        return f'{c:#x}' + ('ull' if t == 'i64' else 'u') if c > 9 else f'{c}' + ('ull' if t == 'i64' else 'u')

    def steps(self, t, idx):
        """An address calculation as (factor, index) pairs; the index is a number or (type, value)."""
        out = [(self.m.layout(t)[0], idx[0])]
        for x in idx[1:]:
            r = self.m.resolve(t)
            if r[0] == '[':
                t = r[1:-1].partition(' x ')[2].strip()
                out.append((self.m.layout(t)[0], x))
            elif r[0] == '{' or r[:2] == '<{':
                off, t = self.m.fields(r)[int(x[1])]
                out.append((1, off))
            else:
                raise Skip('step into ' + r)
        return out

    # -- memory
    def place(self, p):
        """(kind of access, address as C++) for a pointer value"""
        if p[0] == '%':
            return 'D' if p in self.direct else 'C' if self.careful else 'A', self.name(p)
        c = self.const(p, 'ptr')
        if c is None:
            raise Skip('address ' + p[:60])
        if c == PIPE:
            return 'P', c
        k = 'D' if 0x80000000 <= c < 0x81800000 else 'V' if 0x7E000000 <= c < 0x80000000 else 'C'
        return k, f'{c:#x}u'

    def load(self, t, p):
        k, a = self.place(p)
        if k == 'P':
            raise Skip('reads the pipe')
        if t == 'float':
            return f'bflt(ld{k}32(m, {a}))'
        if t == 'double':
            return f'bdbl(ld{k}64(m, {a}))'
        if t[0] == '<':
            x = [f'ld{k}32(m, u32({a} + {4 * i}u))' for i in range(int(t[1]))]
            return ctype(t) + '{' + ', '.join(f'bflt({e})' if 'float' in t else e for e in x) + '}'
        if t == 'ptr':
            return f'ld{k}32(m, {a})'
        n = self.m.layout(t)[0] * 8
        parts = pieces(t)
        if parts:       # three bytes of a color and the like: the highest first
            whole = 'u64' if width(t) > 32 else 'u32'
            return '(' + ' | '.join(f'{whole}(ld{k}{b}(m, u32({a} + {o}u))) << {left}u' for o, b, left in parts) + ')'
        e = f'ld{k}{n}(m, {a})'
        return wrap(e, t) if n < 32 or width(t) not in (32, 64) else e

    def store(self, t, v, p):
        k, a = self.place(p)
        x = self.val(v, t)
        if t[0] == '<':
            for i in range(int(t[1])):
                e = f'{x}[{i}]'
                self.out.append(f'st{k}32(m, u32({a} + {4 * i}u), {f"fbits({e})" if "float" in t else e});')
            return
        x = f'fbits({x})' if t == 'float' else f'dbits({x})' if t == 'double' else x
        n = self.m.layout(t)[0] * 8
        parts = pieces(t)
        if parts:
            if k == 'P':
                raise Skip('writes ' + t + ' to the pipe')
            self.out += [f'st{k}{b}(m, u32({a} + {o}u), u32({x} >> {left}u));' for o, b, left in parts]
            return
        self.out.append(f'gp{n}({x});' if k == 'P' else f'st{k}{n}(m, {a}, {x});')

    # -- calls
    def pass_args(self, args, variadic):
        """Puts arguments where the console's calling convention has them. args: (type, C++ value)"""
        g, f, off, o, floats = 3, 1, 8, [], False
        for t, x in args:
            if t in ('float', 'double'):
                floats = True
                if f <= 8:
                    o.append(f'c.f[{f}] = c.ps1[{f}] = {x};')
                    f += 1
                elif t == 'float':
                    o.append(f'stD32(m, u32(sp + {off}u), fbits({x}));')
                    off += 4
                else:
                    off = (off + 7) & ~7
                    o.append(f'stD64(m, u32(sp + {off}u), dbits({x}));')
                    off += 8
            elif t == 'i64':
                g += 1 - g % 2
                if g <= 9:
                    o.append(f'c.r[{g}] = u32({x} >> 32); c.r[{g + 1}] = u32({x});')
                    g += 2
                else:
                    off = (off + 7) & ~7
                    o.append(f'stD64(m, u32(sp + {off}u), {x});')
                    g, off = 11, off + 8
            else:
                ctype(t)
                if t[0] == '<':
                    raise Skip('vector argument')
                if g <= 10:
                    o.append(f'c.r[{g}] = {x};')
                    g += 1
                else:
                    o.append(f'stD32(m, u32(sp + {off}u), {x});')
                    off += 4
        self.area = max(self.area, off - 8)
        if variadic:
            o.append(f'c.cr[1] = {2 if floats else 0};')
        return o

    def call(self, dst, s):
        s = re.sub(r'/\*.*?\*/ ?', '', re.sub(r'^(?:tail |musttail |notail )?call ', '', s))
        m = re.search(r'(?:@|%)' + NAME + r'\(|asm ', s)
        if 'asm ' in s:
            a = re.search(r'asm (?:sideeffect )?"(mftbu?) \$0"', s)
            if not a:
                raise Skip('assembly')
            self.set(dst, 'i32', f'mftb(c, {269 if a[1] == "mftbu" else 268}u)')
            return
        if m:
            callee, at = m[0][:-1], m.end() - 1
        else:       # through a constant address
            m = re.search(r'(inttoptr|getelementptr)', s)
            if not m:
                raise Skip('call ' + s[:60])
            i = s.index('(', m.start())
            e = balanced(s, i)
            callee, at = s[m.start():e], e
        head = s[:m.start()]
        words = re.sub(r'\b(?:range|dereferenceable|dereferenceable_or_null|nofpclass|align|captures|memory|initializes)\s*\([^()]*(?:\([^()]*\)[^()]*)*\)', ' ', head)
        words = re.sub(r'\b(?:fastcc|noundef|nonnull|zeroext|signext|noalias|nnan|ninf|nsz|contract|fast|reassoc|afn|arcp|inreg|align \d+|dso_local|noalias)\b', ' ', words).strip()
        ret, rest = take_type(words)
        variadic = '...' in rest or '...' in ret
        ret = re.sub(r'\(.*$', '', ret).strip() or ret
        e = balanced(s, at)
        args = []
        for a in split_top(s[at + 1:e - 1]):
            t, r = take_type(a)
            if t == 'metadata':
                continue
            v, attrs, _ = take_value(r)
            by = next((x for x in attrs if x.startswith('byval(')), None)
            args.append((t, v, by))
        if callee[0] == '@' and callee.startswith('@llvm.'):
            return self.intrinsic(dst, ret, callee[6:], args)
        self.calls = True
        vals = []
        for t, v, by in args:
            if by:
                n = self.m.layout(by[6:-1])[0]
                slot = self.reserve(n, 8)
                self.out.append(f'copyTo<{n}>(m, u32({slot}), {self.val(v, t)});')
                vals.append((t, f'u32({slot})'))
            else:
                vals.append((t, self.val(v, t)))
        if callee[0] == '@':
            n = self.u.m.alias.get(callee[1:].strip('"'), callee[1:].strip('"'))
            g = self.u.m.fns.get(n)
            a = self.u.at(n)
            if g is not None and (a is None or self.u.native(a)) and not g['variadic']:
                self.needs.add(n)
                x = f'(c{"".join(", " + v for _, v in vals)})'
                if a is None:
                    x = self.u.symbol(n) + x
                else:       # (traced, or changed by a mod: the way everybody else calls it)
                    self.u.cold.add(a)
                    x = f'(g_fnFlags[{self.u.ctl.index[a]}] ? {self.u.symbol(n)}_cold{x} : {self.u.symbol(n)}{x})'
                self.out.append(f'c.lr = {self.after(a):#x}u;')
                if dst and ret != 'void':
                    self.set(dst, ret, x)
                else:
                    self.out.append(x + ';')
                return
            if a is None:
                raise Skip('calls ' + n)
            if a in self.u.double:
                raise Skip('calls a function that returns twice')
            go = f'callGame(c, {a:#x}u);' if self.u.ctl.test else f'f_{a:08X}(c);' if a in self.u.known else f'dispatch(c, {a:#x}u);'
        else:
            go = f'callPtr(c, {self.val(callee, "ptr")});'
        self.out += self.pass_args(vals, variadic)
        self.out.append(f'c.lr = {self.after(a if callee[0] == "@" else None):#x}u; {go}')
        if dst and ret != 'void':
            if ret in ('float', 'double'):
                self.set(dst, ret, f'{ret}(c.f[1])')
            elif ret == 'i64':
                self.set(dst, ret, '(u64(c.r[3]) << 32 | c.r[4])')
            else:
                self.set(dst, ret, wrap('c.r[3]', ret) if ret != 'ptr' else 'c.r[3]')

    def after(self, a):
        """The address a call of the function at a returns to in the game (None: a call through a pointer): some hooks tell
        callers apart by it. Where our code has fewer or more such calls than the game, the first one's."""
        at, g = self.u.at(self.f['name']), self.u.names.game
        if at is None:
            return self.u.here(self.f)
        if self.sites is None:
            self.sites, self.mine = {}, collections.Counter()
            for i in range(at, at + g.size[at], 4):
                w = g.word(i)
                if w >> 26 == 18 and w & 1:
                    to = i + (w & 0x3FFFFFC) - ((w & 0x2000000) << 1)
                    self.sites.setdefault(to & 0xFFFFFFFF, []).append(i + 4)
                elif w >> 26 == 19 and w & 1:
                    self.sites.setdefault(None, []).append(i + 4)
            self.ours = collections.Counter()
            for ln in self.f['body']:
                if re.search(r'(?:^|= |\s)(?:tail |musttail |notail )?call ', ln):
                    m = re.search(r'(@|%)(' + NAME + r')\(', ln)
                    if m and not m[2].startswith('llvm.'):
                        n = m[2].strip('"')
                        self.ours[self.u.at(self.u.m.alias.get(n, n)) if m[1] == '@' else None] += 1
        there = self.sites.get(a)
        if not there:
            return self.u.here(self.f)
        k, self.mine[a] = self.mine[a], self.mine[a] + 1
        return there[k if self.ours[a] == len(there) and k < len(there) else 0]

    def reserve(self, n, align):
        """Room in the function's frame: an expression for its address"""
        self.slots = (self.slots + align - 1) // align * align
        at, self.slots = self.slots, self.slots + n
        return f'sp + LOCALS + {at}u'

    def intrinsic(self, dst, ret, n, args):
        base = n.split('.')[0]
        if base == 'va_end':
            return
        v = [self.val(x, t) if t != 'metadata' else '' for t, x, _ in args] if base not in ('lifetime', 'assume', 'fake', 'experimental') else []
        t = args[0][0] if args else ret
        if base in ('lifetime', 'assume', 'fake', 'experimental'):
            return
        if base in ('memcpy', 'memmove'):
            c = self.const(args[2][1], args[2][0]) if args[2][1][0] != '%' else None
            if c is not None and c <= 256 and base == 'memcpy':
                self.out.append(f'copyTo<{c}>(m, {v[0]}, {v[1]});')
            else:
                self.out.append(f'{"moveMem" if base == "memmove" else "copyMem"}(m, {v[0]}, {v[1]}, {v[2]});')
        elif base == 'memset':
            self.out.append(f'setMem(m, {v[0]}, {v[1]}, {v[2]});')
        elif base in ('fmuladd', 'fma'):
            fma = f'__builtin_fma{"f" if t == "float" else ""}'
            was = next((i for i in (0, 1) if args[i][1] in self.negated), None) if base == 'fmuladd' else None
            if was is None:
                self.set(dst, t, f'{fma}({v[0]}, {v[1]}, {v[2]})')
            else:       # c - a * b is one instruction on the console, -(a * b - c): minus zero where the two are the same
                self.set(dst, t, f'-{fma}({self.negated[args[was][1]]}, {v[1 - was]}, -{v[2]})')
        elif base in ('fabs', 'copysign'):
            self.set(dst, t, f'__builtin_{base}{"f" if t == "float" else ""}({", ".join(v)})')
        elif base in ('umin', 'umax'):
            self.set(dst, t, f'({v[0]} {"<" if base == "umin" else ">"} {v[1]} ? {v[0]} : {v[1]})')
        elif base in ('smin', 'smax'):
            self.set(dst, t, f'({signed(v[0], t)} {"<" if base == "smin" else ">"} {signed(v[1], t)} ? {v[0]} : {v[1]})')
        elif base == 'abs':
            self.set(dst, t, wrap(f'({signed(v[0], t)} < 0 ? 0u - {v[0]} : {v[0]})', t))
        elif base in ('ucmp', 'scmp') and t == 'i32':
            a, b = v[:2] if base == 'ucmp' else (signed(x, args[0][0]) for x in v[:2])
            self.set(dst, t, f'u32(({a} > {b}) - ({a} < {b}))')
        elif base in ('fshl', 'fshr') and t in ('i32', 'i64'):
            w = width(t)
            self.set(dst, t, f'{base}{w}({v[0]}, {v[1]}, {v[2]})')
        elif base in ('fshl', 'fshr') and t == 'i16':
            self.set(dst, t, wrap(f'({v[0]} << 16 | {v[1]}) ' + (f'<< ({v[2]} & 15u) >> 16' if base == 'fshl' else f'>> ({v[2]} & 15u)'), t))
        elif base == 'ctlz':
            self.set(dst, t, f'({v[0]} ? __builtin_clz{"ll" if t == "i64" else ""}({v[0]}) - {max(0, 32 - width(t))} : {width(t)})')
        elif base == 'cttz':
            self.set(dst, t, f'({v[0]} ? __builtin_ctz{"ll" if t == "i64" else ""}({v[0]}) : {width(t)})')
        elif base == 'ctpop':
            self.set(dst, t, f'__builtin_popcount{"ll" if t == "i64" else ""}({v[0]})')
        elif base == 'bswap':
            self.set(dst, t, f'__builtin_bswap{width(t)}({v[0]})')
        elif base == 'bitreverse':
            w = max(8, 1 << (width(t) - 1).bit_length())
            self.set(dst, t, f'__builtin_bitreverse{w}({v[0]}) >> {w - width(t)}' if w != width(t) else f'__builtin_bitreverse{w}({v[0]})')
        elif n.startswith('uadd.sat'):
            self.set(dst, t, f'{ctype(t)}(__builtin_elementwise_add_sat({ctype(t)}({v[0]}), {ctype(t)}({v[1]})))')
        elif n.startswith('usub.sat'):
            self.set(dst, t, f'({v[0]} > {v[1]} ? {wrap(f"{v[0]} - {v[1]}", t)} : 0)')
        elif base == 'is' and n.startswith('is.fpclass'):
            bits, sign, zero = ('fbits', 0x80000000, '0u') if t == 'float' else ('dbits', 1 << 63, '0ull')
            is_ = {0x40: f'{bits}({v[0]}) == {zero}', 0x20: f'{bits}({v[0]}) == {sign:#x}u', 0x60: f'{v[0]} == 0',
                   3: f'{v[0]} != {v[0]}'}.get(self.const(args[1][1], 'i32'))
            if not is_:
                raise Skip('intrinsic ' + n)
            self.set(dst, 'i1', is_)
        elif base == 'frameaddress' and v[0] in ('0', '0u'):
            self.set(dst, 'ptr', 'c.r[1]')
        elif base == 'va_start':
            g, f, off = self.named
            _, a = self.place(args[0][1])
            self.out.append(f'stD8(m, {a}, {g}u); stD8(m, u32({a} + 1u), {f}u); stD32(m, u32({a} + 4u), VARARGS + {off}u); stD32(m, u32({a} + 8u), {self.save});')
        elif base == 'va_end':
            return
        elif base == 'va_copy':
            self.out.append(f'copyTo<12>(m, {v[0]}, {v[1]});')
        elif n == 'ppc.frsqrte':
            self.set(dst, 'double', f'frsqrte({v[0]})')
        elif n == 'ppc.fres':
            self.set(dst, t, f'{t}(fres({v[0]}))')
        elif n == 'ppc.fctiw':
            self.set(dst, 'double', f'ctiwBits(fctiw(c, {v[0]}, false))')
        elif n == 'ppc.stfiw':
            k, a = self.place(args[0][1])
            self.out.append(f'st{k}32(m, {a}, u32(dbits({v[1]})));')
        elif n in ('ppc.sync', 'ppc.isync', 'ppc.dcbf', 'ppc.dcbst'):
            return
        elif n == 'ppc.dcbz':
            self.out.append(f'zero32A(m, {v[0]});')
        elif n == 'ppc.mfspr.i32':
            s = self.const(args[0][1], 'i32')
            self.set(dst, 'i32', f'c.gqr[{s - 912}]' if 912 <= s <= 919 else f'mfspr(c, {s}u)')
        elif n == 'ppc.mtspr.i32':
            s = self.const(args[0][1], 'i32')
            self.out.append(f'setGqr0(c, {v[1]});' if s == 912 else f'c.gqr[{s - 912}] = {v[1]};' if 912 < s <= 919 else f'mtspr(c, {s}u, {v[1]});')
        elif n == 'ppc.mfmsr':
            self.set(dst, 'i32', 'c.msr')
        elif n == 'ppc.mtmsr':
            self.out.append(f'mtmsr(c, {v[0]}, {self.u.here(self.f):#x}u);')
        else:
            raise Skip('intrinsic ' + n)

    def set(self, dst, t, e):
        self.typ[dst] = t
        ctype(t)
        self.out.append(f'{self.name(dst)} = {e};')

    # -- instructions
    def binary(self, dst, op, s):
        s = re.sub(r'^(?:(?:nuw|nsw|exact|disjoint|nnan|ninf|nsz|arcp|contract|afn|reassoc|fast|samesign)\s+)+', '', s)
        t, rest = take_type(s)
        a, b = (self.val(take_value(x)[0], t) for x in split_top(rest))
        if op[0] == 'f':
            if op == 'frem':
                raise Skip('frem')
            return self.set(dst, t, f'{a} {dict(fadd="+", fsub="-", fmul="*", fdiv="/")[op]} {b}')
        n = width(t)
        wide = n > 32
        fixed = re.fullmatch(r'(\d+|0x[0-9a-f]+)u(?:ll)?', b)
        if op in ('add', 'sub', 'mul', 'and', 'or', 'xor'):
            e = f'{a} {dict(add="+", sub="-", mul="*", xor="^")[op] if op not in ("and", "or") else dict([("and", "&"), ("or", "|")])[op]} {b}'
            if n < 32 and op == 'mul':
                e = f'u32({a}) * u32({b})'
        elif op == 'shl':
            e = f'{a} << {b}' if fixed or n < 32 else f'slw({a}, {b})' if not wide else f'shl64({a}, u32({b}))'
            if n < 32:
                e = f'u32({a}) << ({b} & 31)'
        elif op == 'lshr':
            e = f'{a} >> {b}' if fixed or n < 32 else f'srw({a}, {b})' if not wide else f'shr64({a}, u32({b}))'
        elif op == 'ashr':
            e = f'{ctype(t)}({signed(a, t)} >> {b})' if fixed or n < 32 else f'srawV({a}, {b} & 63)' if not wide else f'sar64({a}, u32({b}))'
        elif op in ('udiv', 'urem'):
            e = (f'divwu({a}, {b})' if op == 'udiv' else f'({a} - divwu({a}, {b}) * {b})') if not wide else f'({b} ? {a} {"/" if op == "udiv" else "%"} {b} : 0)'
        elif op in ('sdiv', 'srem'):
            if wide:
                e = f'u64({b} ? s64({a}) {"/" if op == "sdiv" else "%"} s64({b}) : 0)'
            else:
                x, y = signed(a, t), signed(b, t)
                e = f'divw({x}, {y})' if op == 'sdiv' else f'(u32({x}) - divw({x}, {y}) * u32({y}))'
        else:
            raise Skip(op)
        self.set(dst, t, wrap(e, t))

    def cast(self, dst, op, s):
        s = re.sub(r'^(?:(?:nuw|nsw|nneg|nnan|ninf|nsz|contract|fast)\s+)+', '', s)
        a, _, to = s.rpartition(' to ')
        t, rest = take_type(a)
        x, to = self.val(take_value(rest)[0], t), to.strip()
        if op in ('zext', 'ptrtoint', 'inttoptr'):
            e = f'{ctype(to)}({x})'
        elif op == 'trunc':
            e = wrap(x, to) if width(to) not in (32, 64) else f'{ctype(to)}({x})'
        elif op == 'sext':
            e = f'(0 - {ctype(to)}({x}))' if t == 'i1' else f'{ctype(to)}({signed(x, t)})'
            e = wrap(e, to)
        elif op in ('fpext', 'fptrunc'):
            e = f'{to}({x})'
        elif op == 'sitofp':
            e = f'{to}({signed(x, t)})'
        elif op == 'uitofp':
            e = f'{to}({x})'
        elif op == 'fptosi':
            if width(to) > 32:
                raise Skip('fptosi i64')
            e = wrap(f'toS32({x})', to)
        elif op == 'fptoui':
            if width(to) > 32:
                raise Skip('fptoui i64')
            e = wrap(f'toU32({x})' if width(to) == 32 else f'toS32({x})', to)
        elif op == 'bitcast':
            both = (t, to)
            e = {('float', 'i32'): 'fbits', ('i32', 'float'): 'bflt', ('double', 'i64'): 'dbits', ('i64', 'double'): 'bdbl'}.get(both)
            if not e:
                raise Skip('bitcast ' + s)
            e = f'{e}({x})'
        else:
            raise Skip(op)
        self.set(dst, to, e)

    def edge(self, src, dst):
        """Going from one block to another: the values it takes along, and interrupts on the way back."""
        o = []
        moves = [(p, t, self.val(inc[src], t)) for p, t, inc in self.phis.get(dst, ()) if src in inc]
        moves = [(p, t, x) for p, t, x in moves if x != self.name(p)]
        if len(moves) == 1:
            o.append(f'{self.name(moves[0][0])} = {moves[0][2]};')
        elif moves:
            o += [f'const {ctype(t)} t{i}_ = {x};' for i, (p, t, x) in enumerate(moves)]
            o += [f'{self.name(p)} = t{i}_;' for i, (p, t, x) in enumerate(moves)]
        if self.order[dst] <= self.order[src] and self.u.at(self.f['name']) not in self.u.ctl.quiet:
            o.append(f'poll(c, {self.u.here(self.f):#x}u);')
            self.calls = True
        o.append(f'goto {self.label(dst)};')
        return '{ ' + ' '.join(o) + ' }'

    def label(self, b):
        return 'B_' + re.sub(r'\W', '_', b.strip('%"'))

    def instruction(self, ln):
        m = re.match(r'(%' + NAME + r') = (.*)$', ln)
        dst, s = (m[1], m[2]) if m else (None, ln)
        s = re.sub(r'(?:, ![\w.]+(?: !\d+|\{[^}]*\})?)+$', '', s)
        s = re.sub(r' #\d+$', '', re.sub(r'(?:, ![\w.]+(?: !\d+)?)+$', '', s))
        op = re.match(r'(?:tail |musttail |notail )?(\w+)', s)[1]
        rest = s[len(op):].strip()
        if op in ('phi',):
            return
        if op == 'call':
            return self.call(dst, s)
        if op in ('load', 'store'):
            rest = re.sub(r'^(?:atomic |volatile )+', '', rest)
            p = split_top(rest)
            if op == 'load':
                t, _ = take_type(p[0])
                return self.set(dst, t, self.load(t, self.typed(p[1])[1]))
            t, v = self.typed(p[0])
            return self.store(t, v, self.typed(p[1])[1])
        if op == 'getelementptr':
            p = split_top(re.sub(r'^(?:(?:inbounds|nuw|nusw)\s+|inrange\([^)]*\)\s*)+', '', rest))
            base, idx = self.typed(p[1]), [self.typed(x) for x in p[2:]]
            e, off = [self.val(base[1], 'ptr')], 0
            for k, x in self.steps(p[0], idx):
                if isinstance(x, tuple):
                    c = None if x[1][0] == '%' else self.const(x[1], x[0])
                    if c is None:
                        i = self.val(x[1], x[0])
                        i = f'u32({signed(i, x[0])})' if width(x[0]) != 32 else i
                        e.append(i if k == 1 else f'{i} * {k}u')
                        continue
                    n = width(x[0])
                    x = c - (1 << n) if c >> (n - 1) & 1 else c
                off += k * x
            if off:
                e.append(f'{off & 0xFFFFFFFF:#x}u')
            if base[1] in self.direct:
                self.direct.add(dst)
            return self.set(dst, 'ptr', ' + '.join(e))
        if op == 'alloca':
            p = split_top(rest)
            t, _ = take_type(p[0])
            a = next((int(x[6:]) for x in p[1:] if x.startswith('align ')), 4)
            n = next((int(self.typed(x)[1]) for x in p[1:] if x.startswith('i32 ')), 1)
            self.direct.add(dst)
            self.set(dst, 'ptr', f'u32({self.reserve(self.m.layout(t)[0] * n, max(a, 4))})')
            if a > 16:
                self.big = max(self.big, a)
            return
        if op in ('icmp', 'fcmp'):
            rest = re.sub(r'^(?:(?:samesign|nnan|ninf|nsz|contract|fast|reassoc|arcp|afn)\s+)+', '', rest)
            pred, _, r = rest.partition(' ')
            t, r = take_type(r)
            a, b = (self.val(take_value(x)[0], t) for x in split_top(r))
            if op == 'icmp':
                c = dict(eq='==', ne='!=', gt='>', ge='>=', lt='<', le='<=')
                if pred[0] == 's':
                    if t == 'ptr':
                        t = 'i32'
                    a, b = signed(a, t), signed(b, t)
                return self.set(dst, 'i1', f'{a} {c[pred if pred in c else pred[1:]]} {b}')
            c = dict(eq='==', gt='>', ge='>=', lt='<', le='<=')
            nan = f'({a} != {a} || {b} != {b})'
            e = {'ord': f'!{nan}', 'uno': nan, 'true': 'true', 'false': 'false', 'one': f'({a} < {b} || {a} > {b})', 'une': f'{a} != {b}',
                 'ueq': f'!({a} < {b} || {a} > {b})'}.get(pred)
            if e is None:
                k = pred[1:]
                e = f'{a} {c[k]} {b}' if pred[0] == 'o' else f'!({a} {c[dict(gt="le", ge="lt", lt="ge", le="gt")[k]]} {b})'
            return self.set(dst, 'i1', e)
        if op == 'select':
            rest = re.sub(r'^(?:(?:nnan|ninf|nsz|contract|fast|reassoc|arcp|afn)\s+)+', '', rest)
            p = [self.typed(x) for x in split_top(rest)]
            if p[0][0] != 'i1':
                raise Skip('vector select')
            if p[1][1] in self.direct and p[2][1] in self.direct:
                self.direct.add(dst)
            return self.set(dst, p[1][0], f'{self.val(p[0][1], "i1")} ? {self.val(p[1][1], p[1][0])} : {self.val(p[2][1], p[2][0])}')
        if op in ('zext', 'sext', 'trunc', 'fpext', 'fptrunc', 'sitofp', 'uitofp', 'fptosi', 'fptoui', 'ptrtoint', 'inttoptr', 'bitcast'):
            return self.cast(dst, op, rest)
        if op in ('fneg', 'freeze'):
            t, v = self.typed(re.sub(r'^(?:(?:nnan|ninf|nsz|contract|fast)\s+)+', '', rest))
            if op == 'fneg' and t in ('float', 'double'):
                self.negated[dst] = self.val(v, t)
            return self.set(dst, t, f'-{self.val(v, t)}' if op == 'fneg' else self.val(v, t))
        if op in ('add', 'sub', 'mul', 'and', 'or', 'xor', 'shl', 'lshr', 'ashr', 'udiv', 'sdiv', 'urem', 'srem', 'fadd', 'fsub', 'fmul', 'fdiv', 'frem'):
            return self.binary(dst, op, rest)
        if op == 'br':
            p = split_top(rest)
            if len(p) == 1:
                self.out.append(self.edge(self.block, p[0][6:]))
            else:
                self.out.append(f'if ({self.val(self.typed(p[0])[1], "i1")}) {self.edge(self.block, p[1][6:])} else {self.edge(self.block, p[2][6:])}')
            return
        if op == 'switch':
            i = rest.index('[')
            p = split_top(rest[:i])
            t, v = self.typed(p[0])
            o = [f'switch ({self.val(v, t)}) {{']
            for x in re.findall(r'(i\d+ -?\d+), label (%' + NAME + ')', rest[i:]):
                ct, cv = self.typed(x[0])
                o.append(f'    case {self.val(cv, ct)}: {self.edge(self.block, x[1])}')
            o.append(f'    default: {self.edge(self.block, re.match(r"label (%" + NAME + ")", p[1])[1])}')
            self.out += [*o, '}']
            return
        if op == 'ret':
            if rest == 'void':
                self.out.append('LEAVE; return;')
            else:
                t, v = self.typed(rest)
                x = self.val(v, t)
                if v in ('undef', 'poison') and t in ('i32', 'ptr'):     # nothing is returned: what the last call left there
                    x = 'c.r[3]'
                self.out.append(f'{{ const {ctype(t)} x_ = {x}; LEAVE; return x_; }}')
            return
        if op == 'unreachable':
            self.out.append(f'illegal(c, {self.u.here(self.f):#x}u, 0);')
            return
        if op == 'fence':
            return
        raise Skip('instruction ' + op)

    def translate(self):
        f, self.big = self.f, 0
        params = []
        for i, (t, n, rest) in enumerate(f['params']):
            ctype(t)
            self.typ[n or f'%{i}'] = t
            params.append((t, self.name(n or f'%{i}')))
        # blocks: the first has no label; its number follows the parameters'
        first = next((ln for ln in f['body'] if ln.strip()), '')
        unnamed = [n for _, n, _ in f['params'] if n is None or re.fullmatch(r'%\d+', n)]
        blocks, cur = [], None
        for ln in f['body']:
            m = re.match(r'(' + NAME + r'):(?:\s|$)', ln)
            if m:
                cur = ('%' + m[1], [])
                blocks.append(cur)
            elif ln.strip():
                if cur is None:
                    cur = (f'%{len(unnamed)}' if first == ln else '%entry', [])
                    blocks.append(cur)
                s = ln.strip()
                if cur[1] and (cur[1][-1].startswith('switch') and not cur[1][-1].rstrip().endswith(']')):
                    cur[1][-1] += ' ' + s
                else:
                    cur[1].append(s)
        self.order = {b: i for i, (b, _) in enumerate(blocks)}
        first_do = []
        if f['variadic']:
            g, fl, off = 0, 0, 8
            for t, _, _ in f['params']:
                if t in ('float', 'double'):
                    fl += 1
                elif t == 'i64' or g >= 8 or fl >= 8:
                    raise Skip('takes a variable number of arguments after odd ones')
                else:
                    g += 1
            self.named, self.save = (g, fl, off), f'u32({self.reserve(96, 8)})'
            first_do += [f'for (u32 i = 0; i < 8; i++) stD32(m, u32({self.save} + i * 4), c.r[3 + i]);',
                         f'if (c.cr[1] & 2) for (u32 i = 0; i < 8; i++) stD64(m, u32({self.save} + 32 + i * 8), dbits(c.f[1 + i]));']
        for n in sorted(set(re.findall(r'@(' + NAME + r')', '\n'.join(f['body'])))):
            n = n.strip('"')
            once = self.u.once(n)
            if once:
                g, at = self.u.m.globals[n], self.u.address(n)
                self.block, self.out = '', []
                self.store(g['type'], take_value(g['init'])[0], str(at))
                k = self.place(str(once))[0]
                first_do.append(f'if (!ld{k}8(m, {once:#x}u)) {{ st{k}8(m, {once:#x}u, 1); {" ".join(self.out)} }}')
        self.phis = {}
        for b, code in blocks:
            for ln in code:
                m = re.match(r'(%' + NAME + r') = phi (?:(?:nnan|ninf|nsz|contract|fast) )*(.*)$', ln)
                if m:
                    t, rest = take_type(re.sub(r', !.*$', '', m[2]))
                    inc = {}
                    for x in split_top(rest):
                        v, src = split_top(x[1:-1].strip())
                        inc[src] = v
                    self.phis.setdefault(b, []).append((m[1], t, inc))
                    self.typ[m[1]] = t
        text = []
        for b, code in blocks:
            self.block, self.out = b, []
            for ln in code:
                self.instruction(ln)
            text.append((b, self.out))
        room = (self.area + 7) & ~7
        size = 0 if not (self.slots or room) else (8 + room + self.slots + 15) & ~15
        o = []
        if size:
            down = f'(c.r[1] - {size}u)' + (f' & ~{self.big - 1}u' if self.big else '')
            if self.big:
                raise Skip('a local variable aligned to more than 16')
            o += [f'const u32 sp = {down};', 'stD32(m, sp, c.r[1]); stD32(m, u32(c.r[1] + 4), c.lr);', 'c.r[1] = sp;']
        params_of = {n for _, n in params}
        by = collections.OrderedDict()
        for v, t in self.typ.items():
            if self.name(v) not in params_of:
                by.setdefault(ctype(t), []).append(self.name(v))
        o += [f'{t} {", ".join(x + " = {}" for x in vs)};' for t, vs in by.items()]
        leave = f'c.r[1] = sp + {size}u' if size else '(void)0'
        for r, i in self.u.ctl.shown.get(self.u.at(f['name']), ()):     # a hook looks at a register of its caller's
            o.append(f'const u32 r{r}_ = c.r[{r}]; c.r[{r}] = {params[i][1]};')
            leave += f'; c.r[{r}] = r{r}_'
        o += [ln.replace('LOCALS', f'{8 + room}u') for ln in first_do]
        used = set(re.findall(r'goto (B_\w+);', '\n'.join('\n'.join(x) for _, x in text)))
        for b, code in text:
            if self.label(b) in used:
                o.append(self.label(b) + ':;')
            o += [ln.replace('LOCALS', f'{8 + room}u').replace('LEAVE', leave).replace('VARARGS', f'sp + {size}u') for ln in code]
        ret = 'void' if f['ret'] == 'void' else ctype(f['ret'])
        sig = f'static {ret} {self.u.symbol(f["name"])}(Ctx& __restrict c{"".join(f", {ctype(t)} {n}" for t, n in params)})'
        return sig, sig + ' {\n    u8* const m = g_base; (void)m;\n' + ''.join(f'    {x}\n' for x in o) + '}\n'

    def cold(self):
        """A call of this function from its own unit when its flag is set: as a call from elsewhere, through the Ctx."""
        f, ret = self.f, self.f['ret']
        args = [(t, self.name(n or f'%{i}')) for i, (t, n, _) in enumerate(f['params'])]
        area, self.area = self.area, 0
        pass_, room, self.area = self.pass_args(args, False), self.area, area
        o = pass_ + [f'f_{self.u.at(f["name"]):08X}(c);']
        if room:
            size = (8 + room + 15) & ~15
            o = [f'const u32 sp = c.r[1] - {size}u; stD32(m, sp, c.r[1]); c.r[1] = sp;'] + o + [f'c.r[1] = sp + {size}u;']
        if ret != 'void':
            o.append('return ' + (f'{ret}(c.f[1])' if ret in ('float', 'double') else '(u64(c.r[3]) << 32 | c.r[4])' if ret == 'i64' else
                                  wrap('c.r[3]', ret) if ret != 'ptr' else 'c.r[3]') + ';')
        sig = f'[[gnu::cold]] static {"void" if ret == "void" else ctype(ret)} {self.u.symbol(f["name"])}_cold(Ctx& __restrict c{"".join(f", {ctype(t)} {n}" for t, n in args)})'
        return sig, sig + ' {\n    u8* const m = g_base; (void)m;\n' + ''.join(f'    {x}\n' for x in o) + '}\n'

    def entry(self, name):
        """The function as the rest of the program calls it."""
        g, f, off, a = 3, 1, 8, []
        for t, _, _ in self.f['params']:
            if t in ('float', 'double'):
                if f <= 8:
                    a.append(f'{t}(c.f[{f}])')
                    f += 1
                elif t == 'float':
                    a.append(f'bflt(ldD32(g_base, u32(c.r[1] + {off}u)))')
                    off += 4
                else:
                    off = (off + 7) & ~7
                    a.append(f'bdbl(ldD64(g_base, u32(c.r[1] + {off}u)))')
                    off += 8
            elif t == 'i64':
                g += 1 - g % 2
                if g <= 9:
                    a.append(f'(u64(c.r[{g}]) << 32 | c.r[{g + 1}])')
                    g += 2
                else:
                    off = (off + 7) & ~7
                    a.append(f'ldD64(g_base, u32(c.r[1] + {off}u))')
                    g, off = 11, off + 8
            elif g <= 10:
                a.append(wrap(f'c.r[{g}]', t) if t != 'ptr' else f'c.r[{g}]')
                g += 1
            else:       # (a small integer sits in the low bytes of its word)
                x = f'ldD32(g_base, u32(c.r[1] + {off}u))'
                a.append(wrap(x, t) if t != 'ptr' else x)
                off += 4
        go = f'{self.u.symbol(self.f["name"])}(c{"".join(", " + x for x in a)})'
        r = self.f['ret']
        sext = 'signext' in self.f['head']
        if r == 'void':
            body, gives = go + ';', set()
        elif r in ('float', 'double'):
            body, gives = f'c.f[1] = c.ps1[1] = {go};', {'f1'}
        elif r == 'i64':
            body, gives = f'const u64 x = {go}; c.r[3] = u32(x >> 32); c.r[4] = u32(x);', {'r3', 'r4'}
        else:
            ctype(r)
            body, gives = f'c.r[3] = {f"u32({signed(go, r)})" if sext and r != "ptr" else go};', {'r3'}
        takes = {f'r{i}' for i in range(3, min(g, 11))} | {f'f{i}' for i in range(1, f)}
        at = self.u.at(self.f['name'])
        i = self.u.ctl.index[at]
        return f'void {name}(Ctx& c) {{\n    if (g_fnFlags[{i}]) [[unlikely]] {{\n        if (fnEntry(c, {at:#x}u, {i})) return;\n    }}\n    {body}\n}}\n', takes, gives


def special(game, at):
    """Instructions that C++ has no words for (the locked cache's transfers, quantizers, interrupts, page tables). Where the
    decompilation has them in blocks only the game's compiler sees, clang leaves them out without a word."""
    out = set()
    for i in range(0, game.size[at], 4):
        w = game.word(at + i)
        op, x = w >> 26, w >> 1 & 0x3FF
        spr = (w >> 11 & 31) << 5 | w >> 16 & 31
        if op == 31 and x in (339, 467) and spr not in (1, 8, 9):
            out.add(('mfspr', 'mtspr')[x == 467] + f' {spr}')
        elif op == 31 and x in (83, 146, 210, 306):
            out.add({83: 'mfmsr', 146: 'mtmsr', 210: 'mtsr', 306: 'tlbie'}[x])
        elif op == 4 and x == 1014:
            out.add('dcbz_l')
        elif op == 19 and x == 50:
            out.add('rfi')
    return out


def special_ours(unit, n, seen=None):
    """The same in our function: by itself, or by a small function of the library it calls for it."""
    seen = set() if seen is None else seen
    out, g = set(), unit.names.game
    if n in seen or n not in unit.m.fns:
        return out
    seen.add(n)
    text = '\n'.join(unit.m.fns[n]['body'])
    out |= {f'{a} {b}' for a, b in re.findall(r'@llvm\.ppc\.(m[ft]spr)\.i32\(i32 (?:noundef )?(\d+)', text)}
    out |= set(re.findall(r'@llvm\.ppc\.(m[ft]msr)\b', text))
    for x in set(re.findall(r'@(' + NAME + r')\(', text)):
        x = unit.m.alias.get(x.strip('"'), x.strip('"'))
        a = unit.at(x)
        if a is None:
            out |= special_ours(unit, x, seen)
        elif g.size.get(a, 999) <= 40:
            out |= special(g, a)
    return out


# ---- one unit --------------------------------------------------------------------------------------------------------
class Unit:
    def __init__(self, name, text, names, ctl):
        self.name, self.m, self.names, self.ctl = name, Module(text), names, ctl
        self.known, self.double, self.right, self.memo = ctl.known, ctl.double, {}, names.learn(name, self.m)
        # (the main program, whose code may mean hardware registers)
        self.careful = max((self.memo[n] or 0 for n in self.m.fns), default=0) >= 0x80000000
        self.tag, self.cold = 'u' + hashlib.md5(name.encode()).hexdigest()[:6], set()

    def at(self, n):
        return self.memo.get(n)

    def native(self, a):
        """Whether a call inside the unit may go straight to our function: no hook, and it isn't kept recompiled."""
        if self.ctl.test and not any(u == self.name for u, _ in self.names.registers):
            return False        # (the tests let the game's own run, but those know nothing of a variable it has in registers)
        return a not in self.ctl.hooked and self.ctl.owner.get(a) == self.name

    def symbol(self, n):
        a = self.at(n)
        return f'd_{a:08X}' if a and self.ctl.owner.get(a) == self.name else f'{self.tag}_' + re.sub(r'\W', '_', n)

    def here(self, f):
        """An address inside the function, for logs. Helpers the game doesn't have use their unit's first one."""
        a = self.at(f['name'])
        if a is None:
            a = self.first
        return a + 4

    def address(self, n):
        n = self.m.alias.get(n, n)
        a = self.at(n)
        if a is not None:
            return a
        if n in self.m.fns or n in self.m.decl:
            raise Skip('address of ' + n)
        g = self.m.globals.get(n)
        if g is None:
            raise Skip('no address for ' + n)
        if (self.name, n) in self.names.registers:
            users = [self.at(f) for f, x in self.m.fns.items() if re.search(r'@' + re.escape(n) + r'(?![\w.$])', '\n'.join(x['body']))]
            left = [x for x in users if x is not None and self.ctl.owner.get(x) != self.name]
            if left:
                raise Skip(f'the game hands {n} over in registers, and {left[0]:08X} stays recompiled')
            return self.ctl.data.place(self, n, g, True)
        a = self.static(n)
        if a is not None:
            if self.once(n):
                return a
            if not g['external'] and n not in self.right:
                try:
                    b = self.ctl.data.pack(self, g['type'], g['init'])
                except Skip:
                    b = b''
                his = self.names.game.bytes(a, len(b))
                same = len(his) == len(b) and all(his[i:i + 4] == b[i:i + 4] or DATA <= int.from_bytes(b[i:i + 4], 'big') < DATA + DATA_MAX
                                                  for i in range(0, len(b), 4))        # (its texts are elsewhere)
                self.right[n] = same and any(b) or not any(b) and a not in self.names.guessed
            if self.right.get(n, True):
                return a
        if g['external']:
            raise Skip('no address for ' + n)
        if not g['constant']:
            raise Skip('variable the game does not have: ' + n)
        return self.ctl.data.place(self, n, g)

    def key(self, n):
        """(file, function or -, variable)"""
        fn, _, var = n.rpartition('.')
        return self.name, fn or '-', var

    def static(self, n):
        """Where the game keeps a variable that has no name there."""
        return self.names.statics.get(self.key(n))

    def once(self, n):
        return self.names.once.get(self.key(n)) if n in self.m.globals else None


class Data:
    """The constants without a place in the game: text, tables the compiler made."""

    def __init__(self):
        self.at, self.bytes, self.same, self.busy = {}, bytearray(), {}, []

    def place(self, unit, n, g, own=False):
        key = (unit.name, n)
        if key not in self.at:
            b = self.pack(unit, g['type'], g['init'])
            k = key if own else (bytes(b), g['align'])
            if k not in self.same:
                while len(self.bytes) % max(g['align'], 4):
                    self.bytes.append(0)
                self.same[k] = DATA + len(self.bytes)
                self.bytes += b
                if len(self.bytes) > DATA_MAX:
                    raise SystemExit('too many constants')
            self.at[key] = self.same[k]
        return self.at[key]

    def pack(self, unit, t, init):
        m = unit.m
        size = m.layout(t)[0]
        v, _, _ = take_value(init)
        if v in ('zeroinitializer', 'undef', 'poison', 'null'):
            return bytes(size)
        r = m.resolve(t)
        if v.startswith('c"'):
            s, out, i = v[2:-1], bytearray(), 0
            while i < len(s):
                if s[i] == '\\':
                    if s[i + 1] == '\\':
                        out.append(0x5C)
                        i += 2
                    else:
                        out.append(int(s[i + 1:i + 3], 16))
                        i += 3
                else:
                    out += s[i].encode('latin-1')
                    i += 1
            return bytes(out)
        if r[0] in '[{<' and v[0] in '[{<':
            inner = split_top(v[2:-2] if v[:2] == '<{' else v[1:-1])
            out = bytearray(size)
            if r[0] == '[':
                step = m.layout(r[1:-1].partition(' x ')[2].strip())[0]
                offs = [step * i for i in range(len(inner))]
            else:
                offs = [o for o, _ in m.fields(r)]
            for o, x in zip(offs, inner):
                et, rest = take_type(x)
                b = self.pack(unit, et, rest)
                out[o:o + len(b)] = b
            return bytes(out)
        if r in ('float', 'double'):
            return struct.pack('>f' if r == 'float' else '>d', number(v, r))
        c = Fn(unit, None).const(v, r)
        if c is None:
            raise Skip('constant ' + v[:50])
        return c.to_bytes(size, 'big')


def copies(names, us, done, index):
    """The game's own constants (numbers, texts, tables) that a function of ours has copies of or worked into its code, where the game's function reads
    them from its data. A mod may change those: the runtime then runs the game's function instead (code_patch.cpp).
    [(address, size, FNV-1a of its bytes, [index in the function table])]"""
    game, need, marks, refs = names.game, {}, set(), {}
    pictures = range(0x80066660, 0x80146660)        # (the two pictures the console shows in turn)

    def inside(x):
        i = bisect.bisect_right(game.entries, x) - 1
        return i >= 0 and x < game.entries[i] + game.size[game.entries[i]]
    for at in game.entries:
        # (the module refers to eight places of the main program, no constants: what else looks like one there is a number)
        refs[at] = {x for x in game.refs(at).values() if game.bytes(x, 1) and not inside(x) and not at < 0x80000000 <= x and x not in pictures}
        marks |= refs[at]
    marks = sorted(marks)
    # A variable that other files know: clang never takes its contents for granted, at most leaves out a read that nothing uses.
    public = sorted((unit.at(n), unit.at(n) + unit.m.layout(g['type'])[0]) for unit in us.values() for n, g in unit.m.globals.items()
                    if g['public'] and not g['external'] and not g['constant'] and unit.at(n))

    def is_public(x):
        i = bisect.bisect_right(public, (x, 1 << 32)) - 1
        return i >= 0 and x < public[i][1]
    home = {r[4]: (u, n) for u, res in done.items() for n, r in res.items() if r[4] is not None}
    direct, known = {}, sorted(set(game.names) | set(names.statics.values()))

    def names_of(u, n):
        """What a function names itself: [(from, to)] of the game's variables, [(unit, function)] it calls."""
        if (u, n) not in direct:
            unit, spots, calls = us[u], [], []
            for x in set(re.findall(r'@(' + NAME + r')', '\n'.join(unit.m.fns[n]['body']))):
                x = x.strip('"')
                if x in unit.m.globals:
                    try:
                        a, size = unit.address(x), unit.m.layout(unit.m.globals[x]['type'])[0]
                    except Skip:
                        continue
                    if not DATA <= a < DATA + DATA_MAX:
                        k = bisect.bisect_right(known, a)       # (a table declared without its length: up to the next name)
                        spots.append((a, a + size if size else known[k] if k < len(known) else a + 4))
                elif unit.at(x) in home:
                    calls.append(home[unit.at(x)])
                elif x in unit.m.fns:
                    calls.append((u, x))
                elif unit.at(x) is not None:        # (it stays recompiled)
                    spots += [(a, a + 4) for a in refs.get(unit.at(x), ())]
            direct[u, n] = spots, calls
        return direct[u, n]
    for at, (u, n) in home.items():
        if not refs.get(at):
            continue
        # its own variables, and those of what it calls: the game's compiler may have expanded that here
        spots, seen, now = [], {(u, n)}, [(u, n)]
        for _ in range(4):
            new = []
            for f in now:
                s, calls = names_of(*f)
                spots += s
                new += [c for c in calls if c not in seen and not seen.add(c)]
            now = new
        for x in refs[at]:
            if not is_public(x) and not any(a <= x < b for a, b in spots):
                need.setdefault(x, set()).add(at)
    out = []
    for x in sorted(need):
        i = bisect.bisect_right(marks, x)
        size = min(marks[i] - x if i < len(marks) else 8, 0x1000)
        for at in need[x]:      # a switch's table: only its own places in the code
            if at <= game.word(x) < at + game.size[at]:
                size = next((k for k in range(0, size, 4) if not at <= game.word(x + k) < at + game.size[at]), size)
        b, h = game.bytes(x, size), 0x811C9DC5
        for c in b:
            h = (h ^ c) * 0x01000193 & 0xFFFFFFFF
        out.append((x, len(b), h, sorted(index[f] for f in need[x])))
    return out


# ---- everything ------------------------------------------------------------------------------------------------------
class Control:
    pass


def write(path, text):
    if os.path.exists(path):
        with open(path, encoding='utf-8', newline='') as f:
            if f.read() == text:
                return
    with open(path, 'w', encoding='utf-8', newline='') as f:
        f.write(text)


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument('decomp')
    ap.add_argument('gen')
    ap.add_argument('--files', type=int, default=48)
    ap.add_argument('--keep', help='a list of functions that stay recompiled: <address in the function>  # reason')
    ap.add_argument('--only', help='a list of the only functions to replace (to find a wrong one by halves)')
    ap.add_argument('--test', help='write the files for tools/decomp_test.py into this folder instead')
    ap.add_argument('--clang', default='C:/msys64/ucrt64/bin/clang.exe' if os.name == 'nt' else 'clang')
    ap.add_argument('--jobs', type=int, default=10)
    ap.add_argument('--loose', action='store_true', help='leave out units that do not compile (a decompilation in the making)')
    a = ap.parse_args()
    root = os.path.abspath(a.decomp)
    if os.path.exists(os.path.join(a.gen, 'linked.dol')):
        os.environ.setdefault('MGS_DOL', os.path.abspath(os.path.join(a.gen, 'linked.dol')))
    global DATA
    if a.test:
        DATA = 0x7E800000 + 0x400000 - DATA_MAX     # at the end of the test engine's room for our code
    names = Names(root)
    from cxx import FLAGS, FLAGS_C
    # Every function of the game stays one, so that a mod's change of it reaches all its callers; the compiler of the port expands
    # the small ones behind a test of the function's flag.
    # Every variable keeps its size and its writes: an on/off static would become one byte, one that is only written would go.
    flags = [x for x in FLAGS + FLAGS_C if x != '-finline-hint-functions'] + ['-fno-inline', '-fkeep-persistent-storage-variables']

    # 1. compile
    out = os.path.join(a.gen, 'decomp_ir')
    os.makedirs(out, exist_ok=True)
    units = sorted(os.path.relpath(os.path.join(d, f), os.path.join(root, 'src')).replace('\\', '/')
                   for d, _, fs in os.walk(os.path.join(root, 'src')) for f in fs if f.endswith('.c'))

    def read(path):
        if not os.path.exists(path):
            return ''
        with open(path, encoding='utf-8') as f:
            return f.read()

    sums, version = {}, subprocess.run([a.clang, '--version'], capture_output=True, text=True).stdout

    def key(cmd, deps):
        """What a unit was compiled from: the compiler, its arguments and every file it read (the list clang writes)."""
        files = re.sub(r'\\\s*\n', ' ', read(deps)).partition(': ')[2]
        h = hashlib.sha256((version + ' '.join(cmd)).encode())
        for x in re.findall(r'(?:\\ |\S)+', files):
            x = x.replace('\\ ', ' ')
            if x not in sums:
                sums[x] = hashlib.sha256(read(x).encode()).hexdigest()
            h.update(sums[x].encode())
        return h.hexdigest()

    def compile_unit(u):
        src, conf = os.path.join(root, 'src', u), {}
        if os.path.exists(src[:-2] + '.json'):
            with open(src[:-2] + '.json', encoding='utf-8') as f:
                conf = json.load(f)
        ll = os.path.join(out, u[:-2].replace('/', '__') + '.ll')
        cmd = [a.clang, *flags, '-I', os.path.join(root, 'include'), conf.get('opt', '-O2'), *conf.get('flags', []),
               '-w', '-S', '-emit-llvm', '-MD', '-MF', ll + '.d', src, '-o', ll]
        old = read(ll + '.key')
        if not old or old != key(cmd, ll + '.d') or not os.path.exists(ll):
            p = subprocess.run(cmd, capture_output=True, text=True)
            if p.returncode:
                if a.loose:
                    print(f'{u}: does not compile: ' + p.stderr.partition('error: ')[2].partition('\n')[0])
                    return ''
                raise SystemExit(p.stderr)
            with open(ll + '.key', 'w') as f:
                f.write(key(cmd, ll + '.d'))
        return read(ll)

    with cf.ThreadPoolExecutor(a.jobs) as ex:
        texts = list(ex.map(compile_unit, units))

    # 2. what goes where
    ctl = Control()
    ctl.test = bool(a.test)
    ctl.data, ctl.owner, ctl.hooked, ctl.known, ctl.double, ctl.iface, ctl.reads = Data(), {}, set(), set(), set(), {}, []
    ctl.quiet, ctl.shown, ctl.index = set(), {}, {}
    kept = {}
    with open(os.path.join(a.gen, 'interface.txt')) as f:
        for ln in f:
            w = ln.split()
            if w[0] == '>':
                ctl.reads.append((at, int(w[1], 16), int(w[2], 16), int(w[3], 16)))
                continue
            at = int(w[0], 16)
            ctl.known.add(at)
            ctl.index[at] = int(w[1])
            ctl.iface[at] = [int(x, 16) for x in w[3:5]]
            if 'h' in w[2]:
                ctl.hooked.add(at)
            if 's' in w[2]:
                ctl.double.add(at)
            if 'n' in w[2]:
                ctl.quiet.add(at)
            if 'k' in w[2]:
                kept[at] = 'the hook list names a place in it'
    starts = sorted(ctl.known)
    for path, note in ((a.keep, 'kept'),):
        for ln in open(path, encoding='utf-8') if path else ():
            ln, _, why = ln.partition('#')
            if ln.strip():
                x = int(ln.split()[0], 16)
                shows = re.findall(r'r(\d+)=(\d+)', ln)      # it goes, but shows a hook a parameter in this register
                if shows:
                    ctl.shown[starts[bisect.bisect_right(starts, x) - 1]] = [(int(r), int(i)) for r, i in shows]
                    continue
                kept[starts[bisect.bisect_right(starts, x) - 1]] = why.strip() or note
    only = None
    if a.only:
        with open(a.only) as f:
            only = {int(x, 16) for x in f.read().split()}
    with open(os.path.join(root, 'config', 'grades.json'), encoding='utf-8') as f:
        report = json.load(f)
    us = {u: Unit(u, t, names, ctl) for u, t in zip(units, texts)}
    # A helper of one file may have the name of a function elsewhere in the game: it is not that function.
    home = {}
    for u, rows in report.items():
        for row in rows:
            home.setdefault(row[0], set()).add(u)
    for u, t in zip(units, texts):
        others = [n for n, f in us[u].m.fns.items() if f['internal'] and u not in home.get(us[u].at(n), {u})]
        for n in others:
            t = re.sub(r'@' + re.escape(n) + r'(?![\w.$])', '@local' + n, t)
        if others:
            us[u] = Unit(u, t, names, ctl)
    grade, best = {}, {}
    for u, rows in report.items():
        for at, _, size, g, _ in rows:
            if g in GOOD:
                k = GOOD.index(g)
                if at not in best or k < best[at][0]:
                    best[at] = (k, u)
            grade.setdefault(at, set()).add(g)
    path = os.path.join(root, 'config', 'accepted.txt')      # reached only in part by the checker, but read against the game's code
    for ln in open(path, encoding='utf-8') if os.path.exists(path) else ():
        at = int(ln.split()[0], 16) if ln[:1] not in '#\r\n' else 0
        for u, rows in report.items():
            if at not in best and any(row[0] == at for row in rows):
                best[at] = (len(GOOD), u)
    where = {}
    for u, unit in us.items():
        mine = [unit.at(n) for n in unit.m.fns if unit.at(n)]
        unit.first = min(mine) if mine else 0
        for n in unit.m.fns:
            at = unit.at(n)
            if at is not None:
                where.setdefault(at, []).append((u, n))
    for at, places in sorted(where.items()):
        if at not in ctl.known:
            kept[at] = 'the recompiler does not know it'
        elif special(names.game, at) - set().union(*(special_ours(us[u], n) for u, n in places)):
            kept[at] = 'the processor itself: ' + ', '.join(sorted(special(names.game, at) - set().union(*(special_ours(us[u], n) for u, n in places))))
        elif at in ctl.double:
            kept[at] = 'returns twice'
        elif at not in best:
            kept.setdefault(at, 'not proven: ' + ', '.join(sorted(grade.get(at, {'not checked'}))))
        elif only is not None and at not in only:
            kept.setdefault(at, 'not asked for')
        if at in kept:
            continue
        u = best[at][1] if any(p[0] == best[at][1] for p in places) else places[0][0]
        ctl.owner[at] = u

    # 3. translate; a function that calls one we can't do natively may drop out itself, so repeat until nothing changes
    done, again_in = {}, set(us)
    while again_in:
        before, after = dict(ctl.owner), {}
        for caller, callee, g, f in ctl.reads:      # what functions the decompilation doesn't have read after a call
            if caller not in where and caller in names.game.size:       # (the others are tested with its declarations)
                after.setdefault(callee, set()).update({f'r{i}' for i in (3,) if g >> i & 1} | {f'f{i}' for i in (1,) if f >> i & 1})
        for u, unit in us.items():
            if u not in again_in:
                # (the calls it makes are the same, but what the kept functions read may be more now)
                for n, r in list(done[u].items()):
                    if r[4] is not None and after.get(r[4], set()) - r[5]:
                        kept[r[4]] = 'a recompiled caller reads ' + ' '.join(sorted(after[r[4]] - r[5])) + ' after it'
                        ctl.owner.pop(r[4], None)
                continue
            res, bad = {}, {}
            for n, f in unit.m.fns.items():
                at = unit.at(n)
                if at is not None and ctl.owner.get(at) != u:
                    continue
                if at is not None and any(r[4] == at for r in res.values()):
                    continue        # a second name for it in this unit
                fn = Fn(unit, f)
                try:
                    sig, text = fn.translate()
                    ent, gives = None, set()
                    if at is not None:
                        ent, takes, gives = fn.entry(f'f_{at:08X}' + ('_orig' if at in ctl.hooked else ''))
                        ig, i_f = ctl.iface[at]
                        reads = after.get(at, set())
                        if reads - gives:
                            raise Skip('a recompiled caller reads ' + ' '.join(sorted(reads - gives)) + ' after it')
                        wants = {f'r{i}' for i in range(3, 13) if ig >> i & 1} | {f'f{i}' for i in range(14) if i_f >> i & 1}
                        if wants - takes:
                            fn.extra = wants - takes
                    res[n] = (sig, text, ent, fn, at, gives)
                except Skip as e:
                    bad[n] = str(e)
            again = True
            while again:
                again = False
                for n, r in list(res.items()):
                    gone = [x for x in r[3].needs if x not in res]
                    if gone and all(unit.at(x) is not None for x in gone):
                        continue        # called as a recompiled function the next time around
                    if gone:
                        bad[n] = f'calls {gone[0]}, which is not translated: {bad.get(gone[0], "?")}'
                        del res[n]
                        again = True
            for n, why in bad.items():
                at = unit.at(n)
                if at is not None:
                    kept[at] = why
                    ctl.owner.pop(at, None)
            done[u] = res
        again_in = {before[at] for at in before if at not in ctl.owner}

    # 4. write
    gen, region = a.gen, os.path.basename(os.path.normpath(a.gen))
    if a.test:
        gen = a.test
        os.makedirs(gen, exist_ok=True)
        table = [(at, f'f_{at:08X}' + ('_orig' if at in ctl.hooked else '')) for at in sorted(ctl.owner)]
        write(os.path.join(gen, 'funcs.h'), '#pragma once\n#include "gen.h"\nnamespace rt::' + region + ' {\n' + ''.join(f'void {n}(Ctx& c);\n' for _, n in table) + '}\n')
        write(os.path.join(gen, 'runtime.h'), '#include "gen.h"\n')
        write(os.path.join(gen, 'decomp_table.cpp'), '#include "funcs.h"\nnamespace rt {\nextern const Native g_native[] = {\n' +
              ''.join(f'    {{{at:#x}u, {region}::{n}}},\n' for at, n in table) + '    {0, nullptr}};\n}\n')
    parts = [[] for _ in range(a.files)]
    size = [0] * a.files
    order = sorted(done, key=lambda u: -sum(len(r[1]) for r in done[u].values()))
    count = 0
    for u in order:
        res = done[u]
        # helpers that nothing calls stay out
        used, todo = set(), [n for n, r in res.items() if r[4] is not None]
        while todo:
            n = todo.pop()
            if n in res and n not in used:
                used.add(n)
                todo += res[n][3].needs
        rows = [res[n] for n in res if n in used]
        if not rows:
            continue
        cold = [res[n][3].cold() for n in res if n in used and us[u].at(n) in us[u].cold]
        text = f'// ---- {u}\n' + ''.join(x + ';\n' for x in [r[0] for r in rows] + [c[0] for c in cold]) + ''.join(
            r[1] + (r[2] or '') + '\n' for r in rows) + ''.join(c[1] + '\n' for c in cold)
        count += sum(r[4] is not None for r in rows)
        k = size.index(min(size))
        parts[k].append(text)
        size[k] += len(text)
    head = '// Generated by tools/decomp.py from the decompilation. Do not edit.\n'
    space = 'namespace rt::' + region
    for k, p in enumerate(parts):
        write(os.path.join(gen, f'decomp_{k:02}.cpp'),
              head + '#include "funcs.h"\n#include "decomp_gen.h"\n\n' + space + ' {\n\n' + '\n'.join(p) + '\n}\n')
    b = bytes(ctl.data.bytes)
    own = [] if a.test else copies(names, us, done, ctl.index)
    users = [i for x in own for i in x[3]]
    rows, k = [], 0
    for x, size, h, fns in own:
        rows.append(f'    {{{x:#x}u, {size}, {h:#x}u, {k}, {len(fns)}}},\n')
        k += len(fns)
    write(os.path.join(gen, 'decomp_data.cpp'), head + '#include "runtime.h"\n\nnamespace rt {\nextern const u8 g_decompData[] = {\n' +
          ''.join('    ' + ', '.join(str(x) for x in b[i:i + 32]) + ',\n' for i in range(0, len(b), 32)) + f'    0}};\nextern const u32 g_decompDataSize = {len(b)}u;\nextern const u32 g_decompFunctions = {count}u;\n' +
          ('' if a.test else 'extern const DecompCopy g_decompCopies[] = {\n' + ''.join(rows) + f'    {{0, 0, 0, 0, 0}}}};\nextern const u32 g_decompCopyCount = {len(own)}u;\nextern const u16 g_decompCopyUsers[] = {{\n' +
           ''.join('    ' + ', '.join(str(x) for x in users[i:i + 24]) + ',\n' for i in range(0, len(users), 24)) + '    0};\n') + '}\n')
    write(os.path.join(gen, 'decomp.h'), head + '#pragma once\n' + ''.join(f'#define R2_DECOMP_{at:08X} 1\n' for at in sorted(ctl.owner)))
    lines = [f'{at:08X} {names.game.name(at)}: {kept.get(at, "not in the decompilation")}' for at in starts if at not in ctl.owner]
    write(os.path.join(gen, 'decomp.txt'), '\n'.join(lines) + '\n')
    kinds = collections.Counter(re.sub(r'[@%]?\b(?:_Z\w+|[0-9A-F]{8}|fn_\w+)\b.*', '...', kept.get(at, 'not in the decompilation')) for at in starts if at not in ctl.owner)
    print(f'decomp: {count} of {len(starts)} functions from the decompilation, {len(lines)} stay recompiled, {len(b)} bytes of constants')
    print(f'  {len(own)} of the game\'s constants are in our code too, in {len(set(users))} functions (a mod that changes one gets the game\'s own function)')
    for why, n in kinds.most_common(40):
        print(f'  {n:5} {why}')
    odd = [(at, r[3].extra) for u in done for r in done[u].values() for at in [r[4]] if at and hasattr(r[3], 'extra')]
    print(f'  {len(odd)} functions read fewer registers than the recompiled code', [f'{x:08X} {" ".join(sorted(e))}' for x, e in odd[:12]])


if __name__ == '__main__':
    main()
