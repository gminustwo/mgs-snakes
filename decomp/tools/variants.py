"""Try several ways to write one function with the game's own compiler, all at once:
    variants.py Engine/Actor ActorUnlink build/scratch/me/unlink.txt [--diff NAME]

The text file holds whole functions, each after a line "=== NAME". Every one takes the place of the function in the unit; printed is
how many instructions then still differ, best first. A block may begin with other definitions (a static inline, a struct).

With more than eight blocks that hold nothing but the function, 25 at a time are compiled as renamed copies in one file (many times
faster), and the best five are then compiled alone: only those figures count. --alone does all of them alone.

  --shape    ranked by the instructions that differ when registers don't count: for a function whose length or order is still wrong
  --drop     no file: the function once without each of its statements and conditions, those first that leave the fewest wrong
             registers: they show which statement the registers hang on
"""
import argparse
import concurrent.futures as cf
import difflib
import os
import re
import sys

import match
from check import SRC, unit_list

PACK = 25


def span(text, name):
    """Where a function's definition begins and ends."""
    m = re.search(r'^[A-Za-z_][^\n;{}()]*\b%s\([^;{]*\)\s*\{' % re.escape(name), text, re.M)
    if not m:
        sys.exit(f'{name} has no definition that begins at the start of a line')
    depth = 1
    for x in re.finditer(r'"(?:\\.|[^"\\\n])*"|\'(?:\\.|[^\'\\\n])*\'|/\*.*?\*/|//[^\n]*|[{}]', text[m.end():], re.S):
        depth += {'{': 1, '}': -1}.get(x[0], 0)
        if not depth:
            return m.start(), m.end() + x.end()
    sys.exit(f'{name}: a brace too many or one missing')


def attempt(unit, conf, name, src, diff):
    rows, text = match.unit(unit, conf, name if diff else '', src)
    os.remove(src)
    if rows is None:
        return 9999, 'does not compile: ' + text[:300], ''
    row = next((r for r in rows if r[1] == name), None)
    if row is None:
        return 9998, 'the function is gone', ''
    return row[4], f'{row[4]} words differ' + (f', size {row[2]:#x}, ours {row[3]:#x}' if row[2] != row[3] else '') if row[4] else 'MATCH', text


def key(w, address):
    """An instruction without its registers, and without what depends on where things are."""
    op = w >> 26
    if address or op in (16, 18):
        return op
    if op in (4, 31, 59, 63):
        return w & 0xFC0007FF
    if op in (10, 11):
        return w & 0xFFE0FFFF
    return w & 0xFC00FFFF if op != 19 else w


def shape(g, at, words, rel):
    """(instructions of either version without a partner in the other, partners with other registers)"""
    from match import split_addresses
    theirs, far = [g.word(at + k) for k in range(0, g.size[at], 4)], split_addresses(g, at)
    small = [w >> 16 & 31 in (2, 13) and (w >> 26 == 14 or 32 <= w >> 26 <= 55) for w in theirs]
    a = [key(w, 4 * k in far or small[k]) for k, w in enumerate(theirs)]
    b = [key(w, 4 * k in rel) for k, w in enumerate(words)]
    same = regs = 0
    for i, j, n in difflib.SequenceMatcher(None, a, b, autojunk=False).get_matching_blocks():
        same += n
        for p, q in zip(range(i, i + n), range(j, j + n)):
            mask = 0 if theirs[p] >> 26 in (16, 18) else 0xFFFFFFFF if a[p] > 63 else 0x03E00000 if small[p] else 0x03FF0000
            regs += (theirs[p] ^ words[q]) & mask != 0
    return len(a) + len(b) - 2 * same, regs


def without(body):
    """The function once without each of its statements, and with 0 for each condition: [(name, text)]"""
    lines, out = body.split('\n'), []
    for i, ln in enumerate(lines):
        s = ln.strip()
        if s.endswith(';') and re.match(r'[\w*(+-]', s) and not re.match(r'(return|break|continue|goto|case|default|for|do|while)\b', s) \
                and ('(' in s or '=' in s or '++' in s or '--' in s) and (i == 0 or re.search(r'[;{}:/]\s*$', lines[i - 1]) or not lines[i - 1].strip()) \
                and not re.match(r'(?:(?:const|static|register|struct|unsigned|signed)\s+)*\w+[\s*]+\w+(\[[^\]]*\])*\s*(=|;|,)', s):
            out.append((f'line {i + 1} without {s[:80]}', '\n'.join([*lines[:i], ';', *lines[i + 1:]])))
        m = re.match(r'(\s*(?:\} else )?if )\(.*\)( \{)$', ln)
        if m:
            out.append((f'line {i + 1} never {s[:80]}', '\n'.join([*lines[:i], f'{m[1]}(0){m[2]}', *lines[i + 1:]])))
    return out


