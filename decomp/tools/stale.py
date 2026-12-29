"""Placeholder names (fn_7F054BC4, lbl_80558E0C) still used in a file although the address has a real name by now: stale.py [Unit ...].
They compile and match, but nothing defines them any more: use the name, and the owner's header."""
import os
import re
import sys

from dol import ROOT, Game


def main():
    g, only, n = Game(), {u.split('/')[-1].split('.')[0] for u in sys.argv[1:]}, 0
    for top in ('src', 'include'):
        for folder, _, files in os.walk(os.path.join(ROOT, top)):
            for f in sorted(files):
                if not f.endswith(('.c', '.h')) or only and f[:-2] not in only:
                    continue
                with open(os.path.join(folder, f), encoding='utf-8') as src:
                    text = re.sub(r'/\*.*?\*/|//[^\n]*', '', src.read(), flags=re.S)
                old = {m[0]: g.names.get(int(m[1], 16), m[0]) for m in re.finditer(r'\b(?:fn|lbl)_([0-9A-F]{8})\b', text)}
                old = {k: v for k, v in old.items() if not v.startswith(('fn_', 'lbl_'))}
                n += len(old)
                if old:
                    print(os.path.relpath(os.path.join(folder, f), ROOT).replace(os.sep, '/') + ': ' + ', '.join(f'{k} is {v}' for k, v in sorted(old.items())))
    print(f'{n} old names' if n else 'no old names')


if __name__ == '__main__':
    main()
