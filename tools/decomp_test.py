"""Runs the functions tools/decomp.py made against the game's own code, on the made-up worlds of the decompilation's checker.

    decomp_test.py <decompilation> <scratch dir> [units ...] [--runs N] [--seconds S] [--jobs N]

(decomp.py --test writes the files this needs into <scratch dir>.)
"""
import argparse
import ctypes
import os
import subprocess
import sys
import concurrent.futures as cf

HERE = os.path.dirname(os.path.abspath(__file__))


def build(root, scratch, clang):
    dll, units = os.path.join(scratch, 'native.dll'), [f for f in sorted(os.listdir(scratch)) if f.startswith('decomp_') and f.endswith('.cpp')]
    flags = ['-O1', '-march=x86-64-v3', '-ffp-contract=off', '-fno-strict-aliasing', '-std=c++20', '-w', '-I', os.path.join(HERE, 'decomp_test'), '-I', scratch]
    text = open(os.path.join(HERE, '..', 'src', 'runtime', 'decomp_gen.h'), encoding='utf-8').read()
    with open(os.path.join(scratch, 'decomp_gen.h'), 'w', encoding='utf-8') as f:
        f.write(text)

    def one(f):
        obj = os.path.join(scratch, os.path.basename(f) + '.o')
        extra = [f'-DENGINE="{root}/tools/engine/engine.cpp"'] if f.endswith('native.cpp') else []
        p = subprocess.run([clang, *flags, *extra, '-c', f, '-o', obj], capture_output=True, text=True)
        if p.returncode:
            sys.exit(p.stderr[:3000])
        return obj
    with cf.ThreadPoolExecutor(12) as ex:
        objs = list(ex.map(one, [os.path.join(scratch, u) for u in units] + [os.path.join(HERE, 'decomp_test', 'native.cpp')]))
    rsp = os.path.join(scratch, 'link.rsp')
    with open(rsp, 'w') as f:
        f.write('\n'.join(o.replace('\\', '/') for o in objs))
    subprocess.run([clang, '-shared', '-static', '@' + rsp, '-o', dll], check=True)


def built_in(bench):
    """With every call stood in, the unit's functions the game's code of a function never calls run for real: its compiler had
    built them into it, so what they call is what the game's function calls itself."""
    if hasattr(bench.Bench, 'all_stood_in'):
        return
    bench.Bench.all_stood_in = bench.Bench.compare

    def compare(self, theirs, sig, size, ours, runs, seconds, mocked):
        if not mocked:
            return self.all_stood_in(theirs, sig, size, ours, runs, seconds, mocked)
        called = set()
        for p in range(theirs, theirs + size, 4):
            w = self.g.word(p)
            if w >> 26 == 18:
                called.add((p + (w & 0x3FFFFFC) - ((w & 0x2000000) << 1)) & 0xFFFFFFFF)
        self.mode(True)
        mine = [x for our, game in self.mine.items() if game not in called and game != theirs for x in (our, game)]
        for a in mine:
            self.e.stop(a, 0)
        try:
            return self.all_stood_in(theirs, sig, size, ours, runs, seconds, mocked)
        finally:
            for a in mine:
                self.e.stop(a, 1)
    bench.Bench.compare = compare


def work(root, scratch, unit, conf, runs, seconds, part, parts, plain=False, only=''):
    sys.path.insert(0, os.path.join(root, 'tools'))
    import bench
    import check
    built_in(bench)
    real = ctypes.CDLL

    def load(path, *a, **k):
        d = real(os.path.join(scratch, 'native.dll') if path.endswith('engine.dll') else path, *a, **k)
        if path.endswith('engine.dll'):
            d.engRunPlain, d.engRun = d.engRun, d.engRunNative
        return d
    if not getattr(bench, 'patched', False):
        bench.patched = True
        bench.ctypes.CDLL = load
        listing = check.listing
        check.listing = lambda code, at, meaning: listing(code, at, meaning) + [(0, 'at', str(at), '')]    # run what is identical too

        def set_ours(self, ours):
            e, n = self.e.e, ctypes.c_uint32()
            e.engData.restype = ctypes.c_void_p
            p = e.engData(ctypes.byref(n))
            at = bench.OURS_MAX - 0x40000
            if len(ours) > at:
                raise SystemExit('object too large')
            self.clean = bytes(ours) + bytes(at - len(ours)) + ctypes.string_at(p, n.value) + bytes(64)
            ctypes.memmove(self.e.base + bench.OURS, self.clean, min(len(self.clean), bench.OURS_MAX))
            e.engNative(0, 0)
            for our, game in self.mine.items():
                e.engNative(our, game)
            room = self.obj.room        # how long our constants are isn't known here: an empty text is compared as one
            self.obj.room = lambda v: 1 if v >= bench.OURS + at and not self.clean[v - bench.OURS] else room(v)
        bench.Bench.set_ours = set_ours
        run = bench.Bench.run

        def fresh(self, *args):
            self.e.e.engNativeStart()
            self.e.put(0x800000F8, (162000000).to_bytes(4, 'big'))      # the console's clock: never 0 (64-bit divisions by 0 differ)
            return run(self, *args)
        bench.Bench.run = fresh
    if plain:       # the decompilation's own build of them for the console, in the interpreter
        bench.Bench.set_ours_native = bench.Bench.set_ours
        bench.Bench.set_ours = lambda self, ours: (self.set_ours_native(ours), self.e.e.engNative(0, 0))[0]
    try:
        rows, msg = check.check_unit(unit, conf, runs, seconds, only, '', part, parts)
    finally:
        if plain:
            bench.Bench.set_ours = bench.Bench.set_ours_native
    d = real(os.path.join(scratch, 'native.dll'))
    return [r for r in rows if r[0] and r[2] and d.engHas(r[0])]


