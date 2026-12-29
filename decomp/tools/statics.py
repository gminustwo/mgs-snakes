"""Where the game keeps the variables that have no name in config/: statics of a file or of a function. A function of ours
that comes out like the game's word for word tells it. Writes config/statics.txt: address, file, function (or -), variable, and a
? if only the place of its section told it (it need not exist there: sPlanes is registers in the game).

    python tools/statics.py
"""
import concurrent.futures as cf
import os
import re

import match


def of(name, conf):
    g, keep, got = match.game(), {}, {}
    read = match.read

    def spy(path):
        keep.update(read(path))
        return dict(keep)
    match.read = spy
    try:
        rows, _ = match.unit(name, conf)
    finally:
        match.read = read
    good = {full for _, full, _, _, bad in rows or () if not bad}
    for sym, (words, rel) in keep.items():
        full = match.plain(sym)
        at = g.find(full)
        if full not in good or at not in g.size:
            continue
        far = match.pairs(g, at, words, rel)
        for o, (typ, var, add, raw, more) in rel.items():
            if typ == 10 or o >= g.size[at]:
                continue
            t = far.get(o) or match.target(g, at + o, g.word(at + o))
            if not t:
                continue
            if var.startswith('...'):
                # through the section: surely the variable it points into, and where the others would then be
                into = max((w for _, w in more if w <= add), default=None) if add else None
                found = [(n, t - add + w, w == into) for n, w in more]
            elif var.startswith('@'):
                continue
            else:
                found = [(var, t - add, True)]
            for n, a, sure in found:
                base, _, local = n.partition('$')
                if match.address(g, n) or not re.fullmatch(r'\w+', base):
                    continue
                key = (full if local else '-', match.plain(base))
                got.setdefault(key, [set(), set()])[not sure].add(a)
    return name, got


def main():
    import check
    todo = check.unit_list('')
    lines, odd = [], []
    with cf.ProcessPoolExecutor(12) as ex:
        for f in [ex.submit(of, u, c) for u, c in todo.items()]:
            name, got = f.result()
            for (fn, var), (sure, maybe) in sorted(got.items()):
                ats = sure or maybe
                if len(ats) == 1:
                    lines.append(f'{next(iter(ats)):08X} {name} {fn} {var}{"" if sure or fn != "-" else " ?"}')
                else:
                    odd.append((name, fn, var, [hex(a) for a in ats]))
    with open(os.path.join(os.path.dirname(match.SRC), 'config', 'statics.txt'), 'w', encoding='utf-8', newline='\n') as f:
        f.write('\n'.join(sorted(lines)) + '\n')
    print(len(lines), 'variables placed,', len(odd), 'with more than one place')
    for x in odd:
        print(*x)


if __name__ == '__main__':
    main()
