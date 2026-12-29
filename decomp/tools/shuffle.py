"""Search by machine for the order of the declarations (and the ways to write a statement) that gives the game's code:
    shuffle.py Engine/Actor ActorUnlink [--seconds 100] [--jobs 3] [--file build/scratch/me/unlink.txt] [--scope] [--write]

The declarations at the start of every block of the function change places; the search goes on from the best versions so far, until
the function matches or the time is up. For a function whose words are nearly all right and only registers or stack places differ.

  --file    the function's text from a file, in which may stand
              {{a|||b|||c}}      several ways to write something
              {{#x:a|||b}}       the same, and every place with #x: takes its first, its second ... together with the others
              @@DECL ... @@END   lines of their own around statements that can come in any order, one on each line
  --scope   a declaration without a value may also move into any block that holds all uses of its variable
  --write   puts a better version into the unit (only the function; nothing if its text there has changed meanwhile)

A * after a type belongs to it (Vec4* p). 25 versions at a time are compiled as copies in one file; the best is compiled alone at the end.
"""
import argparse
import concurrent.futures as cf
import os
import random
import re
import sys
import time

import match
from check import SRC, unit_list
from variants import PACK, packed, span

DECL = re.compile(r'(\s+)((?:const |volatile |struct |unsigned |signed )*[A-Za-z_]\w*(?: \*+|\*+ | (?!\W)))(\w+)((?:\[[^\]=]*\])*)( = [^;]*)?;(\s*/\*[^\n]*\*/)?$')
MANY = re.compile(r'(\s+)((?:const |unsigned |signed )*[A-Za-z_]\w*) (\w+(?:, \w+)+);(\s*/\*[^\n]*\*/)?$')
NOT = re.compile(r'\s*(return|goto|else|case|static|extern|typedef|break|continue|default)\b')


class Statements(list):
    """The lines between @@DECL and @@END: no place for a declaration from elsewhere."""


def whole_lines(text):
    """The lines, a declaration with a list of values over several of them as one."""
    out, open_ = [], 0
    for ln in text.split('\n'):
        if open_:
            out[-1] += '\n' + ln
        else:
            out.append(ln)
        if open_ or re.search(r'=\s*\{', ln) and re.match(r'\s+(?:\w+[\s*]+)+\w+(\[[^\]]*\])*\s*=\s*\{', ln):
            open_ += ln.count('{') - ln.count('}')
    return out


def parts(text, scope=False):
    """The function as fixed text and lists of declarations that can change places: [text, [line ...], text, ...]. scope: a list, even
    if an empty one, at the start of every block."""
    out, begins, free = [''], False, False
    for ln in whole_lines(text):
        if ln.strip() in ('@@DECL', '@@END'):
            free = ln.strip() == '@@DECL'
            if len(out) % 2 == 0:
                out.append('')
            if free:
                out.append(Statements())
            begins = False
            continue
        if free:
            out[-1].append(ln)
            continue
        many, one = MANY.match(ln), DECL.match(ln)
        if begins and (many or one) and not NOT.match(ln):
            if len(out) % 2:
                out.append([])
            out[-1] += [f'{many[1]}{many[2]} {n};' + (many[4] or '' if not i else '') for i, n in enumerate(many[3].split(', '))] if many else [ln]
            continue
        if len(out) % 2 == 0:
            out.append('')
        out[-1] += ln + '\n'
        if begins and re.match(r'\s*(static\b.*;|/\*.*\*/|//.*|)\s*$', ln, re.S):       # stays where it is; more declarations may follow
            continue
        begins = ln.rstrip().endswith('{') and not re.search(r'=\s*\{$|\b(switch|struct|union|enum)\b[^{]*\{$', ln.rstrip())
        if begins and scope:
            out.append([])
    if len(out) % 2 == 0:
        out.append('')
    return out


def name_of(line):
    m = DECL.match(line)
    return m and not NOT.match(line) and m[3]


