"""Compile every inline function of the headers with the game's compiler and compare it with the game's copies: helpers.py [--diff NAME]"""
import os
import re
import sys

import match
from dol import ROOT


def main():
    with open(os.path.join(ROOT, 'config', 'helpers.txt'), encoding='utf-8') as f:
        got = re.findall(r'^([0-9A-F]{8})\s+(\w+)\s+# (\S+)', f.read(), re.M)
    out = os.path.join(ROOT, 'build', 'scratch')
    os.makedirs(out, exist_ok=True)
    src = os.path.join(out, f'helpers.{os.getpid()}.c')
    with open(src, 'w') as f:
        f.write(''.join(f'#include "{h}"\n' for h in sorted({h for _, _, h in got})))
        f.write('typedef void (*Any)(void);\nAny gUse[] = {' + ', '.join(f'(Any){n}' for _, n, _ in got) + '};\n')
    rows, text = match.unit('helpers.c', {}, sys.argv[2] if len(sys.argv) > 2 else '', src)
    os.remove(src)
    if rows is None:
        sys.exit(text)
    if text:
        print(text)
    done, g, right = {r[1]: r for r in rows}, match.game(), 0
    for _, n, h in got:
        r, copies = done.get(n), g.copies[n]
        ok = r and not r[4]
        right += len(copies) if ok else 0
        print(f'  {"match" if ok else f"{r[4]} words" if r else "missing":10} {n:20} {len(copies):4} copies  {h}')
    print(f'{right} functions of the game')


if __name__ == '__main__':
    main()