def both_ways(root, scratch, unit, conf, name, at, runs, seconds):
    """[(mode, what the native function does wrong)]: with real calls and with every call stood in, wherever the
    decompilation's own build for the console agrees with the game in the same runs."""
    sys.path.insert(0, os.path.join(root, 'tools'))
    import bench
    built_in(bench)
    got = {}
    for plain in (False, True):
        def compare(self, theirs, sig, size, ours, runs_, seconds_, mocked, real=None):
            res = [self.first(theirs, sig, size, ours, runs, seconds, m) for m in (False, True)] if theirs == at else [(True, '', 1, 0)] * 2
            if theirs == at:
                got[plain] = res
            return res[0]
        if not hasattr(bench.Bench, 'first'):
            bench.Bench.first = bench.Bench.compare
        bench.Bench.compare = compare
        try:
            work(root, scratch, unit, dict(conf), runs, seconds, 0, 1, plain, name)
        finally:
            bench.Bench.compare = bench.Bench.first
    out = []
    for m in (0, 1):
        ours, theirs = got.get(False, [(None, 'not run')] * 2)[m], got.get(True, [(None, 'not run')] * 2)[m]
        if ours[0] is False and theirs[0] is not False:
            out.append((('real calls', 'stood-in calls')[m], ours[1]))
    return out, [got.get(False, [(None, 'not run')] * 2)[m][0] for m in (0, 1)]


def split_unit(root, unit, conf):
    sys.path.insert(0, os.path.join(root, 'tools'))
    import check
    return check.split(unit, conf, '')


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument('decomp')
    ap.add_argument('scratch')
    ap.add_argument('units', nargs='*')
    ap.add_argument('--runs', type=int, default=200)
    ap.add_argument('--seconds', type=float, default=1)
    ap.add_argument('--jobs', type=int, default=8)
    ap.add_argument('--no-build', action='store_true')
    ap.add_argument('--clang', default='C:/msys64/ucrt64/bin/clang++.exe' if os.name == 'nt' else 'clang++')
    a = ap.parse_args()
    root, scratch = os.path.abspath(a.decomp).replace('\\', '/'), os.path.abspath(a.scratch)
    os.environ['MGS_OBJ'] = os.path.join(scratch, 'obj')
    os.environ['PATH'] = os.path.dirname(a.clang) + os.pathsep + os.environ['PATH']
    if not a.no_build:
        build(root, scratch, a.clang)
    sys.path.insert(0, os.path.join(root, 'tools'))
    import check
    todo = check.unit_list(','.join(a.units))
    count, wrong, seen = {}, [], set()
    with cf.ProcessPoolExecutor(a.jobs) as ex:
        first = {u: ex.submit(split_unit, root, u, c) for u, c in todo.items()}
        jobs = {}
        for u, c in todo.items():
            n, err = first[u].result()
            jobs[u] = [ex.submit(work, root, scratch, u, c, a.runs, a.seconds, i, n) for i in range(n)]
        for u, parts in jobs.items():
            for f in parts:
                try:
                    rows = f.result()
                except Exception as e:  # noqa: BLE001
                    print('==', u, 'FAILED', repr(e)[:300])
                    continue
                for at, name, size, grade, why in rows:
                    count[grade] = count.get(grade, 0) + 1
                    seen.add(at)
                    if grade in ('WRONG', 'untested', 'partial'):
                        wrong.append((grade, f'{at:08X}', name, u, why))
        # what the decompilation's own build fails too is the checker's limit (a function inlined, an order of calls)
        again = sorted({u for g, _, _, u, _ in wrong if g != 'partial'})
        runs2 = {u: [ex.submit(work, root, scratch, u, todo[u], a.runs, a.seconds, i, first[u].result()[0], True) for i in range(first[u].result()[0])]
                 for u in again}
        plain = {(u, f'{r[0]:08X}'): r[3] for u, fs in runs2.items() for f in fs for r in f.result()}
    suspects = [w for w in wrong if w[0] == 'WRONG' and plain.get((w[3], w[1])) != 'WRONG']
    print(sum(w[0] == 'WRONG' for w in wrong) - len(suspects), 'fail in the same way in the decompilation\'s own build;', len(suspects), 'looked at again')
    # clang makes the port from the same source, so what its build of the source does otherwise is in the port as well
    for w in sorted(wrong):
        if w[0] == 'WRONG' and w not in suspects:
            print('CLANG', *w[1:])
    real = 0
    with cf.ProcessPoolExecutor(a.jobs, max_tasks_per_child=1) as ex:
        looks = [(w, ex.submit(both_ways, root, scratch, w[3], todo[w[3]], w[2], int(w[1], 16), 6 * a.runs, 8 * a.seconds)) for w in sorted(suspects)]
        for w, f in looks:
            bad, how = f.result()
            real += bool(bad)
            for mode, why in bad:
                print('WRONG', w[1], w[2], w[3], f'({mode})', why)
            if not bad:
                print('fine', w[1], w[2], w[3], how)
    for w in sorted(wrong):
        if w[0] == 'untested' and plain.get((w[3], w[1])) != w[0]:
            print(*w)
    print(real, 'WRONG')
    print(len(seen), 'functions run:', ', '.join(f'{n} {g}' for g, n in sorted(count.items())))


if __name__ == '__main__':
    main()
