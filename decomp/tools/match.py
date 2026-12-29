"""Compile units with the game's own compiler and compare the instructions with the game's.

  match.py                    all units: how many functions come out exactly the same
  match.py Stats              one unit, function by function
  match.py Stats --diff Tick,7F0461A4      both versions side by side (stays on this PC): * other code, # the same text but
                                           another address or other contents behind it
  match.py Stats --src build/scratch/me/Stats.c    a variant of the unit's file, with the unit's settings
  match.py Stats --off        only what doesn't match

A match proves more than check.py: the types, the order of statements and the inlining are the original's as well. A few
differing words often name the mistake (cmpwi / cmplwi: signedness; lbz + extsb: a signed byte; other registers: order of
declarations or statements).
"""
import argparse
import bisect
import concurrent.futures as cf
import difflib
import os
import re
import struct
import subprocess
import sys

from check import SKIPPED, SRC, listing, stem_of, unit_list
from dol import ROOT, Game

MWCC = os.path.abspath(os.environ.get('MWCC', os.path.join(ROOT, 'toolchains', 'mwcc', 'GC', '1.3.2', 'mwcceppc.exe')))
FLAGS = '-c -proc gekko -nodefaults -Cpp_exceptions off -RTTI off -fp hard -enum int -maxerrors 3 -once'.split()
GAME = '-O4,s -use_lmw_stmw on -fp_contract on -pool off -inline off -sdata 0 -sdata2 0'.split()       # the module; other code says "mwcc" in its .json
OUT = os.path.join(ROOT, 'build', 'match')
WRAP = [] if os.name == 'nt' else [os.environ.get('WIBO', os.path.join(ROOT, 'toolchains', 'wibo'))]      # runs the Windows program
G = None
DATA = {}        # {variable: how its contents differ from the game's}
ODD = {}         # {address: float constants that the game's function doesn't load}


def game():
    global G
    G = G or Game()
    return G


def plain(sym):
    """Class::Method or Name from CodeWarrior's Method__5ClassFv, Name__Fv."""
    m = re.match(r'(.+?)__(?=Q?\d|C?F)(?:Q\d)?(.*)$', sym)
    if not m:
        return sym
    cls, rest = [], m[2]
    while rest and rest[0].isdigit():
        n = re.match(r'\d+', rest)[0]
        cls.append(rest[len(n):len(n) + int(n)])
        rest = rest[len(n) + int(n):]
    return '::'.join([*cls, m[1]])


def read(path):
    """{function: [words, {offset: (type, symbol, addend, bytes of a local constant, what those bytes point at)}]}.
    The bytes are None for what the file only declares. For a
    section's own symbol the last part has the names and offsets of what is in the section."""
    d = open(path, 'rb').read()
    sh, = struct.unpack_from('>I', d, 0x20)
    n, = struct.unpack_from('>H', d, 0x30)
    sec = [struct.unpack_from('>10I', d, sh + 40 * i) for i in range(n)]
    text = lambda o: d[o:d.index(b'\0', o)].decode('latin1')
    sym = []
    for s in sec:
        if s[1] == 2:
            for o in range(s[4], s[4] + s[5], 16):
                name, v, size, info, _, shn = struct.unpack_from('>IIIBBH', d, o)
                sym.append((text(sec[s[6]][4] + name), v, size, info, shn))
    rel, points = {}, {}
    for s in sec:
        if s[1] == 4:
            points[s[7]] = [(o, sym[i >> 8][0], a) for o, i, a in struct.iter_unpack('>IIi', d[s[4]:s[4] + s[5]]) if i & 255 == 1]
    for s in sec:
        if s[1] == 4:
            for o, i, a in struct.iter_unpack('>IIi', d[s[4]:s[4] + s[5]]):
                name, v, size, info, shn = sym[i >> 8]
                more = [(x - v - a, n, b) for x, n, b in points.get(shn, ()) if v + a <= x < v + size]
                if name.startswith('...'):
                    more = [(n, w) for n, w, _, _, h in sym if h == shn and not n.startswith(('...', '@', '.'))]
                raw = d[sec[shn][4] + v + a:sec[shn][4] + v + size] if 0 < shn < 0xFF00 and sec[shn][1] == 1 and not sec[shn][2] & 4 else b'' if shn else None
                rel[s[7], o & ~3] = i & 255, name, a, raw, more
    out = {}
    for name, v, size, info, shn in sym:
        if info & 15 == 2 and size and 0 < shn < 0xFF00:
            raw = d[sec[shn][4] + v:sec[shn][4] + v + size]
            out[name] = [w for w, in struct.iter_unpack('>I', raw)], {o - v: r for (s, o), r in rel.items() if s == shn and v <= o < v + size}
    return out