def choices(text):
    """The text with \\1number\\2 for each {{a|||b}}, and the ways of each. The braces of a way are counted, so it may end with one, and
    {{1, 2}, {3, 4}} is a list of values."""
    ways = []

    def end(i):
        """The ways of the place that begins behind i and where it ends, or None."""
        out, start, depth = [], i, 0
        while i < len(text):
            if text.startswith('|||', i):
                out.append(text[start:i])
                i, depth = i + 3, 0         # a way may leave a block open that the text behind it closes
                start = i
                continue
            if text.startswith('{{', i):
                inner = end(i + 2)
                if inner and len(inner[0]) > 1:
                    i = inner[1]
                    continue
            if text[i] == '{':
                depth += 1
            elif text[i] == '}':
                if depth <= 0 and text.startswith('}}', i) or text.startswith('}}', i) and not text.startswith('}}}', i) and out:
                    return [*out, text[start:i]], i + 2
                depth -= 1
            i += 1
        return None

    out, i = '', 0
    while i < len(text):
        got = end(i + 2) if text.startswith('{{', i) else None
        if got and len(got[0]) > 1:
            ways.append(got[0])
            out, i = out + f'\1{len(ways) - 1}\2', got[1]
        else:
            out, i = out + text[i], i + 1
    return out, ways


def in_order(lines):
    """Whether no declaration uses one that comes after it."""
    later = set()
    for ln in reversed(lines):
        if not name_of(ln):
            continue            # a statement between @@DECL and @@END
        if later & set(re.findall(r'(?<![\w.>])\w+', (DECL.match(ln)[5] or '') + DECL.match(ln)[4])):      # not a field: p->x
            return False
        later.add(name_of(ln))
    return True


class Search:
    def __init__(self, text, scope=False):
        text, self.ways = choices(text)
        self.with_, first = {}, {}          # {a choice: the one it goes with}
        for k, w in enumerate(self.ways):
            m = re.match(r'#(\w+):', w[0])
            if m:
                w[0] = w[0][m.end():]
                if first.setdefault(m[1], k) != k:
                    self.with_[k] = first[m[1]]
        for k, i in self.with_.items():
            if len(self.ways[k]) != len(self.ways[i]):
                sys.exit(f'{{{{#...}}}} places that go together need as many ways each: {self.ways[k][0]!r}, {self.ways[i][0]!r}')
        self.parts = parts(text, scope)
        self.start = [list(x) for x in self.parts[1::2]], [0] * len(self.ways)
        self.homes = self.where() if scope else {}

    def where(self):
        """{declaration: the lists it can stand in}: those of the blocks around every use of its variable."""
        def block(k):
            """What follows list k up to the end of its block, with the other lists in it."""
            out, depth = '', 0
            for i, x in enumerate(self.parts[2 * k + 2:]):
                for ch in x if i % 2 == 0 else '\n'.join(x):
                    depth += {'{': 1, '}': -1}.get(ch, 0)
                    if depth < 0:
                        return out
                    out += ch
            return out
        full = lambda s: re.sub('\1(\\d+)\2', lambda m: ' '.join(self.ways[int(m[1])]), s)
        lists = self.start[0]
        blocks = ['' if isinstance(self.parts[2 * k + 1], Statements) else full(block(k)) for k in range(len(lists))]
        everything = full('\n'.join('\n'.join(x) if i % 2 else x for i, x in enumerate(self.parts)))
        out = {}
        for k, x in enumerate(lists):
            for ln in x:
                n = name_of(ln)
                if n and not DECL.match(ln)[5]:
                    uses = [len(re.findall(r'(?<![\w.>])%s\b' % n, b.replace(ln, '', 1))) for b in (everything, *blocks)]
                    out[ln] = {k} | {i for i, u in enumerate(uses[1:]) if u == uses[0] and blocks[i]}
        return out

    def moved(self, lists, ln, k, i, rng):
        out = [list(x) for x in lists]
        out[k].remove(ln)
        out[i].insert(rng.randrange(len(out[i]) + 1), ln)
        return out

    def text(self, state):
        lists, ways = state
        out = self.parts[0]
        for x, more in zip(lists, self.parts[2::2]):
            out += ''.join(ln + '\n' for ln in x) + more
        while '\1' in out:
            out = re.sub('\1(\\d+)\2', lambda m: self.ways[int(m[1])][ways[self.with_.get(int(m[1]), int(m[1]))]], out)
        return out.rstrip('\n')

    def near(self, state, rng):
        """Every state one swap, one move or one other way from this one."""
        lists, ways = state
        for k, x in enumerate(lists):
            for ln in x:
                for i in self.homes.get(ln, {k}) - {k}:
                    yield self.moved(lists, ln, k, i, rng), ways
        for k, x in enumerate(lists):
            for i in range(len(x)):
                for j in range(len(x)):
                    if i < j:
                        y = list(x)
                        y[i], y[j] = y[j], y[i]
                        yield [*lists[:k], y, *lists[k + 1:]], ways
                    if abs(i - j) > 1:
                        y = list(x)
                        y.insert(j, y.pop(i))
                        yield [*lists[:k], y, *lists[k + 1:]], ways
        for k, w in enumerate(self.ways):
            for i in range(len(w) if k not in self.with_ else 0):
                if i != ways[k]:
                    yield lists, [*ways[:k], i, *ways[k + 1:]]

    def far(self, state, rng):
        lists, ways = [list(x) for x in state[0]], list(state[1])
        for _ in range(rng.choice((1, 2, 2, 3, 3, 4, 6))):
            long = [x for x in lists if len(x) > 1]
            free = [(k, ln, i) for k, x in enumerate(lists) for ln in x for i in self.homes.get(ln, {k}) - {k}]
            if free and rng.random() < 0.3:
                k, ln, i = rng.choice(free)
                lists = self.moved(lists, ln, k, i, rng)
                continue
            if self.ways and (not long or rng.random() < 0.4):
                k = rng.randrange(len(self.ways))
                ways[k] = rng.randrange(len(self.ways[k]))
            elif long:
                x = rng.choice(long)
                x.insert(rng.randrange(len(x)), x.pop(rng.randrange(len(x))))
        return lists, ways


