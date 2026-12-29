"""How much is done, from the last full check.py run: progress.py"""
import json
import os

from dol import ROOT, Game

g = Game()
total, done, by = sum(g.size.values()), 0, {}
ORDER, best = ('matching', 'exact', 'equivalent', 'mocked', 'rounding', 'partial', 'untested', 'WRONG'), {}
for rows in json.load(open(os.path.join(ROOT, 'build', 'report.json'))).values():
    for at, _, size, grade, _ in rows:
        if size and (at not in best or ORDER.index(grade) < ORDER.index(best[at][0])):     # some are in several units
            best[at] = grade, size
for grade, size in best.values():
    n, b = by.get(grade, (0, 0))
    by[grade] = n + 1, b + size
for at in g.size.keys() - best.keys():
    n, b = by.get('not run', (0, 0))
    by['not run'] = n + 1, b + g.size[at]
good = [by.get(x, (0, 0)) for x in ('matching', 'exact', 'equivalent', 'mocked', 'rounding')]
n, b = sum(x[0] for x in good), sum(x[1] for x in good)
print(f'{n} of {len(g.size)} functions, {b} of {total} bytes: {b / total:.2%}')
for grade, (n, b) in sorted(by.items()):
    print(f'  {grade:12}{n:6} functions {b:8} bytes')
