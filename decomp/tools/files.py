"""Where the game's original source files began and ended, as far as the module tells: files.py [--write]

The linker kept each file's functions, constants, data and variables together and in the same order, so:
  - a constant that is there twice belongs to two files (the compiler keeps one copy per file)
  - an actor's file mostly ends with the function that makes it (the caller of ActorNew)
  - functions that use the same constant, or variables nobody else uses, or take a neighbor's address, are in one file
A boundary where nothing says anything either way may be missing: two small files then look like one.
Writes config/files.tsv: first function, last function, how many, bytes, name (names given there by hand stay).
"""
import collections
import os
import re
import sys

from dol import ROOT, Game

LONGEST = 400           # functions in a file
REPEAT, SHARED, POINTER, ONLY_CALLER, PRIVATE, NEW_FILE, MAKER = 6.0, 5.0, 4.0, 0.7, 1.0, 0.4, 0.8
PATH = os.path.join(ROOT, 'config', 'files.tsv')


def main():
    g = Game()
    rod, data = [s for s in g.segments if 0x7F000000 < s[0] < 0x80000000 and len(s[1]) > 0x1000][1:]
    fns = [a for a in g.entries if 0x7F000000 < a < rod[0]]
    n, at = len(fns), {a: i for i, a in enumerate(fns)}
    literal, users, taken, callers = {}, collections.defaultdict(set), collections.defaultdict(set), collections.defaultdict(set)
    for i, a in enumerate(fns):
        for k, t in g.refs(a).items():
            op = g.word(a + k) >> 26
            if t in at:
                taken[at[t]].add(i)
            elif rod[0] <= t < rod[0] + len(rod[1]):
                users[t].add(i)
                if op in (48, 50):
                    literal[t] = g.bytes(t, 4 if op == 48 else 8)
            elif data[0] <= t < data[0] + len(data[1]) or g.is_bss(t):
                users[t].add(i)
        for k in range(0, g.size[a], 4):
            w = g.word(a + k)
            if w >> 26 == 18 and w & 1:
                t = (a + k + (w & 0x3FFFFFC) - ((w & 0x2000000) << 1)) & 0xFFFFFFFF
                if t in at and at[t] != i:
                    callers[at[t]].add(i)
    cross = [0.0] * (n + 1)         # what a boundary before function i would tear apart

    def link(p, q, weight):
        if 0 < q - p <= LONGEST:
            cross[p + 1] += weight
            cross[q + 1] -= weight
    for t, who in users.items():
        lo, hi = min(who), max(who)
        link(lo, hi, SHARED if t in literal else PRIVATE if hi - lo < 60 else 0)
    for t, who in taken.items():
        if len(who) == 1:
            link(*sorted((t, *who)), POINTER if abs(t - min(who)) < 60 else 0)
    for t, who in callers.items():
        if len(who) == 1:
            link(*sorted((t, *who)), ONLY_CALLER if abs(t - min(who)) < 60 else 0)
    for i in range(1, n + 1):
        cross[i] += cross[i - 1]
    maker = g.find('ActorNew')
    for i in range(1, n):
        cross[i] -= MAKER * (i - 1 in callers[at[maker]])
    # constants by their first user: the same value again means another file
    first = collections.defaultdict(list)
    for t, raw in literal.items():
        if max(users[t]) - min(users[t]) <= LONGEST:
            first[min(users[t])].append((raw, t))
    best, back = [0.0] + [1e18] * n, [0] * (n + 1)
    for i in range(n):              # a file that starts at i
        seen, repeats = {}, 0
        base = best[i] + NEW_FILE + (cross[i] if i else 0)
        for j in range(i, min(n, i + LONGEST)):
            for raw, t in first.get(j, ()):
                repeats += seen.setdefault(raw, t) != t
            cost = base + REPEAT * repeats
            if cost < best[j + 1]:
                best[j + 1], back[j + 1] = cost, i
            if repeats > 40:
                break
    cuts, j = [], n
    while j:
        cuts.append((back[j], j))
        j = back[j]
    cuts.reverse()
    named = {}
    if os.path.exists(PATH):
        for ln in open(PATH, encoding='utf-8'):
            p = ln.rstrip('\n').split('\t')
            if len(p) > 4 and p[4]:
                named[int(p[0], 16)] = p[4]
    rows = [(fns[i], fns[j - 1], j - i, sum(g.size[a] for a in fns[i:j])) for i, j in cuts]
    sizes = sorted(r[3] for r in rows)
    print(f'{len(rows)} files, {n} functions; bytes: median {sizes[len(sizes) // 2]}, largest {sizes[-6:]}; '
          f'{sum(r[2] == 1 for r in rows)} with one function; torn links {sum(cross[i] for i, _ in cuts if i):.0f}')
    if '--write' in sys.argv:
        with open(PATH, 'w', encoding='utf-8', newline='\n') as f:
            for a, b, count, size in rows:
                f.write(f'{a:08X}\t{b:08X}\t{count}\t{size}\t{named.get(a, "")}\n')


if __name__ == '__main__':
    main()