def joined(text):
    """Neighbors of one type on one line again: the same order, so the same code."""
    out = []
    for ln in text.split('\n'):
        a, b = (re.fullmatch(r'(\s+)((?:const |unsigned |signed )*[A-Za-z_]\w*) (\w+(?:, \w+)*);', x) for x in (out[-1] if out else '', ln))
        if a and b and a.groups()[:2] == b.groups()[:2] and not NOT.match(ln) and len(out[-1]) + len(b[3]) < 118:
            out[-1] = out[-1][:-1] + f', {b[3]};'
        else:
            out.append(ln)
    return '\n'.join(out)


def scores(unit, conf, name, text, lo, hi, bodies, k):
    """How many words differ in each, compiled together; one by one if one of them doesn't compile."""
    src = os.path.join(match.OUT, f'shuffle{os.getpid()}_{k}p' + os.path.splitext(unit)[1])
    got = packed(unit, conf, name, src, text, lo, hi, bodies)
    return got or [score(unit, conf, name, text[:lo] + b + text[hi:], f'{k}_{i}')[0] for i, b in enumerate(bodies)]


def score(unit, conf, name, whole, k):
    src = os.path.join(match.OUT, f'shuffle{os.getpid()}_{k}' + os.path.splitext(unit)[1])
    with open(src, 'w', encoding='utf-8') as f:
        f.write(whole)
    try:
        rows, text = match.unit(unit, conf, '', src)
    finally:
        os.remove(src)
    if rows is None:
        return 9999, text[:300]
    r = next((r for r in rows if r[1] == name), None)
    return (r[4], '') if r else (9998, 'the function is gone')


