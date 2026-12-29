"""Compile the decompiled units and check every function against the original game.

  check.py                       all units, in parallel
  check.py Player                units whose path contains the text
  check.py Player --fn LoseLife  only functions whose name contains the text
  check.py Player --diff LoseLife  also write both versions' instructions to build/diff/

Each function gets one grade:
  matching    the game's own compiler makes the game's instructions from it (tools/match.py)
  exact       the same instructions from clang
  equivalent  other instructions, but the same results, memory and calls in every emulated run
  mocked      the same, with every call to other functions logged and answered with made-up results
  rounding    equivalent or mocked, but some floats came out a last digit or so apart
  partial     no difference found, but the runs reached less than 3/4 of the game's code
  untested    can't be run (the reason follows)
  WRONG       a run differed: the C++ is not what the game does
"""
import argparse
import concurrent.futures as cf
import json
import os
import pickle
import re
import random
import struct
import subprocess
import sys
import time
import traceback

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import capstone  # noqa: E402

from bench import LIBC, OURS, QUANTIZERS, STUBS, Bench  # noqa: E402
from cxx import FLAGS, FLAGS_C, FLAGS_CPP, Cxx  # noqa: E402
from dol import R13, R2, ROOT, Game  # noqa: E402

CLANG = os.environ.get('CLANG', 'C:/msys64/ucrt64/bin/clang.exe' if os.name == 'nt' else '/opt/homebrew/opt/llvm/bin/clang')
OBJ = os.environ.get('MGS_OBJ', os.path.join(ROOT, 'build', 'obj'))
SRC = os.environ.get('MGS_SRC', os.path.join(ROOT, 'src'))
# clang's names for the 64-bit divisions and conversions, and the game's compiler's: the same arguments and results
LIBGCC = {'__divdi3': '__div2i', '__udivdi3': '__div2u', '__moddi3': '__mod2i', '__umoddi3': '__mod2u', '__floatdisf': '__cvt_sll_flt'}
APART = ['-mllvm', '-ppc-global-merge=false']      # each constant for itself, so that Obj.room knows where it ends
MD = capstone.Cs(capstone.CS_ARCH_PPC, capstone.CS_MODE_32 | capstone.CS_MODE_BIG_ENDIAN | capstone.CS_MODE_PS)