def target(g, at, w):
    """The address the game's instruction points at, when it can tell alone."""
    from dol import R13, R2
    op, reg = w >> 26, w >> 16 & 31
    if op == 18:
        off = w & 0x3FFFFFC
        return (at + off - (off >> 25 << 26)) & 0xFFFFFFFF
    if reg in (2, 13) and op in (14, *range(32, 56)):
        return (R2 if reg == 2 else R13) + (w & 0xFFFF) - ((w & 0x8000) << 1)
    return None


def address(g, sym):
    return g.find(plain(sym)) if not sym.startswith(('@', '...')) else None


# the functions the compiler calls by itself: names of its own, so a wrong one (an unsigned division) must be told by address
HELPERS = {'__div2u': 0x8000DD78, '__div2i': 0x8000DE64, '__mod2u': 0x8000DF9C, '__mod2i': 0x8000E080, '__shl2i': 0x8000E18C,
           '__shr2u': 0x8000E1B0, '__shr2i': 0x8000E1D4, '__cvt_sll_flt': 0x8000E1FC, '__cvt_dbl_usll': 0x8000E2B0,
           '__cvt_fp2unsigned': 0x8000DBEC}


def same_place(g, t, name, add, raw, more, at=0):
    """Whether the game's address t can be what our symbol stands for: the same place if its name is known, the same
    contents if it is ours (strings, jump tables, constant lists). at: the function that refers to it."""
    known = address(g, name)
    same = g.copies.get(plain(name), ())
    if t in same and not g.own:         # no list says where this file is: the copy next to the caller at, or any (tools/helpers.py)
        i = bisect.bisect_left(same, at)
        return not at or t in same[max(i - 1, 0):i + 1]
    if known:
        if t == known + add and any(raw or b'') and not same_contents(g, t, name, raw, more):
            theirs = g.bytes(t, len(raw)) or b''
            k = next((k for k in range(0, len(raw), 4) if theirs[k:k + 4] != raw[k:k + 4] and not any(o == k for o, _, _ in more)), 0)
            DATA[plain(name)] = f'at +{add + k:x}: game {theirs[k:k + 4].hex()}, ours {raw[k:k + 4].hex()}'
        return t == known + add
    if name.startswith('...'):
        bases = {address(g, n) - v for n, v in more if address(g, n)}
        return not bases or t - add in bases
    if same:
        return False        # a header's function, and t is none of its copies
    if not raw:
        return HELPERS.get(plain(name), 0 if raw is None else t) == t       # a name nobody knows proves nothing
    return same_contents(g, t, name, raw, more)


def same_contents(g, t, name, raw, more):
    theirs, skip = g.bytes(t, len(raw)), set()
    if len(theirs or b'') < len(raw):
        return False
    for o, n, a in more:
        skip.update(range(o, o + 4))
        to = address(g, n)
        if to and int.from_bytes(theirs[o:o + 4], 'big') != to + a:
            return False
    if name.startswith('__vt__'):       # begins with the type's description, which this build leaves out
        skip.update(range(4))
    return all(k in skip or theirs[k] == raw[k] for k in range(len(raw)))


def pairs(g, at, words, rel):
    """{offset: address} for the game's lis + addi (or load) pairs, matched up by our relocations."""
    out, high = {}, {}
    for o in sorted(rel):
        typ, name, add = rel[o][:3]
        if typ == 6:
            high.setdefault((name, add), []).append(o)
    for o in rel:
        typ, name, add = rel[o][:3]
        if typ == 4 and o < g.size[at]:
            his = {(g.word(at + h) & 0xFFFF) << 16 for h in high.get((name, add), ()) if h < g.size[at]}
            if len(his) == 1:
                lo = g.word(at + o) & 0xFFFF
                out[o] = (his.pop() + lo - ((lo & 0x8000) << 1)) & 0xFFFFFFFF
    return out


