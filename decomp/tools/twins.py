"""Functions that are there more than once: each file kept its own copy of small helpers, and whole effects were copied and changed.

  twins.py               how much of the game is repeated
  twins.py 7F25D220      a function's twins, and where one of them is already written
  twins.py --write       config/twins.tsv: every group of the same code, for brief.py
"""
import collections
import os
import re
import sys

from dol import ROOT, Game

PATH = os.path.join(ROOT, 'config', 'twins.tsv')


def key(g, a):
    """The code without what depends on where it lies: addresses, and the targets of calls."""
    refs, out = g.refs(a), []
    for k in range(0, g.size[a], 4):
        w = g.word(a + k)
        if w >> 26 == 18 and w & 1:
            w &= 0xFC000003
        elif k in refs or w >> 26 == 15 and w >> 16 & 31 == 0 and w & 0xFFFF >= 0x7F00:
            w &= 0xFFFF0000
        out.append(w)
    return tuple(out)


def groups(g):
    same = collections.defaultdict(list)
    for a in g.entries:
        same[key(g, a)].append(a)
    return [v for v in same.values() if len(v) > 1]


def written():
    """{address: (unit, source)} of what src/ already has, by the units' name lists."""
    out, lists = {}, os.path.join(ROOT, 'config', 'names')
    for p in os.listdir(lists):
        unit = p[:-4].replace('_', '/', 1)
        for end in ('.c', '.cpp'):
            path = os.path.join(ROOT, 'src', unit + end)
            if os.path.exists(path):
                text = open(path, encoding='utf-8').read()
                for m in re.finditer(r'^([0-9A-F]{8})\s+(\w+)', open(os.path.join(lists, p), encoding='utf-8').read(), re.M):
                    d = re.search(r'^\w[^;={}\n]*\b%s\([^;{]*\)\s*\{.*?^\}\n' % m[2], text, re.M | re.S)
                    if d:
                        out[int(m[1], 16)] = unit + end, d[0]
    return out


def done(g):
    """{address: (unit, twin's name, source)} for every function whose code is already written somewhere else."""
    have, out = written(), {}
    with open(os.path.join(ROOT, 'config', 'helpers.txt'), encoding='utf-8') as f:
        heads = {m[2]: m[3] for m in re.finditer(r'^([0-9A-F]{8})\s+(\w+)\s+# (\S+)', f.read(), re.M)}
    for v in groups(g):
        first = next((a for a in v if a in have), None)
        if first:
            out.update((a, (have[first][0], g.name(first), have[first][1])) for a in v if a not in have)
    for name, header in heads.items():
        text = open(os.path.join(ROOT, 'include', header), encoding='utf-8').read()
        d = re.search(r'^INLINE [^\n]*\b%s\([^;{]*\) \{.*?^\}\n' % name, text, re.M | re.S)
        out.update((a, ('../include/' + header, name, d[0] if d else '')) for a in g.copies[name])
    return out


def main():
    g = Game()
    if len(sys.argv) > 1 and sys.argv[1] in ('-h', '--help'):
        print(__doc__)
        return
    if len(sys.argv) > 1 and sys.argv[1] != '--write':
        a, have = int(sys.argv[1], 16), written()
        k = key(g, a)
        for b in g.entries:
            if b != a and g.size[b] == g.size[a] and key(g, b) == k:
                print(f'{b:08X} {g.name(b)}  {have.get(b, ("",))[0]}')
        return
    got = groups(g)
    extra = sum(g.size[a] for v in got for a in v[1:])
    print(f'{sum(len(v) - 1 for v in got)} functions ({extra} bytes) repeat another one, in {len(got)} groups')
    if len(sys.argv) > 1:
        with open(PATH, 'w', newline='\n') as f:
            for v in sorted(got):
                f.write(' '.join(f'{a:08X}' for a in v) + '\n')


if __name__ == '__main__':
    main()