class Obj:
    """The parts of a relocatable PowerPC object the checks need."""

    def __init__(self, path, cxx):
        d = self.d = open(path, 'rb').read()
        self.cxx = cxx
        shoff, = struct.unpack_from('>I', d, 0x20)
        n, strndx = struct.unpack_from('>HH', d, 0x30)
        self.sec = []
        for i in range(n):
            name, typ, fl, _, off, size, link, info, align, entry = struct.unpack_from('>10I', d, shoff + 40 * i)
            self.sec.append(dict(n=name, type=typ, flags=fl, off=off, size=size, link=link, info=info, align=max(align, 1), entry=entry))
        for s in self.sec:
            s['name'] = self.cstr(self.sec[strndx]['off'] + s['n'])
        self.sym, self.rel = [], {}
        for s in self.sec:
            if s['type'] == 2:
                strs = self.sec[s['link']]['off']
                for o in range(s['off'], s['off'] + s['size'], 16):
                    nm, val, size, info, _, shndx = struct.unpack_from('>IIIBBH', d, o)
                    self.sym.append((self.cstr(strs + nm), info, shndx, val, size))
            elif s['type'] == 4:
                self.rel[s['info']] = [(o, i & 0xFF, i >> 8, a) for o, i, a in
                                       struct.iter_unpack('>IIi', d[s['off']:s['off'] + s['size']])]
        at = OURS
        for s in self.sec:
            if s['flags'] & 2:
                at = (at + s['align'] - 1) & -s['align']
                s['addr'] = at
                at += s['size']
        self.end = at
        self.starts = {}        # {section: where something in it begins that the code or data refer to}
        for rels in self.rel.values():
            for _, _, si, add in rels:
                _, _, sh, val, _ = self.sym[si]
                self.starts.setdefault(sh, set()).add(val + add)

    def room(self, at):
        """How many bytes from an address of ours on belong to the same constant or variable: what follows is another one's."""
        for i, s in enumerate(self.sec):
            if 'addr' not in s or not s['addr'] <= at < s['addr'] + s['size']:
                continue
            o, n, step = at - s['addr'], s['size'], max(s['entry'], 1)
            if s['flags'] & 0x30 == 0x30:           # strings, one after the other, of letters of 1 or 2 bytes
                raw = self.d[s['off']:s['off'] + n]
                return next((k + step - o for k in range(o, n, step) if not any(raw[k:k + step])), n - o)
            if s['flags'] & 0x10:                   # numbers of one size
                return step - o % step
            named = [val + size - o for _, _, sh, val, size in self.sym if sh == i and size and val <= o < val + size]
            return max(named) if named else min((x for x in self.starts.get(i, ()) if x > o), default=n) - o
        return 64

    def cstr(self, o):
        return self.d[o:self.d.index(b'\0', o)].decode()

    def address(self, sym, game):
        """The game's address of a symbol, by its C++ name."""
        if sym in self.cxx.fns:
            return game.find(self.cxx.fns[sym]['qual'])
        return game.find(LIBGCC.get(sym) or self.cxx.var_names.get(sym, sym))

    def functions(self, headers=False):
        """{name: (section, offset, size)} of the unit's functions, with headers also its copies of those in headers (weak)."""
        return {n: (sh, v, s) for n, i, sh, v, s in self.sym if i & 15 == 2 and sh and (i >> 4 == 1 or headers and i >> 4 == 2)}

    def objects(self):
        return {n: (sh, v, s) for n, i, sh, v, s in self.sym
                if i & 15 == 1 and i >> 4 and 0 < sh < 0xFF00 and self.sec[sh]['type'] != 8}

    def link(self, game, stub):
        """The object's image with relocations applied, and the names nobody knows."""
        out = bytearray(self.end - OURS)
        for s in self.sec:
            if 'addr' in s and s['type'] != 8:
                out[s['addr'] - OURS:s['addr'] - OURS + s['size']] = self.d[s['off']:s['off'] + s['size']]
        missing = set()
        for idx, rels in self.rel.items():
            if 'addr' not in self.sec[idx]:
                continue
            for off, typ, si, add in rels:
                name, info, sh, val, _ = self.sym[si]
                known = self.address(name, game) if name else None
                if known and (info & 15 == 1 or not sh or info & 15 == 2 and typ != 10):
                    t = known           # named data and functions' addresses are the game's own
                elif sh:
                    t = self.sec[sh]['addr'] + val
                else:
                    if name not in LIBC:
                        missing.add(name)
                    t = stub(name)
                self.patch(out, self.sec[idx]['addr'] + off, typ, (t + add) & 0xFFFFFFFF)
        return bytes(out), missing

    @staticmethod
    def patch(out, p, typ, t):
        o = p - OURS
        if typ in (1, 26):
            struct.pack_into('>I', out, o, (t - (p if typ == 26 else 0)) & 0xFFFFFFFF)
        elif typ in (4, 5, 6):
            struct.pack_into('>H', out, o, {4: t, 5: t >> 16, 6: (t + 0x8000) >> 16}[typ] & 0xFFFF)
        elif typ in (10, 18, 23):
            if not -0x2000000 <= t - p < 0x2000000:
                raise ValueError('branch out of reach')
            w, = struct.unpack_from('>I', out, o)
            struct.pack_into('>I', out, o, w & 0xFC000003 | (t - p) & 0x3FFFFFC)
        else:
            raise ValueError(f'relocation type {typ}')