def packed(unit, conf, name, src, text, lo, hi, bodies, measure=None):
    """How many words differ in each of the bodies, compiled as renamed copies behind the unit's own; None if one doesn't compile.
    measure: another function of (game, address, words, relocations) than the number of words that differ."""
    copies = [re.sub(r'\bstatic\s+', '', b[:b.index('{')], count=1).replace(name + '(', f'{name}_v{k}(', 1) + b[b.index('{'):] for k, b in enumerate(bodies)]
    with open(src, 'w', encoding='utf-8') as f:
        f.write(text[:hi] + '\n' + '\n'.join(copies) + text[hi:])
    g, keep, read = match.game(), {}, match.read

    def spy(path):
        keep.update(read(path))
        return {}
    match.read = spy
    try:
        rows, _ = match.unit(unit, conf, '', src)
    finally:
        match.read = read
        os.remove(src)
    if rows is None or any(f'{name}_v{k}' not in keep for k in range(len(bodies))):
        return None
    g.enter(unit)
    at = g.find(name)
    measure = measure or (lambda *a: len(match.differs(*a)))
    return [measure(g, at, *keep[f'{name}_v{k}']) for k in range(len(bodies))]


def measured(*args):
    """shape() of each body; None for those that don't compile."""
    unit, conf, name, src, text, lo, hi, bodies = args
    got = packed(*args, shape)
    if got is None and len(bodies) > 1:
        half = len(bodies) // 2
        return [x for part in (bodies[:half], bodies[half:]) for x in measured(*args[:-1], part)]
    return got or [None]


def alone(body, name):
    """Whether a block holds the function and nothing else."""
    try:
        lo, hi = span(body, name)
    except SystemExit:
        return False
    return not body[:lo].strip() and not body[hi:].strip()


def main():
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument('unit')
    ap.add_argument('function')
    ap.add_argument('file', nargs='?')
    ap.add_argument('--shape', action='store_true')
    ap.add_argument('--drop', action='store_true')
    ap.add_argument('--diff', default='')
    ap.add_argument('--jobs', type=int, default=4)
    ap.add_argument('--alone', action='store_true')
    a = ap.parse_args()
    if not a.file and not a.drop:
        ap.error('no file with variants (or --drop)')
    todo = unit_list(a.unit)
    if len(todo) != 1:
        sys.exit('no unit or several: ' + ' '.join(todo))
    (unit, conf), = todo.items()
    text = open(os.path.join(SRC, unit), encoding='utf-8').read()
    lo, hi = span(text, a.function)
    os.makedirs(match.OUT, exist_ok=True)
    if a.drop:
        body = open(a.file, encoding='utf-8').read().strip() if a.file else text[lo:hi]
        if body.startswith('=== '):
            sys.exit('--drop takes one function, not a file of variants')
        todo, rest = [('as it is', body), *without(body)], []
    else:
        blocks = re.split(r'^=== *(.+?) *\n', open(a.file, encoding='utf-8').read(), flags=re.M)[1:]
        todo, rest = list(zip(blocks[::2], (b.strip() for b in blocks[1::2]))), []
    for n, b in list(todo):
        try:
            span(b, a.function)
        except SystemExit as e:         # said for the one block: the others are tried
            print(f'{n}: left out: {e}')
            todo.remove((n, b))
    if a.shape or a.drop:
        packs = [todo[k:k + PACK] for k in range(0, len(todo), PACK)]
        if not all(alone(b, a.function) for _, b in todo):
            sys.exit('--shape and --drop take blocks that hold the function and nothing else')
        with cf.ProcessPoolExecutor(a.jobs) as ex:
            jobs = [ex.submit(measured, unit, conf, a.function, os.path.join(match.OUT, f'shape{os.getpid()}_{k}' + os.path.splitext(unit)[1]),
                              text, lo, hi, [b for _, b in p]) for k, p in enumerate(packs)]
            got = [(x, n) for p, j in zip(packs, jobs) for (n, _), x in zip(p, j.result())]
        order = (lambda r: (r[0] is None, r[0] and r[0][::-1])) if a.drop else (lambda r: (r[0] is None, r[0]))
        for x, n in sorted(got, key=order):
            print(f'{n}: ' + (f'{x[0]} other instructions, {x[1]} with other registers' if x else 'does not compile'))
        return
    with cf.ProcessPoolExecutor(a.jobs) as ex:
        if len(todo) > 8 and not a.alone and all(alone(b, a.function) for _, b in todo):
            packs = [todo[k:k + PACK] for k in range(0, len(todo), PACK)]
            jobs = [ex.submit(packed, unit, conf, a.function, os.path.join(match.OUT, f'pack{os.getpid()}_{k}' + os.path.splitext(unit)[1]),
                              text, lo, hi, [b for _, b in p]) for k, p in enumerate(packs)]
            todo = []
            for p, j in zip(packs, jobs):
                if j.result() is None:
                    todo += p
                else:
                    rest += [(n, x) for n, x in zip(j.result(), p)]
            rest.sort(key=lambda r: r[0])
            first = [x for n, x in rest if x[0] == a.diff]
            todo += [x for _, x in rest[:5]] + [x for x in first if x not in [y for _, y in rest[:5]]]
            rest = [(n, x[0]) for n, x in rest if x not in todo]
        jobs = {}
        for k, (name, body) in enumerate(todo):
            src = os.path.join(match.OUT, f'variant{os.getpid()}_{k}' + os.path.splitext(unit)[1])
            with open(src, 'w', encoding='utf-8') as f:
                f.write(text[:lo] + body + text[hi:])
            jobs[name] = ex.submit(attempt, unit, conf, a.function, src, name == a.diff)
        got = sorted((j.result(), n) for n, j in jobs.items())
    for (_, what, more), name in got:
        print(f'{name}: {what}')
        if more:
            print(more)
    for n, name in rest:
        print(f'{name}: about {n} words differ (compiled among others)')


if __name__ == '__main__':
    main()