def main():
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument('unit')
    ap.add_argument('function')
    ap.add_argument('--file')
    ap.add_argument('--seconds', type=float, default=100)
    ap.add_argument('--jobs', type=int, default=3)
    ap.add_argument('--seed', type=int, default=1)
    ap.add_argument('--scope', action='store_true')
    ap.add_argument('--write', action='store_true')
    a = ap.parse_args()
    todo = unit_list(a.unit)
    if len(todo) != 1:
        sys.exit('no unit or several: ' + ' '.join(todo))
    if hasattr(os, 'nice'):
        os.nice(10)
    (unit, conf), = todo.items()
    path = os.path.join(SRC, unit)
    text = open(path, encoding='utf-8').read()
    lo, hi = span(text, a.function)
    old = text[lo:hi]
    s = Search(open(a.file, encoding='utf-8').read().strip() if a.file else old, a.scope)
    os.makedirs(match.OUT, exist_ok=True)
    rng, seen, end, tried = random.Random(a.seed), set(), time.time() + a.seconds, 0
    print(f'{sum(map(len, s.start[0]))} declarations in {len(s.start[0])} places, {len(s.ways) - len(s.with_)} choices')
    first, why = score(unit, conf, a.function, text[:lo] + s.text(s.start) + text[hi:], 0)
    print(f'as it is: {first}' + (f' ({why})' if why else ''), flush=True)
    if first >= 9998:
        sys.exit(1)
    pool, points, pack = [(first, s.start)], first, PACK
    with cf.ProcessPoolExecutor(a.jobs) as ex:
        if first:
            together, = ex.submit(scores, unit, conf, a.function, text, lo, hi, [s.text(s.start)], 0).result()
            if together != first:       # its own static variables, say
                print(f'as a copy among others it is {together}: every version is compiled alone')
                pack = 1
        queue = iter(sorted(s.near(s.start, rng), key=lambda _: rng.random()))
        running, more, k = {}, True, 0
        seen.add(s.text(s.start))
        while points and (running or more):
            while more and len(running) < a.jobs:
                batch, stale = [], 0
                while stale < 2000 and len(batch) < pack and time.time() < end:
                    state = next(queue, None) or s.far(rng.choice(pool[:12])[1], rng)
                    key = s.text(state)
                    if key in seen:
                        stale += 1          # nothing new for a long time: all orders are tried
                        continue
                    seen.add(key)
                    if all(map(in_order, state[0])):
                        batch.append(state)
                more = bool(batch)
                if batch:
                    k += 1
                    bodies = [s.text(x) for x in batch]
                    running[ex.submit(scores, unit, conf, a.function, text, lo, hi, bodies, k)] = batch
            for f in cf.wait(running, return_when=cf.FIRST_COMPLETED)[0] if running else ():
                batch = running.pop(f)
                tried += len(batch)
                pool = [*zip(f.result(), batch), *pool]         # of equally good ones the newest first, to get across a plain
                pool.sort(key=lambda x: x[0])
                del pool[60:]
                if pool[0][0] < points:
                    points = pool[0][0]
                    print(f'{points} after {tried} tries', flush=True)
                    queue = iter(sorted(s.near(pool[0][1], rng), key=lambda _: rng.random()))
    best = pool[0][1]
    points = score(unit, conf, a.function, text[:lo] + s.text(best) + text[hi:], 'last')[0]
    new = joined(s.text(best))
    print(f'{"MATCH" if not points else points} after {tried} tries; it was {first}')
    if points < first or a.file and not points:
        have = score(unit, conf, a.function, text, 'unit')[0] if a.file else first
        if a.write and points >= have:
            print(f'not written: the function in the unit is as good ({have})\n' + new)
        elif a.write:
            now = open(path, encoding='utf-8').read()
            if now.count(old) != 1:
                sys.exit('the function has changed in the unit meanwhile: nothing written\n' + new)
            with open(path, 'w', encoding='utf-8', newline='\n') as f:
                f.write(now.replace(old, new))
            print('written into', unit)
        else:
            print(new)


if __name__ == '__main__':
    main()