def differs(g, at, words, rel):
    """Indexes of the words that aren't the game's. A wrong callee, variable or constant counts."""
    bad, far = [], pairs(g, at, words, rel)
    for k in range(max(g.size[at] // 4, len(words))):
        if k >= len(words) or 4 * k >= g.size[at]:
            bad.append(k)
            continue
        theirs, ours, r = g.word(at + 4 * k), words[k], rel.get(4 * k)
        if r is None:
            same = theirs == ours
        else:
            typ, name, add, raw, more = r
            mask = 0xFC000003 if typ == 10 else 0xFFE00000 if typ == 109 else 0xFFFF0000
            same = theirs & mask == ours & mask
            t = far.get(4 * k) or target(g, at + 4 * k, theirs)
            if same and t:
                same = same_place(g, t, name, add, raw, more, at)
        if not same:
            bad.append(k)
    return bad


def split_addresses(g, at):
    """Offsets of the game's lis + addi (or load) pairs that make an address: only their registers can be compared."""
    out, high = set(), {}
    for k in range(0, g.size[at], 4):
        w = g.word(at + k)
        op, d, a, imm = w >> 26, w >> 21 & 31, w >> 16 & 31, ((w & 0xFFFF) ^ 0x8000) - 0x8000
        if op == 15 and not a:
            high[d] = k, imm << 16
            continue
        if (op == 14 or 32 <= op <= 55) and a in high and g.bytes(t := high[a][1] + imm & 0xFFFFFFFF, 1) or \
                (op == 14 or 32 <= op <= 55) and a in high and g.is_bss(t):
            out |= {k, high[a][0]}
        if op == 14 or 32 <= op <= 35 or 40 <= op <= 43:
            high.pop(d, None)
        if op & 1 and 33 <= op <= 55 and op != 47:      # with update: the base is the whole address from here on
            high.pop(a, None)
    return out


def side_by_side(g, at, words, rel, bad):
    a = [x[1:3] for x in listing(g.bytes(at, g.size[at]), at, g.name)]
    b = [x[1:3] for x in listing(b''.join(w.to_bytes(4, 'big') for w in words), at, lambda t: '')]
    # an address in two halves: ours are still empty, so only the registers count here, and same_place says whether it is the same one
    refs = g.refs(at)
    halves = split_addresses(g, at), {k for k, r in rel.items() if r[0] in (4, 6)}
    bare = lambda o: re.sub(r'-?\b(0x[0-9a-f]+|\d+)\b', '', o)
    key = lambda rows, side: [(m, '' if (o.endswith(('(r2)', '(r13)', '(0)')) or m == 'bl') else bare(o) if 4 * i in halves[side] else
                               re.sub(r'\.[+-]0x\w+', '', o)) for i, (m, o) in enumerate(rows)]
    out = ''
    for op, i, j, k, n in difflib.SequenceMatcher(None, key(a, 0), key(b, 1), autojunk=False).get_opcodes():
        for q in range(max(j - i, n - k)):
            x = a[i + q] if i + q < j else ('', '')
            y = b[k + q] if k + q < n else ('', '')
            r = rel.get(4 * (k + q)) if k + q < n else None
            if op == 'equal' and len(a) != len(b) and r and r[0] in (4, 109):       # the words are not at the same offsets
                t = refs.get(4 * (i + q))
                off = bool(t) and not same_place(g, t, *r[1:], at)
            else:
                off = len(a) == len(b) and k + q in bad
            mark = '*' if op != 'equal' and (x != y or not x[0]) else '#' if off else ' '       # '#': the same text, but another address or contents
            out += f'{4 * (i + q) if i + q < j else 0:5x} {mark} {x[0]:8}{x[1]:30} | {y[0]:8}{y[1]:30}{" ; " + r[1] if r else ""}\n'
    return out


def odd_constants(g, at, words, rel):
    """Float constants of ours that the game's function doesn't load: one wrong bit looks like rounding in a run."""
    theirs, refs = set(), g.refs(at)
    for k in range(0, g.size[at], 4):
        w = g.word(at + k)
        n = {48: 4, 50: 8}.get(w >> 26)
        t = n and refs.get(k)
        if t:
            theirs.add(g.bytes(t, n))
    mine = {r[3][:n] for k, r in rel.items() if k // 4 < len(words) and r[1].startswith('@') and r[3]
            for n in [{48: 4, 50: 8}.get(words[k // 4] >> 26)] if n}
    return sorted(x.hex() for x in mine - theirs)


def paired(g, at):
    return any(g.word(at + k) >> 26 in (4, 56, 57, 60, 61) for k in range(0, g.size[at], 4))


def named(diff, at, name):
    return bool({name, name.split('::')[-1], f'{at:08X}', f'fn_{at:08X}'} & set(diff.split(',')))


def unit(name, conf, diff='', src=''):
    g, src = game(), src or os.path.join(SRC, name)
    g.enter(name)
    obj = os.path.join(OUT, stem_of(name) + f'.{os.getpid()}.o')     # one process, one object at a time
    os.makedirs(os.path.dirname(obj), exist_ok=True)
    mwcc = os.path.join(os.path.dirname(os.path.dirname(MWCC)), conf['compiler'], 'mwcceppc.exe') if 'compiler' in conf else MWCC
    lang = ['-lang=c'] if name.endswith('.c') else ['-lang=c++', '-bool', 'on']
    # to the compiler something that begins with / is an option, so elsewhere than on Windows the paths start at OUT
    inc, src, out = (os.path.abspath(p) if os.name == 'nt' else os.path.relpath(os.path.realpath(p), os.path.realpath(OUT))
                     for p in (os.path.join(ROOT, 'include'), src, obj))
    p = subprocess.run([*WRAP, mwcc, *FLAGS, *lang, *conf.get('mwcc', GAME), '-i', inc, src, '-o', out],
                       capture_output=True, text=True, cwd=OUT)
    if p.returncode or not os.path.exists(obj):
        return None, re.sub(r'#?\s*\n[#\s]*', ' ', p.stdout + p.stderr).strip()[:500]
    rows, extra = [], ''
    try:
        found = read(obj)
    finally:
        os.remove(obj)
    for sym, (words, rel) in found.items():
        full = plain(sym)
        at = g.find(full)
        if sym.startswith('__sinit_') and 'sinit' in conf:       # it is named after our file
            full, at = '__sinit', int(conf['sinit'], 16)
        if at not in g.size:
            continue
        bad = differs(g, at, words, rel)
        rows.append((at, full, g.size[at], len(words) * 4, len(bad)))
        if bad:
            ODD[at] = odd_constants(g, at, words, rel)
        if named(diff, at, full):
            extra += f'{full}: the game | ours\n' + side_by_side(g, at, words, rel, bad)
    return sorted(rows), extra


def with_odd(*args):
    ODD.clear()
    DATA.clear()
    return unit(*args), dict(ODD), dict(DATA)


def main():
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument('only', nargs='*')
    ap.add_argument('--diff', default='')
    ap.add_argument('--src', default='')
    ap.add_argument('--off', action='store_true')
    ap.add_argument('--jobs', type=int, default=4)
    a = ap.parse_args()
    if '' in sys.argv[1:]:
        sys.exit('an empty unit name (a shell variable that is not set?); no name at all means every unit')
    todo = unit_list(','.join(a.only))
    if not todo:
        sys.exit('no such unit in src/')
    if a.src and len(todo) != 1:
        sys.exit('--src goes with one unit')
    os.makedirs(OUT, exist_ok=True)
    fn = fb = tn = tb = 0
    broken = []
    with cf.ProcessPoolExecutor(a.jobs) as ex:
        jobs = {u: ex.submit(with_odd, u, c, a.diff, a.src and os.path.abspath(a.src)) for u, c in todo.items()}
        for u, j in jobs.items():
            (rows, text), odd, data = j.result()
            if rows is None:
                broken.append(u)
                print(f'{u}: does not compile: {text}')
                continue
            good = [r for r in rows if not r[4]]
            fn, fb, tn, tb = fn + len(good), fb + sum(r[2] for r in good), tn + len(rows), tb + sum(r[2] for r in rows)
            print(f'{u}: {len(good)} of {len(rows)} functions match')
            if len(todo) == 1:
                for at, name, size, ours, bad in rows:
                    if not bad and a.off or a.diff and not named(a.diff, at, name):
                        continue
                    print(f'  {"match" if not bad else f"{bad} words":10} {at:08X} {name}' + (f'  size {size:#x}, ours {ours:#x}' if size != ours else '') +
                          ('  has paired-single code' if bad and paired(game(), at) else '') +
                          (f'  constants the game does not load: {" ".join(odd[at])}' if odd.get(at) else ''))
            for n, why in data.items():
                print(f'  WRONG DATA {n} {why}')
            if text:
                print(text)
            elif a.diff:
                print(f'  nothing in {u} is called {a.diff}')
    if broken:
        print(f'{len(broken)} UNITS DO NOT COMPILE and are not in the total: {" ".join(broken)}')
    if SKIPPED:
        print(f'{len(SKIPPED)} units left out, their .json is broken: {" ".join(SKIPPED)}')
    print(f'{fn} of {tn} functions match, {fb} of {tb} bytes')
    return 1 if broken else 0


if __name__ == '__main__':
    sys.exit(main())
