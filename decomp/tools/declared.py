"""Functions of the game that units declare differently: declared.py [Unit]. Run check.py first; it leaves the types."""
import os
import pickle
import re
import sys

from check import OBJ, game, stem_of, unit_list


def main():
    g, seen = game(), {}
    for unit in unit_list():
        g.enter(unit)
        path = os.path.join(OBJ, stem_of(unit)) + '.o.types'
        if not os.path.exists(path):
            continue
        with open(path, 'rb') as f:
            cxx = pickle.load(f)
        for f in cxx.fns.values():
            at = g.find(f['qual'])
            if at and not f['ctor'] and (f['cls'] or not f['static']) and '~' not in f['qual']:
                kind = f['type'] if not f['cls'] or f['static'] else f'{f["cls"]}: {f["type"]}'
                kind = re.sub(r'\b(struct|class|enum) ', '', f'{f["ret"]} {kind}')
                kind = re.sub(r'^(int|BOOL) ', 's32 ', kind)
                seen.setdefault(at, {}).setdefault(kind, []).append(unit)
    only, n = (sys.argv[1:] or [''])[0], 0
    for at, kinds in sorted(seen.items()):
        if len(kinds) > 1 and any(only in u for us in kinds.values() for u in us):
            n += 1
            print(f'{at:08X} {g.name(at)}')
            for kind, units in sorted(kinds.items(), key=lambda x: -len(x[1])):
                print(f'    {kind}    {", ".join(units[:4])}{f" and {len(units) - 4} more" if len(units) > 4 else ""}')
    print(f'{n} declared differently')


if __name__ == '__main__':
    main()