# ---- reading instructions --------------------------------------------------------------------------------------------
def listing(code, at, meaning):
    """Instructions as text, with small-data and lis/addi addresses spelled out."""
    out, page = [], {}
    for k in range(0, len(code) - 3, 4):
        i = next(MD.disasm(code[k:k + 4], at + k), None)
        if i is None and code[k] == 0xFC and int.from_bytes(code[k:k + 4], 'big') & 0x7FF == 0x40:
            w = int.from_bytes(code[k:k + 4], 'big')
            out.append((k, 'fcmpo', f'cr{w >> 23 & 7}, f{w >> 16 & 31}, f{w >> 11 & 31}', ''))
            continue
        if i is None:
            out.append((k, '.long', code[k:k + 4].hex(), ''))
            continue
        m, ops, note = i.mnemonic, i.op_str, ''
        w = int.from_bytes(code[k:k + 4], 'big')
        op, d, a, imm = w >> 26, w >> 21 & 31, w >> 16 & 31, (w & 0xFFFF) - ((w & 0x8000) << 1)
        if op == 18:
            t = (w & 0x3FFFFFC) - ((w & 0x2000000) << 1) + (0 if w & 2 else at + k)
            if at <= t < at + len(code):
                ops = f'.{t - at:+#x}'
            else:
                ops = note = meaning(t)
                note = ''
        elif op == 16:
            t = (w & 0xFFFC) - ((w & 0x8000) << 1) + at + k
            ops = re.sub(r'0x[0-9a-f]+$', f'.{t - at:+#x}', ops)
        elif op == 15 and a == 0:
            page[d] = (imm << 16) & 0xFFFFFFFF
        elif op in (14, 24) or 32 <= op <= 55:
            src = d if op == 24 else a
            base = R13 if src == 13 else R2 if src == 2 else page.get(src)
            if base is not None:
                t = (base | w & 0xFFFF) if op == 24 else base + imm
                note = meaning(t & 0xFFFFFFFF)
                if op in (14, 24):
                    page[a if op == 24 else d] = t & 0xFFFFFFFF
            if op in (32, 33, 34, 35, 40, 41, 42, 43):
                page.pop(d, None)
            if base is not None and op in (33, 35, 37, 39, 41, 43, 45, 49, 51, 53, 55):       # with update
                page[a] = t & 0xFFFFFFFF
        if op == 18 and w & 1:
            page = {r: v for r, v in page.items() if r > 13}
        out.append((k, m, ops, note))
    return out


# ---- one unit --------------------------------------------------------------------------------------------------------
_game = None


def game():
    global _game
    if _game is None:
        _game = Game()
    return _game


def stem_of(unit):
    return os.path.splitext(unit)[0]


def object_path(unit):
    return os.path.join(OBJ, stem_of(unit)) + f'.{os.getppid()}.o'


def opened(src, obj):
    """A copy of the source in which what is private to the file (static at the start of a line) can be seen from outside: the
    test runs compare those functions too, and answer calls to them. An inline helper stays one."""
    with open(src, encoding='utf-8') as f:
        text = re.sub(r'^static (?!inline\b)', '', f.read(), flags=re.M)
    out = os.path.splitext(obj)[0] + os.path.splitext(src)[1]
    with open(out, 'w', encoding='utf-8', newline='\n') as f:
        f.write(f'#line 1 "{src}"\n'.replace('\\', '/') + text)
    return out


