"""The game's program: main.dol (loader and SDK) with the module shared/mgso.rel linked in, at the addresses they run at."""
import bisect
import os
import re
import struct

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
R2, R13 = 0x802864A0, 0x80285DC0        # small data bases of main.dol, set by its start-up code (the module has none)
MODULE_BSS = (0x8054A180, 0x68110)      # the module's zero-initialized data, where the game's heap puts it


RODATA = 0x7F45CA50, 0x7F46E640         # the module's constants


class Game:
    def __init__(self):
        d = open(os.environ.get('MGS_DOL', os.path.join(ROOT, 'orig', 'linked.dol')), 'rb').read()
        self.segments, self.bss = [], []
        self._load(d, 0)
        self.segments.sort()
        self.starts = [a for a, _ in self.segments]
        self.size, self.names, self.addr = {}, {}, {}
        self.lists, self.own = {}, {}       # per unit: its own list's names; the current unit's (enter)
        self.unlisted = set()       # the current unit's own static variables that its list doesn't have
        with open(os.path.join(ROOT, 'config', 'functions.tsv')) as f:
            for ln in f:
                a, n = ln.split()
                self.size[int(a, 16)] = int(n)
        lists, twice = os.path.join(ROOT, 'config', 'names'), set()
        for p in [os.path.join(ROOT, 'config', 'symbols.txt')] + sorted(os.path.join(lists, x) for x in os.listdir(lists)):
            with open(p, encoding='utf-8') as f:
                for ln in f:
                    m = re.match(r'([0-9A-Fa-f]{8})\s+([\w:~]+)', ln)
                    if m and int(m[1], 16) not in self.names:      # the first name given wins, both can be used
                        self.names[int(m[1], 16)] = m[2]
                    if m:
                        own = self.lists.setdefault(os.path.basename(p)[:-4], {})
                        own.setdefault(m[2], int(m[1], 16))
                        if self.addr.setdefault(m[2], own[m[2]]) != own[m[2]]:
                            twice.add(m[2])
        self.copies, self.span = self._helpers(), (0, 0)
        for n in twice:         # private to several files, each its own: only they know it. One that isn't static is everybody's
            public = {own[n] for unit, own in self.lists.items() if n in own and unit != 'symbols' and self._is_public(unit, n)}
            self.addr[n] = self.lists['symbols'].get(n) or (public.pop() if len(public) == 1 else None)
        self.addr = {n: a for n, a in self.addr.items() if a}
        self.entries = sorted(self.size)
        # the compiler's register save and restore helpers: part of their callers, not calls
        self.helpers = set()
        for first in (0x91CBFFB8, 0x81CBFFB8, 0xD9CBFF70, 0xC9CBFF70):
            for a, data in self.segments:
                o = data.find(struct.pack('>I', first))
                if o >= 0 and o % 4 == 0:
                    self.helpers.update(range(a + o, a + o + 4 * 24, 4))

    def _is_public(self, unit, name):
        """Whether a unit's file defines a function of that name that isn't static."""
        path = os.path.join(ROOT, 'src', unit.replace('_', '/', 1) + '.c')
        if not os.path.exists(path):
            return False
        with open(path, encoding='utf-8') as f:
            return bool(re.search(r'^(?!static\b)\w[\w \t*]*\b%s\([^;{}]*\)\s*\{' % re.escape(name), f.read(), re.M))

    def _helpers(self):
        """{name: every copy} of the inline functions in config/helpers.txt."""
        self._called = {}       # _calls asks for the same functions again and again
        out, first, group = {}, {}, {}
        listed = {}             # what a unit lists by another name is a function of its own: MatrixReadPlace is no copy of MatrixPlace
        for own in self.lists.values():
            for n, a in own.items():
                listed.setdefault(a, set()).add(n)
        with open(os.path.join(ROOT, 'config', 'helpers.txt'), encoding='utf-8') as f:
            for m in re.finditer(r'^([0-9A-F]{8})\s+(\w+)', f.read(), re.M):
                first[int(m[1], 16)] = m[2]
                out[m[2]] = [int(m[1], 16)]
        with open(os.path.join(ROOT, 'config', 'twins.tsv')) as f:
            for ln in f:
                same = [int(x, 16) for x in ln.split()]
                for a in same:
                    group.update({a: same})
        for a, n in first.items():          # the same code with other variables or calls is another function
            out[n] = [b for b in group.get(a, [a]) if n in listed.get(b, (n,)) and self._outside(b) == self._outside(a) and self._calls(b, group) == self._calls(a, group)
                      and self._constants(b) == self._constants(a)]
        for n, same in out.items():
            for a in same:
                self.names.setdefault(a, n)         # several can be the same code: a unit's list tells them apart
        return out

    def _calls(self, a, group):
        """The functions one calls, each file's copy of a helper counting as the same one."""
        if a in self._called:
            return self._called[a]
        out = []
        for k in range(0, self.size[a], 4):
            w = self.word(a + k)
            if w >> 26 == 18 and w & 1:
                off = w & 0x3FFFFFC
                to = (a + k + off - (off >> 25 << 26)) & 0xFFFFFFFF
                same = group.get(to)
                if same and to != a:
                    to = next(b for b in same if self._outside(b) == self._outside(to) and self._calls(b, group) == self._calls(to, group))
                out.append(to)
        self._called[a] = out
        return out

    def _constants(self, a):
        """The values of the file's own float constants a function loads: PointApply and NormalApply differ in nothing else."""
        size = {48: 4, 50: 8}           # lfs, lfd
        return [self.bytes(t, size[self.word(a + k) >> 26]) for k, t in self.refs(a).items()
                if self.word(a + k) >> 26 in size and RODATA[0] <= t < RODATA[1]]

    def _outside(self, a):
        """What a function refers to other than its file's own constants."""
        return {t for t in self.refs(a).values() if not RODATA[0] <= t < RODATA[1]}

    def _load(self, d, base):
        w = struct.unpack_from('>57I', d, base)
        for off, at, n in zip(w[:18], w[18:36], w[36:54]):
            if n:
                data = d[base + off:base + off + n]
                self.segments.append((at, data))
        self.bss += [(w[54], w[55]), MODULE_BSS]

    def bytes(self, at, n):
        i = bisect.bisect_right(self.starts, at) - 1
        if i >= 0:
            a, data = self.segments[i]
            if at < a + len(data):
                return data[at - a:at - a + n]
        return b''

    def word(self, at):
        b = self.bytes(at, 4)
        return struct.unpack('>I', b)[0] if len(b) == 4 else 0

    def is_bss(self, at):
        return not self.bytes(at, 1) and any(a <= at < a + n for a, n in self.bss)

    def enter(self, unit):
        """The unit whose own names (config/names/<Folder>_<Unit>.txt) come first from here on."""
        self.own = self.lists.get(os.path.splitext(unit)[0].replace('/', '_'), {})
        path = os.path.join(ROOT, 'src', unit)
        text = open(path, encoding='utf-8').read() if os.path.exists(path) else ''
        self.unlisted = set(re.findall(r'^static (?!inline)[^(;{}=\n]*?\b(\w+)(?:\[[^\n]*?\])*\s*(?:=|;)', text, re.M)) - set(self.own)
        own = sorted(a for a in self.own.values() if a in self.size)
        runs = []       # a list may name functions of other files too: the unit is where most of them are
        for a in own:
            if runs and a - runs[-1][-1] < 0x4000:
                runs[-1].append(a)
            else:
                runs.append([a])
        run = max(runs, key=len, default=[0])
        self.span = (run[0], run[-1])

    def find(self, name):
        """The address behind a C++ name: fn_7F0080EC, lbl_80573060, or a name in the lists."""
        m = re.search(r'(?:^|::)(?:fn|lbl|jtbl)_([0-9A-F]{8})$', name)
        if m:
            return int(m[1], 16)
        if name in self.unlisted:       # another unit's list may have the same name for its own
            return None
        if name in self.copies and name not in self.own:
            same, i = self.copies[name], bisect.bisect_left(self.copies[name], self.span[0])
            return same[i] if i < len(same) else None
        return self.own.get(name) or self.addr.get(name)

    def name(self, at):
        if at in self.names:
            return self.names[at]
        return f'fn_{at:08X}' if at in self.size else f'lbl_{at:08X}'

    def refs(self, at):
        """{offset: address} for the instructions of a function that point at data: through lis, a base register kept from
        one, or the small data registers. In the order of the code, so a register set on two paths may be wrong."""
        known, out = {}, {}
        for k in range(0, self.size.get(at, 0), 4):
            w = self.word(at + k)
            op, d, a, imm = w >> 26, w >> 21 & 31, w >> 16 & 31, ((w & 0xFFFF) ^ 0x8000) - 0x8000
            base = R2 if a == 2 else R13 if a == 13 else known.get(a) if a else None
            if op == 15:
                known[d] = ((base or 0) + (imm << 16)) & 0xFFFFFFFF
                if a and base is None:
                    known.pop(d)
            elif op == 14:
                if base is not None:
                    out[k] = known[d] = (base + imm) & 0xFFFFFFFF
                else:
                    known.pop(d, None)
            elif 32 <= op <= 55:
                if base is not None:
                    out[k] = (base + imm) & 0xFFFFFFFF
                if op & 1 and op != 47 and op != 46 and base is not None:       # with update
                    known[a] = out[k]
                if op in (32, 33, 34, 35, 40, 41, 42, 43):
                    known.pop(d, None)
                elif op == 46:
                    for r in range(d, 32):
                        known.pop(r, None)
            elif op == 31 and w >> 1 & 0x3FF == 444:         # mr
                s, b = d, w >> 11 & 31
                if s == b and s in known:
                    known[a] = known[s]
                else:
                    known.pop(a, None)
            elif op in (18, 16) and w & 1 or op == 19 and w & 1:
                for r in (0, *range(3, 13)):
                    known.pop(r, None)
            elif op in (20, 21, 23, 24, 25, 26, 27, 28, 29):
                known.pop(a, None)
            elif op in (7, 8, 12, 13):
                known.pop(d, None)
            elif op == 31:
                x = w >> 1 & 0x3FF
                known.pop(a if x in (24, 536, 792, 824, 28, 60, 124, 316, 412, 476, 284, 922, 954, 26) else d, None)
        return out

    def owner(self, at):
        """The function an instruction belongs to."""
        i = bisect.bisect_right(self.entries, at) - 1
        a = self.entries[i] if i >= 0 else 0
        return a if a and at < a + self.size[a] else None