def split(unit, conf, only):
    """Compile a unit and say in how many parts to check it."""
    obj, src = object_path(unit), os.path.join(SRC, unit)
    os.makedirs(os.path.dirname(obj), exist_ok=True)
    flags = FLAGS + (FLAGS_C if unit.endswith('.c') else FLAGS_CPP) + ['-I', os.path.join(ROOT, 'include'), conf.get('opt', '-O2')] + APART + conf.get('flags', [])
    src = opened(src, obj)
    p = subprocess.run([CLANG, *flags, '-c', src, '-o', obj], capture_output=True, text=True)
    if p.returncode:
        return 0, p.stderr
    cxx = Cxx(CLANG, flags, src)
    os.remove(src)
    with open(obj + '.types', 'wb') as f:
        pickle.dump(cxx, f, pickle.HIGHEST_PROTOCOL)
    return max(1, min(8, (len(Obj(obj, cxx).functions()) + 39) // 40)), ''


def reads_more(g, at, sig, bench):
    """How many arguments a function reads beyond the ones its declaration has: (integers, floats)."""
    if sig is None or '...' in sig['type']:
        return 0
    n, f = int(bool(sig['cls'] and not sig['static'])), 0
    try:
        n += bench.ret_kind(sig)[0] == 'sret'
    except TypeError:
        return 0
    for t in sig['params']:
        full = bench.cxx.resolve(t, sig['cls'])
        if full in ('float', 'double'):
            f += 1
        else:
            n += n % 2 + 2 if bench.cxx.size(full) == 8 and full in ('long long', 'unsigned long long') else 1
    written, worst = set(), 0
    code = g.bytes(at, min(g.size[at], 400))
    for k in range(0, len(code) - 3, 4):
        w = int.from_bytes(code[k:k + 4], 'big')
        op, d, a, b = w >> 26, w >> 21 & 31, w >> 16 & 31, w >> 11 & 31
        if op in (16, 18, 19):      # beyond the first jump the order is no longer the program's
            break
        reads, puts = [], []
        if op in (14, 15) or 32 <= op <= 35 or 40 <= op <= 43:
            reads, puts = [a] if a else [], [d]
        elif op in (7, 8, 12, 13):
            reads, puts = [a], [d]
        elif op in (10, 11):
            reads = [a]
        elif 24 <= op <= 29 or op == 21:
            reads, puts = [d], [a]
        elif 36 <= op <= 39 or op in (44, 45):
            reads = [d] + ([a] if a else [])
        elif op == 31 and w >> 1 & 0x3FF in (0, 32, 266, 40, 235, 23, 87, 279, 343, 444, 28, 151, 215, 407):
            x = w >> 1 & 0x3FF
            reads = [d, b] + ([a] if a else []) if x in (151, 215, 407) else [d, b] if x in (444, 28) else [a, b] if a else [b]
            puts = [a] if x in (444, 28) else [] if x in (0, 32, 151, 215, 407) else [d]
        else:
            puts = [d, a] if op in (20, 23, 31, 46) else []
        for r in reads:
            if 3 + n <= r <= 10 and r not in written:
                worst = max(worst, r - 2 - n)
        written.update(puts)
    return worst


def unit_shapes(unit):
    """The builders in <Unit>.py next to the .c, only for this unit: they run after the ones in tools/shapes.py."""
    path, out = os.path.join(SRC, stem_of(unit) + '.py'), {}
    if os.path.exists(path):
        def shape(*names):
            def add(fn):
                for n in names:
                    before = out.get(n)
                    out[n] = fn if not before else lambda *a, f=fn, b=before: (b(*a), f(*a))
                return fn
            return add
        with open(path, encoding='utf-8') as f:
            exec(compile(f.read(), path, 'exec'), {'shape': shape, 'struct': struct, 'random': random, '__name__': unit})
    return out


def useless(conf, cxx, g):
    """Settings that reach nothing: a field under another class, a function or variable that isn't there."""
    have = {((own or '').split('::(')[0], field) for fields in cxx.records.values() for _, _, _, _, field, own in fields}
    have |= {('', f) for _, f in have} if '' in conf.get('types', {}) else set()
    out = [f'{c}.{f}' for c, fields in conf.get('types', {}).items() if isinstance(fields, dict) for f in fields if (c, f) not in have]
    quals = {f['qual'] for f in cxx.fns.values()} | {f['name'] for f in cxx.fns.values()}
    out += [n for key in ('args', 'logged', 'differs') for n in conf.get(key, {}) if n not in quals]
    out += [n for n in conf.get('globals', {}) if not g.find(n)]
    return out


def same_strings(a, b, g, ours):
    """The game's data, with its pointers to text replaced by ours where ours lead to the same text."""
    out = bytearray(a)
    for i in range(0, len(a) - 3 if a != b else 0, 4):
        p, q = (int.from_bytes(x[i:i + 4], 'big') for x in (a, b))
        if p == q or not OURS <= q < OURS + len(ours):
            continue
        text = ours[q - OURS:].split(b'\0', 1)[0]
        if g.bytes(p, len(text) + 1) == text + b'\0':
            out[i:i + 4] = b[i:i + 4]
    return bytes(out)


FEW = 12        # runs in a check of everything for a function that match.py proves already: enough to see a unit that went off


def check_unit(unit, conf, runs, seconds, diff, only, part, parts, proven=()):
    obj, g = object_path(unit), game()
    g.enter(unit)
    with open(obj + '.types', 'rb') as f:
        cxx = pickle.load(f)
    o = Obj(obj, cxx)
    ours, missing = o.link(g, lambda n: STUBS)
    # what the unit only declares, and its own variables that start as zero
    wanted = {n for n, i, sh, _, _ in o.sym if not sh or i & 15 == 1 and sh < 0xFF00 and o.sec[sh]['type'] == 8}
    variables = sorted((o.address(n, g), t) for n, t in cxx.vars.items() if n in wanted and o.address(n, g))
    bench, skip = None, conf.get('skip', {})
    rows, seen = [], set()
    for sym, (sh, v, size) in sorted(o.functions().items(), key=lambda x: o.address(x[0], g) or 0):
        theirs = o.address(sym, g)
        name = cxx.fns[sym]['qual'] if sym in cxx.fns else sym
        if theirs not in g.size:
            if name in conf.get('expanded', ()):        # the game has it only inside its callers
                continue
            if part == 0 and not any(s == sym and i >> 4 == 2 for s, i, *_ in o.sym):
                rows.append((0, name, 0, 'NOT IN GAME', 'no function has this name or address'))
            continue
        if only and only not in name or theirs in seen:
            continue
        seen.add(theirs)
        if len(seen) % parts != part:
            continue
        tsize, at = g.size[theirs], o.sec[sh]['addr'] + v
        la = listing(g.bytes(theirs, tsize), theirs, g.name)
        means = {a: g.name(x) for a, x in ((o.sec[h]['addr'] + q, o.address(s, g)) for s, (h, q, _) in o.functions(True).items()) if x}
        lb = listing(ours[at - OURS:at - OURS + size], at, lambda t: means.get(t) or g.name(t))
        if diff and diff in name:
            os.makedirs(os.path.join(ROOT, 'build', 'diff'), exist_ok=True)
            with open(os.path.join(ROOT, 'build', 'diff', re.sub(r'\W', '_', name) + '.txt'), 'w') as f:
                for title, rows_ in (('GAME', la), ('OURS', lb)):
                    f.write(title + '\n' + ''.join(f'{k:5x}  {m:9} {p:30} {n}\n' for k, m, p, n in rows_) + '\n')
        if [x[1:3] for x in la] == [x[1:3] for x in lb] and [x[3] for x in la] == [x[3] for x in lb]:
            rows.append((theirs, name, tsize, 'exact', ''))
            continue
        if sym in skip or name in skip:
            rows.append((theirs, name, tsize, 'untested', skip.get(name) or skip.get(sym)))
            continue
        if bench is None:
            bench = Bench(g, o, ours, cxx, conf.get('types', {}), variables,
                          {o.address(s, g) for s in o.functions(True)})
            bench.steps, bench.args = conf.get('steps', bench.steps), conf.get('args', {})
            bench.calls = conf.get('calls', bench.calls)
            cxx.memo.clear()
            bench.shapes = cxx.memo['shapes'] = unit_shapes(unit)
            bench.lists = conf.get('lists', {})
            bench.quantizers = {**QUANTIZERS, **{int(i): v for i, v in conf.get('quantizers', {}).items()}}
            bench.finite = conf.get('finite', False)
            bench.ranges = {g.find(n): v for n, v in conf.get('globals', {}).items()}
            bench.set_ours(o.link(g, lambda n: bench.stub(n, next((f for f in cxx.fns.values() if f['name'] == n), None)))[0])
        sig, few = cxx.fns.get(sym), theirs in proven
        logged = conf.get('logged', {}).get(name)       # why it can only run with logged calls
        try:
            ok, why, cover, near = bench.compare(theirs, sig, tsize, at, min(runs, FEW) if few else runs, seconds, bool(logged))
            grade = 'mocked' if logged else 'equivalent'
            if few and ok is not False:
                rows.append((theirs, name, tsize, 'equivalent', ''))
                continue
            if ok and 0.4 < cover < 0.75:       # a little luck may be all that's missing
                more = bench.compare(theirs, sig, tsize, at, 6 * runs, 2 * seconds, bool(logged))
                if more[0] is not None:
                    ok, why, cover, near = more
            if logged:
                why += f'; logged calls only: {logged}'
            elif ok is None or ok and cover < 0.75:
                two = bench.compare(theirs, sig, tsize, at, runs, seconds, True)
                if ok is None or two[0] is False or two[2] > cover:
                    ok, why, cover, near = two
                    grade = 'mocked'
            elif ok:        # what the real functions did with their arguments may not show, so compare the calls too
                two = bench.compare(theirs, sig, tsize, at, runs, seconds, True)
                if two[0] is False:
                    ok, why = False, 'with logged calls: ' + two[1]
        except (TypeError, RecursionError) as e:
            bench.e.restore(1)
            bench.e.restore(0)
            bench.e.level(0)
            f = traceback.extract_tb(e.__traceback__)[-1]      # a mistake in a unit's .py builder shows only here
            rows.append((theirs, name, tsize, 'untested', f'{type(e).__name__} in {os.path.basename(f.filename)}:{f.lineno}: {e}'))
            continue
        if ok and near:
            grade = 'rounding'
        if ok and cover < 0.75:
            grade = 'partial'
        short = []
        for k in range(0, tsize, 4):       # calls whose declarations leave arguments out
            w = g.word(theirs + k)
            if w >> 26 == 18 and w & 1:
                t = (theirs + k + (w & 0x3FFFFFC) - ((w & 0x2000000) << 1)) & 0xFFFFFFFF
                if t in bench.sigs and t in g.size and reads_more(g, t, bench.sigs[t], bench) and g.name(t) not in short:
                    short.append(g.name(t))
        if ok and grade == 'mocked' and short:
            ok, why = None, 'declared with too few arguments: ' + ' '.join(short)
        rows.append((theirs, name, tsize, grade if ok else 'WRONG' if ok is False else 'untested', why))
    for sym, (sh, v, size) in sorted(o.objects().items()) if part == 0 else ():
        theirs = o.address(sym, g)
        if not theirs or only and only not in sym:
            continue
        at = o.sec[sh]['addr'] + v
        a, b = g.bytes(theirs, size), ours[at - OURS:at - OURS + size]
        a = same_strings(a, b, g, ours)
        rows.append((theirs, cxx.var_names.get(sym, sym), 0, 'exact data' if a == b else 'WRONG DATA', '' if a == b else
                     f'first difference at {next((i for i, (x, y) in enumerate(zip(a, b)) if x != y), len(a)):#x}'))
    idle = useless(conf, cxx, g)
    return rows, '; '.join(x for x in ('unknown names: ' + ' '.join(sorted(missing)) if missing else '',
                                       'settings that reach nothing: ' + ' '.join(idle) if idle else '') if x)


def of_match(grade, why, known):
    """What to say of the test runs of a function that match.py proves."""
    if grade == 'WRONG':
        return f'the test runs differ: {known}' if known else 'but the test runs say ' + why
    more = '' if grade in ('exact', 'equivalent', 'rounding') else 'the test runs: mocked' if grade == 'mocked' else f'the test runs: {grade}, {why}'
    if known and why and grade not in ('partial', 'untested'):      # with only a few runs there is no why
        more += ('; ' if more else '') + 'the test runs agree: it needs no line in "differs"'
    return more


GOOD = ('matching', 'exact', 'equivalent', 'mocked', 'rounding')
PROBLEMS = ('WRONG', 'WRONG DATA', 'NOT IN GAME')


SKIPPED = []        # units unit_list left out because their settings can't be read


def unit_list(only=''):
    """Every .c and .cpp in src/ with its settings: an optional .json next to it (opt, flags, types, skip ...) on top of the
    _all.json of its folder."""
    out = {}
    for d, _, files in os.walk(SRC):
        for f in files:
            if f.endswith(('.c', '.cpp')):
                out[os.path.relpath(os.path.join(d, f), SRC).replace(os.sep, '/')] = d
    keep, asked = set(), set()
    for o in only.split(','):       # a whole name takes that unit alone, not Engine/ObjectPass with Engine/Object
        whole = {u for u in out if o in (u, stem_of(u), os.path.basename(stem_of(u)))}
        asked |= whole
        keep |= whole or {u for u in out if o in u}

    def settings(path):
        for k in range(4):          # another writer's file may be empty or half written for a moment
            try:
                with open(path, encoding='utf-8') as f:
                    return json.load(f)
            except FileNotFoundError:
                return {}
            except ValueError as e:
                wrong = f'{os.path.relpath(path, SRC)} is not valid JSON ({e})'
            time.sleep(0.3)
        raise ValueError(wrong)
    todo = {}
    SKIPPED.clear()
    for u in sorted(keep):
        try:
            todo[u] = {**settings(os.path.join(out[u], '_all.json')), **settings(os.path.join(SRC, stem_of(u) + '.json'))}
        except ValueError as e:
            if u in asked:
                sys.exit(f'{u}: {e}')
            print(f'warning: {u} is left out: {e}', file=sys.stderr)
            SKIPPED.append(u)
    return todo


def main():
    import match
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument('only', nargs='*')
    ap.add_argument('--fn', default='')
    ap.add_argument('--runs', type=int, default=600)
    ap.add_argument('--seconds', type=float, default=3, help='the most time for one function')
    ap.add_argument('--diff', default='')
    ap.add_argument('--full', action='store_true', help='with no unit named: as many runs for functions that match, too')
    ap.add_argument('--quiet', action='store_true', help='only the totals and problems')
    ap.add_argument('--jobs', type=int, default=max(1, min(8, (os.cpu_count() or 2) // 2)))
    a = ap.parse_args()
    if '' in a.only:
        sys.exit('an empty unit name (a shell variable that is not set?); no name at all means every unit')
    a.fn, a.only = a.fn or a.diff, ','.join(a.only)
    todo = unit_list(a.only)
    if not todo:
        sys.exit('no such unit in src/')
    total, size, bad, report = {}, {}, 0, {}
    with cf.ProcessPoolExecutor(a.jobs) as ex:
        first = {u: ex.submit(split, u, c, a.fn) for u, c in todo.items()}
        jobs, same, exact = {}, {}, {}
        if os.path.exists(match.MWCC):
            os.makedirs(match.OUT, exist_ok=True)
            same = {u: ex.submit(match.with_odd, u, c) for u, c in todo.items()}
        for u, c in todo.items():
            n, err = first[u].result()
            got = same[u].result()[0][0] if u in same and not (a.only or a.fn or a.full) else ()
            proven = {r[0] for r in got or () if not r[4]}
            jobs[u] = err or [ex.submit(check_unit, u, c, a.runs, a.seconds, a.diff, a.fn, i, n, proven) for i in range(n)]
        failed = []
        for unit, parts in jobs.items():
            rows, msg = [], ''
            if isinstance(parts, str):
                rows, msg, parts = None, parts, []
            for f in parts:
                try:
                    more, msg = f.result()
                    rows += more
                except Exception as e:  # noqa: BLE001 - one unit's trouble must not hide the others' results
                    rows, msg = None, 'checker error: ' + ''.join(traceback.format_exception(type(e), e, e.__traceback__))[-1500:]
                    break
            stem = os.path.join(OBJ, stem_of(unit))
            for end in ('.o', '.o.types'):
                if os.path.exists(f'{stem}.{os.getpid()}{end}') and rows is not None:
                    os.replace(f'{stem}.{os.getpid()}{end}', stem + end)
            if rows is None:
                print(f'== {unit}: FAILED\n{msg}')
                failed.append(unit)
                bad += 1
                continue
            rows.sort()
            if unit in same:
                (got, text), odd, data = same[unit].result()
                if got is None:
                    print(f'   {unit} does not compile with the game\'s compiler: see tools/match.py')
                hit = {r[0] for r in got or () if not r[4]}
                exact[unit] = [(r[0], r[1], r[2], 'matching', 'not run') for r in got or () if not r[4]]
                rows += [(0, v, 0, 'WRONG DATA', 'by tools/match.py: ' + why) for v, why in data.items()]
                known = todo[unit].get('differs', {})
                rows = [(at, n, sz, 'matching', of_match(grade, why, known.get(n))) if at in hit and sz else
                        (at, n, sz, grade, why + (f'; CONSTANTS THE GAME DOES NOT LOAD: {" ".join(odd[at])}' if odd.get(at) else ''))
                        for at, n, sz, grade, why in rows]
            report[unit] = rows
            print(f'== {unit}' + (f'  ({msg})' if msg else ''))
            for at, name, sz, grade, why in rows:
                total[grade] = total.get(grade, 0) + 1
                size[grade] = size.get(grade, 0) + sz
                bad += grade in PROBLEMS
                if not a.quiet or grade not in GOOD + ('exact data',):
                    print(f'  {grade:12}{sz:6}  {at:08X} {name}  {why}')
    seen = {r[0] for rows in report.values() for r in rows if r[2]}
    for unit, rows in exact.items():        # what the test runs don't list: assembly, static initializers
        for r in rows:
            if r[0] not in seen and not a.fn:
                seen.add(r[0])
                report[unit].append(r)
                total['matching'], size['matching'] = total.get('matching', 0) + 1, size.get('matching', 0) + r[2]
                if not a.quiet:
                    print(f'  matching    {r[2]:6}  {r[0]:08X} {r[1]}  not run ({unit})')
    print(', '.join(f'{v} {k} ({size[k]} bytes)' for k, v in sorted(total.items())) + (f'; {len(failed)} FILES FAILED: {" ".join(failed)}' if failed else '') +
          (f'; {len(SKIPPED)} LEFT OUT, their .json is broken: {" ".join(SKIPPED)}' if SKIPPED else ''))
    if not a.only and not a.fn:
        with open(os.path.join(ROOT, 'build', 'report.json'), 'w') as f:
            json.dump(report, f, indent=1)
    sys.exit(1 if bad else 0)


if __name__ == '__main__':
    main()
