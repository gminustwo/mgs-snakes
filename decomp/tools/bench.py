"""Run a function of the game and our version of it on the same made-up world, and compare everything they do.

The world comes from the C++ types: objects are filled field by field, pointers lead to more filled objects, function
pointers to stand-ins that log the call. Compared: what comes back, every changed word of memory outside the stack, the
writes to hardware registers in order, and the calls made with their arguments. Two ways to run:
  real     calls run the game's own code; only allocation and calls through made-up pointers are stand-ins
  mocked   every call is logged and answered with a made-up result
"""
import ctypes
import math
import os
import random
import re
import struct
import time

from cxx import SCALARS, split_args, strip_cv
from dol import R13, R2, RODATA, ROOT
from shapes import SHAPES, template

PAGE = 0x1000
OURS, OURS_MAX = 0x7E800000, 0x400000    # our object, within a branch's reach of the module and of main.dol
STUBS, STUBS_SIZE = 0x7EC00000, 0x40000  # stand-ins
MODULE, MODULE_SIZE = 0x7F000000, 0x4A0000
HEAP, HEAP_SIZE = 0x70000000, 0x1000000
STACK, STACK_SIZE = 0x74000000, 0x40000
SP = STACK + STACK_SIZE - 0x4000
STOP = STUBS + STUBS_SIZE - 0x100
FLOATS = [0.0, -0.0, 1.0, -1.0, 0.5, 2.0, 0.1, 0.2, 99.0, 100.0]
SMALL = [0, 0, 0, 1, 1, 2, 3, 4, 5, 8, 14, 31, -1, 100, -37, 250]
STRINGS = [b'', b'a', b'sna_def', b'area01a', b'demo50a', b'a/b.c']
ALLOC = {'GV_AllocMemory': 0, 'HeapAlloc': 2}        # and which argument is the size
FREE = {'GV_FreeMemory': 0, 'HeapFree': 1}
GAPS = 0, 0, 0x60, 0x200, 0x500        # bytes left free behind a made-up object
PURE = ('sin', 'cos')       # they write only what ReduceAngle leaves in their own stack
LIBC = ('MemCopy', 'MemSet', 'memset', 'memcpy', 'memmove', 'strcpy', 'strncpy', 'strlen', 'strcmp', 'strncmp', 'memcmp')
COUNTS = ('count', 'size', 'num', 'capacity', 'length')
MAX_ENTRIES = 4096
STEPS = 400000
# as the game sets them once at its start (8004BCB0): u8, u16, s8, s16; 6 and 7 are s16 as well, times 65536 and divided by 16384
QUANTIZERS = {2: 0x00040004, 3: 0x00050005, 4: 0x00060006, 5: 0x00070007, 6: 0x30073007, 7: 0x0E070E07}
WORLDS = 600          # so many different sets of objects; further runs change only the arguments and results of calls
POOL = 3000           # how many made-up numbers of a type to pick from
TIES = (0, 0, 0, 2, 3, 4)          # per run: from how few values floats are picked
LOW = bytes(i & 3 for i in range(256))
STATUS = ['ok', 'stopped', 'bad address', 'bad instruction', 'did not return']


def isnan(w):
    return w & 0x7F800000 == 0x7F800000 and w & 0x7FFFFF != 0


def f32(v):
    try:
        return struct.unpack('>f', struct.pack('>f', v))[0]
    except (OverflowError, ValueError):
        return math.inf


def pick(r, rule):
    """A number by a rule from a unit's .json: [low, high], or a list of the values there are."""
    return r.randint(*rule) if len(rule) == 2 else r.choice(rule)


def close(p, q):
    """Two words that are floats and nearly the same: another rounding, not another result."""
    if isnan(p) and isnan(q):           # the game's own addresses look like NaNs too
        return not any(MODULE < x < MODULE + MODULE_SIZE for x in (p, q))
    a, b = struct.unpack('>2f', struct.pack('>2I', p, q))
    if not all(x == 0 or 1e-9 < abs(x) < 1e12 for x in (a, b)):
        return False
    if a == b:          # 0 and -0
        return False
    return abs(a - b) <= 2e-5 * max(1.0, abs(a), abs(b))


ZEROS = {0, 0x80000000}     # 0 and -0: c - a * b in one instruction gives -0 where the two are the same, in two it gives 0


def brief(v):
    return f'{v[1]:g}' if isinstance(v, tuple) and v and v[0] == 'f' else hex(v) if isinstance(v, int) else str(v)[:60]


def parts(x, y, at=()):
    """Where two logged arguments differ, down to the single field."""
    if isinstance(x, tuple) and isinstance(y, tuple) and len(x) == len(y) and x[:1] != ('f',):
        for i, (p, q) in enumerate(zip(x, y)):
            yield from parts(p, q, (*at, i))
    elif alike(x, y) == 2:
        yield at


def alike(x, y):
    """0 the same, 1 the same but for a float's rounding, 2 different. x is the game's: what it never set may be anything."""
    if x == y or x == UNSET or isinstance(y, Ours) and y.same(x):
        return 0
    if isinstance(x, tuple) and isinstance(y, tuple) and len(x) == len(y):
        if len(x) == 2 and x[0] == 'f' == y[0]:
            if x[1] != x[1] and y[1] != y[1]:
                return 0
            return 1 if abs(x[1] - y[1]) <= 2e-5 * max(1.0, abs(x[1]), abs(y[1])) else 2
        return max((alike(a, b) for a, b in zip(x, y)), default=0)
    return 2


def key(x):
    """A logged call as a table's key: there a NaN is equal to a NaN."""
    return tuple(map(key, x)) if isinstance(x, tuple) else 'nan' if x != x else x


def far(x, y):
    """How far apart the floats of two logged calls are, all together."""
    if isinstance(x, tuple) and isinstance(y, tuple):
        if len(x) == 2 and x[0] == 'f' == y[0]:
            return abs(x[1] - y[1]) if x[1] - y[1] == x[1] - y[1] else 0
        return sum(map(far, x, y))
    return 0


UNSET = 'unset'       # a local's field that nothing wrote yet


class Ours(str):
    """A constant of our object, as text for messages. The game's is the same if its bytes are: raw is no longer than the constant."""

    def __new__(cls, raw, game):
        s = raw.split(b'\0')[0]
        text = bool(s) and all(32 <= c < 127 or c == 10 for c in s)
        raw = raw[:len(s) + 1] if text else raw[:8]
        me = super().__new__(cls, 'text:' + s.decode('latin1') if text else 'data:' + raw.hex())
        me.raw, me.game = raw, game
        return me

    def same(self, at):
        return isinstance(at, int) and bool(self.raw) and self.game.bytes(at, len(self.raw)) == self.raw


class Engine:
    """tools/engine/engine.cpp"""

    def __init__(self):
        e = self.e = ctypes.CDLL(os.path.join(ROOT, 'build', 'engine.dll' if os.name == 'nt' else 'engine.so'))
        u32, i32, p = ctypes.c_uint32, ctypes.c_int, ctypes.POINTER(ctypes.c_uint32)
        for name, args, res in (
                ('engInit', [], ctypes.c_uint64), ('engMap', [u32, u32], i32), ('engStop', [u32, i32], None),
                ('engLevel', [i32], None), ('engRestore', [i32], None), ('engWrite', [u32, ctypes.c_char_p, u32], i32),
                ('engReadable', [u32, u32], i32), ('engIsSet', [u32, u32], i32), ('engCover', [u32, u32, i32], None),
                ('engCovered', [ctypes.c_char_p], u32), ('engSetF', [i32, ctypes.c_double], None),
                ('engGetF', [i32], ctypes.c_double), ('engSetR', [i32, u32], None), ('engGetR', [i32], u32),
                ('engLr', [], u32), ('engReset', [u32, u32, u32, u32], None),
                ('engRun', [p, p, ctypes.c_uint64], i32), ('engChanges', [u32, u32, p, u32], u32),
                ('engIo', [p, u32], u32), ('engStart', [u32], None), ('engMark', [], None), ('engUnmark', [], None), ('engEntries', [ctypes.POINTER(p)], u32)):
            f = getattr(e, name)
            f.argtypes, f.restype = args, res
            setattr(self, name[3:].lower(), f)
        self.base = self.init()
        self.buf = (u32 * 0x30000)()

    def get(self, at, n):
        if not self.readable(at, n):
            raise MemoryError(f'reads {at:#x}')
        return ctypes.string_at(self.base + at, n)

    def put(self, at, data):
        if at + len(data) > 1 << 32 or not self.write(at, data, len(data)):     # engWrite checks no page if the end wraps to 0
            raise MemoryError(f'writes {at:#x}')

    def go(self, pc, limit):
        a, b = ctypes.c_uint32(pc), ctypes.c_uint32()
        st = self.run(ctypes.byref(a), ctypes.byref(b), limit)
        return st, a.value, b.value


class World:
    """One made-up set of objects. The same seed gives the same world, so both versions meet the same one."""

    def __init__(self, bench, r):
        self.b, self.r, self.cxx = bench, r, bench.cxx
        self.next = HEAP + 0x100
        self.objects = {}
        self.turn = 0
        self.made = 0         # objects so far
        self.odd = False      # holds a value its enum doesn't have

    def alloc(self, size):
        a = self.next
        self.next = (a + max(size, 8) + 63) & ~31
        if self.next > HEAP + HEAP_SIZE - 0x100000:
            raise MemoryError('heap')
        return a

    def float(self):
        r = self.r
        if r.ties:           # comparisons must meet equal values too
            return r.choice([-1.0, 0.0, 1.0, 2.0][:r.ties])
        if self.b.near[1] and r.random() < 0.15:
            return r.choice(self.b.near[1])
        x = r.random()
        if x < 0.3:
            return r.choice(FLOATS)
        return r.uniform(-50, 50) if x < 0.94 else r.choice([-0.0] if self.b.finite else [math.inf, -math.inf, math.nan, -0.0])

    def scalar(self, t, owner='', field=''):
        """The bytes of one scalar of type t."""
        r, t = self.r, strip_cv(t)
        rule = self.b.rules.get(owner, {}).get(field) or self.b.rules.get(t.split('::')[-1])
        if isinstance(rule, list):
            if t == 'float':
                return struct.pack('>f', r.uniform(*rule))
            n = self.cxx.size(t) or 4
            return (pick(r, rule) & (1 << 8 * n) - 1).to_bytes(n, 'big')
        if t == 'float':
            return struct.pack('>f', self.float())
        if t == 'double':
            return struct.pack('>d', self.float())
        if t in ('bool', '_Bool'):
            return bytes([r.randrange(2)])
        if t in self.cxx.enums:
            vals, n = self.cxx.enums[t]
            if vals and (self.turn % 4 != 3 or r.random() < 0.97):     # one world in four holds values it hasn't
                v = r.choice(vals)
            else:
                v = r.randint(-1, 8)
                self.odd = self.odd or bool(vals) and v not in vals
            return (v & (1 << 8 * n) - 1).to_bytes(n, 'big')
        n = SCALARS.get(t, 4)
        counts = any(w in field.lower() for w in COUNTS)
        if counts and r.random() < 0.8:
            v = r.randrange(4)       # loops stay short, but limits a little higher get met too
        elif r.random() < (0.35 if t == 'unsigned int' else 0.15):
            v = 1 << r.randrange(8 * n)     # flags
        elif self.b.near[0] and r.random() < 0.25:
            v = r.choice(self.b.near[0])
        else:
            v = r.choice([0, 0, 1, 1, 2, 3, 4, 5, 8, 14, 31, -1, r.randrange(-300, 300), r.randrange(17), r.randrange(17)])
            if ('unsigned' in t or counts) and r.random() < 0.9:
                v = abs(v)
        return (v & (1 << 8 * n) - 1).to_bytes(n, 'big')

    def numbers(self, n):
        """n bytes of small numbers, for what no class explains."""
        return struct.pack(f'>{n // 4 + 1}i', *self.r.choices(SMALL, k=n // 4 + 1))[:n]

    def pointer(self, t, depth, owner='', maybe_null=True, field=''):
        """An address for a pointer or reference type."""
        r = self.r
        if '(' in t:
            return self.b.stub(f'{owner}.{field}' if field else 'fn:' + t, self.cxx.pointee_sig(t))
        p = strip_cv(t)[:-1]
        if maybe_null and r.random() < 0.12:
            return 0
        if p == 'char':
            a = self.alloc(32)
            self.b.put(a, r.choice(STRINGS) + b'\0')
            return a
        full = self.cxx.resolve(p, owner)
        have = self.objects.setdefault(full, [])
        if have and (full in self.b.large or r.random() < 0.25 or depth > 3 or len(have) >= 4 or self.made > 80):
            return have[int(r.random() * len(have))]
        if depth > 3:
            return 0
        self.made += 1
        size = self.cxx.size(full)
        if size is None:     # only declared: a block of plain numbers
            a = self.alloc(0x400)
            self.b.put(a, self.numbers(0x400))
            have.append(a)
            return a
        many = 1 if size > 0x400 else 3
        a = self.alloc(size * many)
        # room behind it, another amount each time: a function that writes a longer array must not always cover the same mistake
        self.next += r.choice(GAPS)
        have.append(a)
        for i in range(many):
            self.fill(full, a + i * size, depth + 1, owner)
        return a

    def field(self, cls, name):
        if name not in self.cxx.members[cls]:
            raise TypeError(f'{cls} has no field {name}')
        return self.cxx.members[cls][name]

    args = staticmethod(split_args)

    def put(self, at, fmt, *v):
        self.b.put(at, struct.pack(fmt, *v))

    def fill(self, t, at, depth=0, owner=''):
        """Made-up values for every field, then data inside put in order."""
        self.values(t, at, depth, owner)
        for off, cls in self.cxx.shaped(t, owner):
            if off or cls != self.cxx.resolve(t, owner):
                self.values(cls, at + off, depth, owner)
            for shapes in (SHAPES, self.b.shapes):
                if template(cls) in shapes:
                    shapes[template(cls)](self, cls, at + off, depth)

    def plan(self, t, owner):
        """How to fill a type, worked out once: ('noise', offset, length) for long byte arrays, ('pool', offset, count,
        key) for plain numbers next to each other, ('one', field) for everything else."""
        known = self.b.plans.get((t, owner))
        if known is not None:
            return known
        full = self.cxx.resolve(t, owner)
        done = [(o, o + self.cxx.size(c)) for o, c in self.cxx.shaped(t, owner) if c != full]
        known, last = [], None
        for off, typ, bits, field, own in self.cxx.flat(t, owner):
            if any(lo <= off < hi for lo, hi in done):
                continue            # the builder sets these
            if typ != 'vptr':
                typ = self.cxx.resolve(typ, own)
            plain = strip_cv(typ)
            rules = self.b.rules
            if bits or plain not in SCALARS and plain not in ('float', 'double', 'bool', '_Bool') or plain in self.cxx.enums \
                    or field in rules.get(own, {}) or plain.split('::')[-1] in rules:
                known.append(('one', off, typ, bits, field, own))
                last = None
                continue
            size = self.cxx.size(plain)
            key = plain, any(w in (field or '').lower() for w in COUNTS)
            if last and last[3] == key and last[1] + last[2] * size == off:
                last[2] += 1
            else:
                last = ['pool', off, 1, key]
                known.append(last)
        for op in known:
            if op[0] == 'pool' and op[2] >= 64 and op[3] in (('unsigned char', False), ('signed char', False), ('char', False)):
                op[0] = 'noise'
        self.b.plans[t, owner] = known
        return known

    def pool(self, key):
        """Many numbers of one type, picked as scalar() does, in one piece."""
        k = key, self.r.ties, self.b.near_no
        known = self.b.pools.get(k)
        if known is None:
            mine, self.r = self.r, random.Random(f'pool:{key}:{self.r.ties}:{self.b.near}')
            self.r.ties = mine.ties
            known = self.b.pools[k] = b''.join(self.scalar(key[0], '', 'count' if key[1] else '') for _ in range(POOL))
            self.r = mine
        return known

    def values(self, t, at, depth, owner):
        size = self.cxx.size(t, owner)
        if not size:
            return
        buf, r = bytearray(self.b.e.get(at, size)), self.r
        random01, pools = r.random, {}
        for kind, off, *rest in self.plan(t, owner):
            if kind == 'pool':
                n, key = rest
                pool = pools.get(key)
                if pool is None:
                    pool = pools[key] = self.pool(key)
                size1 = len(pool) // POOL
                while n > 0:                # a stretch from anywhere in the pool
                    k = n if n < 64 else 64
                    p = int(random01() * (POOL - k)) * size1
                    buf[off:off + k * size1] = pool[p:p + k * size1]
                    off += k * size1
                    n -= k
                continue
            if kind == 'noise':
                n = rest[0]
                how = r.random()             # noise, small numbers or nothing at all
                raw = bytes(n) if how >= 0.7 else r.randbytes(n)
                buf[off:off + n] = raw if how < 0.4 else raw.translate(LOW)
                continue
            typ, bits, field, own = rest
            if typ == 'vptr':
                raise TypeError('C++ virtual functions: the game\'s tables have another layout, write them out')
            if bits:
                lo, hi = bits
                for b in range(lo, hi + 1):
                    m = 0x80 >> b % 8
                    buf[off + b // 8] = buf[off + b // 8] & ~m | (m if r.random() < 0.5 else 0)
                continue
            if typ.endswith(('*', '&')) or typ.endswith(')'):
                v = struct.pack('>I', self.pointer(typ, depth, own, field=field))
            elif '[' in typ:                  # raw bytes: what the class doesn't explain yet
                n = self.cxx.size(typ, own)
                v = bytes(n) if n > 0x400 else self.numbers(n)
            else:
                v = self.scalar(typ, own, field)
            buf[off:off + len(v)] = v
        self.b.put(at, bytes(buf[:size]))


class Rules(dict):
    """A unit's ranges, by class and field. A field in an unnamed struct or union belongs to the class around it."""

    def get(self, owner, other=None):
        return dict.get(self, owner.split('::(')[0], other)


class Bench:
    """The engine with the game and our object loaded."""

    def __init__(self, game, obj, ours, cxx, rules, variables, own=()):
        self.worlds, self.log, self.building = {}, None, 0.0
        self.own, self.large = own, None
        self.plans, self.pools = {}, {}
        self.g, self.obj, self.cxx, self.rules, self.globals = game, obj, cxx, Rules(rules), variables
        self.kinds_at, self.hidden, self.whole = {}, [], []      # {type: {offset of a word: whether it can't be a float}}
        self.calls = 400                        # how many calls a run may make
        self.shapes = {}
        self.stubs, self.stub_at = [], {}
        e = self.e = Engine()
        for at, n in ((OURS, OURS_MAX), (STUBS, STUBS_SIZE), (HEAP, HEAP_SIZE), (STACK, STACK_SIZE),
                      (0x80000000, 0x1800000), (MODULE, MODULE_SIZE), (0xCC000000, 0x10000), (0xE0000000, 0x4000)):
            if not e.map(at, n):
                raise MemoryError('no memory for the engine')
        self.sigs = {}
        for f in cxx.fns.values():
            at = game.find(f['qual'])
            if at:
                self.sigs[at] = f
        self.mine = {obj.sec[sh]['addr'] + v: obj.address(n, game) for n, (sh, v, _) in obj.functions(True).items()
                     if obj.address(n, game)}
        self.unit = self.constants(set(self.mine.values()))
        self.nears = {}
        self.set_near(self.unit)
        self.special = [a for n, a in game.addr.items() if n in ALLOC or n in FREE]
        for a in range(STUBS, STUBS + STUBS_SIZE, 4):
            e.stop(a, 1)
        for a in self.special:
            e.stop(a, 1)
        for at, data in game.segments:
            ctypes.memmove(e.base + at, data, len(data))
        self.set_ours(ours)
        self.mocked, self.steps, self.args, self.lists = False, STEPS, {}, {}
        self.pure_at, self.model = {}, None
        self.ranges, self.quantizers, self.finite = {}, dict(QUANTIZERS), False
        mine = {a for a in game.own.values() if a in game.size and game.span[0] <= a <= game.span[1]}      # also statics that clang inlined everywhere
        from match import HELPERS       # 64-bit shifts and divisions, which clang does in place
        self.leave_out = set(own) | mine | set(HELPERS.values()) | game.helpers | {a for a in game.size if game.name(a) in LIBC}
        for a in game.size:
            self.e.start(a)

    def constants(self, functions):
        """The numbers the game's code compares with and loads, and their neighbors: (integers, floats). Limits are where
        mistakes hide, and plain random numbers seldom meet them."""
        ints, floats = set(), set()
        for a in functions:
            refs = self.g.refs(a)
            for p in range(a, a + self.g.size.get(a, 0), 4):
                w = self.g.word(p)
                op, ra, imm = w >> 26, w >> 16 & 31, ((w & 0xFFFF) ^ 0x8000) - 0x8000
                if op in (10, 11) or op == 14 and ra == 0:
                    ints.update((imm - 1, imm, imm + 1))
                elif op in (24, 26, 28):            # ori, xori, andi.: the bits themselves; the ones below: in the upper half
                    ints.add(w & 0xFFFF)
                elif op in (25, 27, 29):
                    ints.add((w & 0xFFFF) << 16)
                elif op == 21:                      # rlwinm: the bits of the source it keeps, and the ones it drops
                    sh, mb, me = w >> 11 & 31, w >> 6 & 31, w >> 1 & 31
                    keep = sum(1 << 31 - (mb + k) % 32 for k in range((me - mb) % 32 + 1))
                    keep = (keep >> sh | keep << 32 - sh) & 0xFFFFFFFF
                    ints.update(v for v in (keep, keep ^ 0xFFFFFFFF) if bin(v).count('1') <= 16 or sh == 0)
                elif op in (48, 50) and p - a in refs:
                    n = 4 if op == 48 else 8
                    raw = self.g.bytes(refs[p - a], n)
                    if len(raw or b'') == n:
                        floats.add(struct.unpack('>f' if n == 4 else '>d', raw)[0])
        return tuple(sorted(ints - set(range(-1, 6)))), tuple(sorted({v for v in floats if 1e-4 < abs(v) < 1e6}))

    def set_near(self, near):
        self.near, self.near_no = near, self.nears.setdefault(near, len(self.nears))

    def set_ours(self, ours):
        self.clean = ours
        ctypes.memmove(self.e.base + OURS, ours, len(ours))

    def mode(self, mocked):
        if mocked == self.mocked:
            return
        self.mocked = mocked
        from match import HELPERS       # part of their callers: clang does most of what they do in place
        run = set(HELPERS.values())
        for a in self.g.entries:
            if a not in self.g.helpers and a not in run and a not in self.special:
                self.e.stop(a, mocked)
        for a, theirs in self.mine.items():
            if theirs not in run:
                self.e.stop(a, mocked)

    def stub(self, name, sig):
        if name not in self.stub_at:
            self.stub_at[name] = STUBS + 4 * len(self.stubs)
            self.stubs.append((name, sig))
        return self.stub_at[name]

    def put(self, at, data):
        self.e.put(at, data)
        if self.log is not None:
            self.log.append((at, bytes(data)))

    # -- one run
    def large_types(self):
        """The classes over 2 KB this unit's functions take: made with the globals, once per run, not per function."""
        out = {}
        for at in self.own:
            sig = self.sigs.get(at)
            if sig:
                for t in ([sig['cls'] + '*'] if sig['cls'] and not sig['static'] else []) + list(sig['params']):
                    t = strip_cv(t)
                    if t.endswith(('*', '&')) and '(' not in t:
                        full = self.cxx.resolve(strip_cv(t[:-1]), sig['cls'])
                        if (self.cxx.size(full) or 0) > 0x800:
                            out[full] = True
        return out

    def merged(self, puts):
        """The same writes in few large pieces, as they are in memory now."""
        out = []
        for a, n in sorted((at, len(data)) for at, data in puts):
            if out and a <= out[-1][1] + 64:
                out[-1][1] = max(out[-1][1], a + n)
            else:
                out.append([a, a + n])
        return [(a, self.e.get(a, b - a)) for a, b in out]

    def globals_of(self, turn):
        """The unit's global data for one run. The same for every function of the unit, so it is made once and then put
        back; what differs from function to function is the arguments."""
        known = self.worlds.get(turn)
        if known:
            w = self.world = World(self, None)
            w.turn, w.next, w.made, w.odd, objects, puts = known
            w.objects = {k: list(v) for k, v in objects.items()}
            for at, data in puts:
                self.e.put(at, data)
            return w
        t0 = time.time()
        r = random.Random(f'world:{turn}')
        r.ties = TIES[turn % 6]
        w = self.world = World(self, r)
        w.turn = turn
        self.log = []
        if self.large is None:
            self.large = self.large_types()
        try:
            for full in self.large:       # two of each, so that functions taking two meet different ones as well
                for a in (w.alloc(self.cxx.size(full)), w.alloc(self.cxx.size(full))):
                    w.objects.setdefault(full, []).append(a)
                    w.fill(full, a, 1)
            for at, t in self.globals:
                if at in self.ranges:
                    n = self.cxx.size(t)
                    self.put(at, (pick(r, self.ranges[at]) & (1 << 8 * n) - 1).to_bytes(n, 'big'))
                elif t.endswith('*'):
                    self.put(at, struct.pack('>I', w.pointer(t, 1, maybe_null=r.random() < 0.3)))
                elif re.search(r'\*\s*const$', t) and self.g.is_bss(self.g.word(at)) and self.g.word(at) not in dict(self.globals):
                    w.fill(strip_cv(t)[:-1].strip(), self.g.word(at), 1)        # the data behind a pointer that never changes (gGx)
                elif self.g.is_bss(at) or r.random() < 0.5 and 'const' not in t and '[' not in t and t in SCALARS:
                    w.fill(t, at, 1)
        finally:
            puts, self.log = self.merged(self.log), None
            self.building += time.time() - t0
        self.worlds[turn] = (w.turn, w.next, w.made, w.odd, {k: list(v) for k, v in w.objects.items()}, puts)
        return w

    def start(self, sig, r, turn):
        """Build the world, then the registers a call with this signature takes."""
        self.set_near(self.unit)
        w = self.globals_of(turn)
        self.set_near(self.here)
        w.r = r
        regs = Regs()
        scope = sig['cls']
        n = self.ret_kind(sig)
        if n[0] == 'sret':
            regs.sret = w.alloc(n[1])
            regs.word(regs.sret)
        if scope and not sig['static']:
            regs.word(w.pointer(scope + '*', 0, maybe_null=False))
        limits = self.args.get(sig.get('qual') or sig['name'], {})
        for i, t in enumerate(sig['params']):
            if str(i + 1) in limits:
                regs.word(pick(r, limits[str(i + 1)]))
                continue
            full = self.cxx.resolve(t, scope)
            vals = self.cxx.enums.get(full, ([],))[0]
            if len(vals) > 4 and r.random() < 0.9:      # every value gets its turn
                regs.word(vals[w.turn % len(vals)])
            else:
                self.pass_value(regs, w, t, scope)
        return regs

    def pass_value(self, regs, w, t, scope):
        s = strip_cv(t)
        if s.endswith(('*', '&')) or s.endswith(')'):
            regs.word(w.pointer(t, 1, scope, maybe_null=not s.endswith('&')))
            return
        full = self.cxx.resolve(s, scope)
        if full in ('float', 'double'):
            v = w.scalar(full)
            regs.float(struct.unpack('>f' if full == 'float' else '>d', v)[0], full == 'double')
        elif full in SCALARS or full in self.cxx.enums:
            v = w.scalar(full)
            unsigned = 'unsigned' in full or full in ('bool', '_Bool')
            v = int.from_bytes(v, 'big', signed=not unsigned)
            if self.cxx.size(full) == 8:
                regs.pair(v)
            else:
                regs.word(v)
        else:
            size = self.cxx.size(full)
            if not size:
                raise TypeError(f'{t} is not defined')
            a = w.alloc(size)
            w.fill(full, a, 1)
            regs.word(a)

    def ret_kind(self, sig):
        t = strip_cv(sig['ret'])
        if sig['ctor'] or t == 'void' or not t:
            return ('void', 0)
        if t.endswith(('*', '&')) or t.endswith(')'):
            return ('ptr', t)
        full = self.cxx.resolve(t, sig['cls'])
        if full.endswith(('*', '&', ')')):      # a typedef of a pointer
            return ('ptr', full)
        if full in ('float', 'double'):
            return (full, 1)
        size = self.cxx.size(full)
        if full in SCALARS or full in self.cxx.enums:
            return ('int', size)
        if not size:
            raise TypeError(f'{t} is not defined')
        if size <= 8 and self.cxx.classes.get(full, {}).get('trivial', False):
            return ('int', size)
        return ('sret', size, full)

    def run(self, pc, regs, seed, junk=0):
        e = self.e
        e.level(1)
        e.put(SP - 0x3000, bytes(0x3800))
        e.reset(STOP, SP, R2, R13)
        if junk:
            r = random.Random(junk)
            e.put(SP - 0x3000, r.randbytes(0x3000) if junk < 3 else struct.pack('>I', HEAP + 0x100) * 0xC00)
            for i in (0, *range(3, 13), *range(14, 32)):
                e.setr(i, r.randrange(1 << 32))
            for i in range(32):
                e.setf(i, r.uniform(-1000, 1000))
        for i, v in self.quantizers.items():
            e.setr(32 + int(i), v)
        self.trace, self.loose, self.order, self.count, self.asked = [], [], [], 0, {}
        count = self.world.made
        top, made = self.world.next, {k: len(v) for k, v in self.world.objects.items()}
        noted = dict(vars(self.world))
        for i, v in enumerate(regs.r):
            if v is not None:
                e.setr(3 + i, v & 0xFFFFFFFF)
        for i, v in enumerate(regs.f):
            e.setf(1 + i, v)
        if regs.stack:
            e.put(SP + 8, struct.pack(f'>{len(regs.stack)}I', *(v & 0xFFFFFFFF for v in regs.stack)))
        out = Out()
        out.err = None
        self.seed = seed
        first, calls = pc, 0
        try:
            while calls < self.calls:
                st, pc, bad = e.go(pc, self.steps)
                if st != 1:
                    out.err = f'{STATUS[st]} {bad:#x}' if st == 2 else STATUS[st]
                    break
                if pc == STOP:
                    break
                if pc == first and not self.called(e.lr(), pc):     # a loop that begins at the first instruction
                    continue
                calls += 1
                self.stand_in(pc)
                pc = e.lr() & ~3
                if pc == STOP:
                    break
            else:
                out.err = 'too many calls'
        except (MemoryError, TypeError, struct.error) as x:
            out.err = f'stand-in: {x}'
        out.trace, out.loose, out.order, out.where = self.trace, self.loose, self.order, {}
        for i, (here, _, args) in enumerate(self.loose):
            out.where.setdefault((here, key(args)), []).append(i)
        out.r = e.getr(3), e.getr(4)
        out.f = e.getf(1)
        n = e.changes(STACK, STACK + STACK_SIZE, e.buf, 0x10000)
        if n > 0x10000:
            out.err = out.err or 'too many writes'
            n = 0x10000
        out.mem = {}
        for i in range(n):
            a = e.buf[3 * i]
            if not OURS <= a < OURS + OURS_MAX and a >> 16 != 0xCC00:
                out.mem[a] = (e.buf[3 * i + 1], e.buf[3 * i + 2])
        out.coded = any(a in self.g.size for a in out.mem)
        n = min(e.io(e.buf, 0x30000), 0x30000)
        out.io = tuple(e.buf[:n])
        out.calls = self.entries()
        e.restore(1)
        e.level(0)
        self.world.next, self.world.made = top, count
        # what the stand-ins made up during this run must not be there for the other version's
        self.world.objects = {k: self.world.objects[k][:n] for k, n in made.items()}
        for k in vars(self.world).keys() - noted.keys():        # nor what a shape noted about it (w.enemy = ...)
            delattr(self.world, k)
        return out

    def called(self, lr, at):
        """Whether the link register comes from a call of this address, not from the call before."""
        w = int.from_bytes(self.e.get(lr - 4 & 0xFFFFFFFC, 4), 'big')
        if w in (0x4E800421, 0x4E800021):       # bctrl, blrl
            return True
        return w >> 26 == 18 and w & 1 == 1 and (lr - 4 + (w & 0x3FFFFFC) - ((w & 0x2000000) << 1) - at) & 0xFFFFFFFC == 0

    def random(self, number):
        r = random.Random(f'{self.seed}:{number}')
        r.ties = TIES[self.world.turn % 6]
        return r

    def stand_in(self, at):
        """Answer a call. What is made up depends on the call's number; ours gets the numbers the same calls had in the game's
        run (self.model), as pure functions may come in another order."""
        e = self.e
        if STUBS <= at < STUBS + STUBS_SIZE:
            i = (at - STUBS) // 4
            if i >= len(self.stubs):
                raise TypeError(f'jump to {at:#x}')
            name, sig = self.stubs[i]
        else:
            at = self.mine.get(at, at)
            name, sig = self.g.name(at), self.sigs.get(at)
        x = [e.getr(3 + i) for i in range(8)]
        ret = None
        if name in ALLOC:
            size = x[ALLOC[name]]
            if size > 0x80000:
                raise MemoryError('huge allocation')
            self.trace.append(('alloc', *x[:ALLOC[name] + 1]))
            ret = self.world.alloc(size)
        elif name in FREE:
            self.trace.append(('free', self.normal(x[FREE[name]])))
        elif name in LIBC and (sig is None or name in ('memcpy', 'memset')):
            e.setr(3, self.libc(name, x) & 0xFFFFFFFF)
            return          # copying memory isn't counted: one compiler calls memcpy where the other copies in place
        else:
            if sig is not None and self.getter(at):
                # what it returns depends on what it's asked only, so the compiler may call several in any order
                n, own = len(self.trace), sig['params'] or sig['cls'] and not sig['static']
                own = random.Random(f'{self.seed}:{name}:{self.normal(x[0]) if own else 0}')
                own.ties = TIES[self.world.turn % 6]
                self.mock(name, sig, x, own)
                del self.trace[n:]
                return
            pure = sig is not None and self.pure(at)
            if pure and self.ret_kind(sig)[0] in ('int', 'float', 'double'):
                self.mock(name, sig, x, lambda args: self.random(self.number(pure, args)))
                self.trace.pop()
                self.count += 1
                return
            number = self.next_number()
            self.mock(name, sig, x, self.random(number))
            return
        self.next_number()
        if ret is not None:
            e.setr(3, ret & 0xFFFFFFFF)

    def next_number(self):
        n, k = self.count, len(self.order)
        if self.model and k < len(self.model.order):
            n = self.model.order[k]
        self.order.append(n)
        self.count += 1
        return n

    def number(self, pure, args):
        """The number of a call of a pure function: that of the same call in the game's run, wherever it was between two others.
        Asked the same again it gives the same."""
        here = len(self.trace) - 1 if pure == 'reads' else None
        n, place = self.asked.get((here, key(args))), len(self.loose)
        if n is None and self.model:
            known = [(0, 0, abs(i - place), self.model.loose[i][1]) for i in self.model.where.get((here, key(args)), ())]
            for i, (there, k, had) in enumerate(self.model.loose if not known else ()):
                how = self.call_alike(had, args) if there == here and had[0] == args[0] else 2
                if how < 2:
                    known.append((how, far(had, args), abs(i - place), k))      # several may be nearly the same: the nearest
            n = min(known)[3] if known else None
        if n is None:
            n = self.count
        self.asked[here, key(args)] = n
        self.loose.append((here, n, args))
        return n

    def call_alike(self, x, y):
        """0, 1 or 2 as in alike, for two logged calls."""
        if len(x) != len(y):
            return 2
        return max(0 if isinstance(p, int) and not isinstance(q, tuple) and self.same_address(p, q) else alike(p, q) for p, q in zip(x, y))

    def pure(self, at):
        """'number' for a function of the game that only works something out of its arguments and constants, 'reads' for one that
        also looks at memory, '' for one that writes, touches the hardware or calls something that does."""
        if at not in self.pure_at:
            self.pure_at[at] = ''           # while it is looked at: one that calls itself counts as not pure
            self.pure_at[at] = self.purity(at)
        return self.pure_at[at]

    def purity(self, at):
        g, out = self.g, 'number'
        size = g.size.get(at, 0)
        if not size or size > 0x1000 or at in self.special:
            return ''
        if g.name(at) in PURE:
            return 'reads'
        refs = g.refs(at)
        for k in range(0, size, 4):
            w = g.word(at + k)
            op, a, x = w >> 26, w >> 16 & 31, w >> 1 & 0x3FF
            if op == 18:
                t = ((0 if w & 2 else at + k) + (w & 0x3FFFFFC) - ((w & 0x2000000) << 1)) & 0xFFFFFFFF
                if t in g.helpers or not w & 1 and at <= t < at + size:
                    continue
                how = self.pure(t)
                if not how:
                    return ''
                out = 'reads' if how == 'reads' else out
            elif op in (36, 37, 38, 39, 44, 45, 47, 52, 53, 54, 55, 60, 61):
                if a != 1:
                    return ''
            elif op in (32, 33, 34, 35, 40, 41, 42, 43, 46, 48, 49, 50, 51, 56, 57):
                t = refs.get(k, 0)
                if t >= 0xC0000000:
                    return ''
                if a != 1 and not RODATA[0] <= t < RODATA[1]:
                    out = 'reads'
            elif op == 4 and w >> 1 & 63 in (6, 7, 38, 39):
                if w >> 1 & 63 in (7, 39):
                    return ''
                out = 'reads'
            elif op == 31:
                if x in (339, 467):         # mfspr, mtspr: only the link and the count register
                    if (w >> 16 & 31 | (w >> 11 & 31) << 5) not in (8, 9):
                        return ''
                elif x in (23, 87, 279, 343, 535, 599, 790, 534):
                    out = 'reads'
                elif x not in (0, 32, 8, 10, 11, 24, 26, 28, 40, 60, 75, 104, 124, 136, 138, 200, 202, 232, 234, 235, 266, 284, 316, 412,
                               444, 459, 476, 491, 536, 792, 824, 922, 954, 19, 144, 520, 522, 552, 616, 747, 778, 971, 1003):
                    return ''
            elif op == 19 and x not in (0, 16, 33, 129, 193, 225, 257, 289, 417, 449) or op == 19 and x == 16 and w & 1:
                return ''           # through a pointer, or what only the system does
            elif op == 16 and w & 1 or op in (17, 63) and (op == 17 or x in (134, 711, 38, 70)):
                return ''
        return out

    def getter(self, at):
        """Whether the game's function only loads a field or a constant and returns it."""
        n = self.g.size.get(at, 0)
        if not 8 <= n <= 12:
            return False
        words = [self.g.word(at + k) for k in range(0, n, 4)]
        return words[-1] == 0x4E800020 and all(w >> 26 in (14, 15, 32, 34, 40, 42, 48, 50) for w in words[:-1])

    def mock(self, name, sig, x, r):
        """Log a call and make up its result."""
        e, w = self.e, self.world
        w.r = r
        if sig is None:
            self.trace.append((name, '?'))
            e.setr(3, r.choice([0, 1, w.pointer('int*', 1, maybe_null=False)]))
            e.setf(1, f32(w.float()))
            return
        f = [e.getf(1 + i) for i in range(8)]
        xi, fi, args, outs = 0, 0, [], []
        params = list(sig['params'])
        kind = self.ret_kind(sig)
        if sig['cls'] and not sig['static']:
            params.insert(0, sig['cls'] + ('*' if sig['ctor'] or not sig['type'].rstrip().endswith('const') else ' const*'))
        if kind[0] == 'sret':
            outs.append((x[0], kind[2]))
            args.append('out')
            xi = 1
        for t in params:
            s = strip_cv(t)
            if xi >= 8 or fi >= 8:
                break
            if s.endswith(('*', '&')) or s.endswith(')'):
                full = self.cxx.resolve(s[:-1], sig['cls'])
                onstack = STACK <= x[xi] < STACK + STACK_SIZE
                if onstack and 'const' not in t:
                    outs.append((x[xi], full))
                    args.append(('out', self.normal(x[xi], full)))
                else:
                    args.append(self.normal(x[xi], full))
                xi += 1
                continue
            full = self.cxx.resolve(s, sig['cls'])
            size = self.cxx.size(full) or 4
            if full in ('float', 'double'):
                args.append(('f', f[fi]))
                fi += 1
            elif size == 8 and (full in SCALARS or full in self.cxx.enums):
                xi += xi & 1
                args.append(x[xi:xi + 2])
                xi += 2
            elif full in SCALARS or full in self.cxx.enums:
                args.append(x[xi] & (1 << 8 * size) - 1)
                xi += 1
            else:
                args.append(self.normal(x[xi], full))
                xi += 1
        self.trace.append((name, *args))
        if callable(r):             # a pure function: made up by what it is asked, and it writes nothing
            r, outs = r((name, *args)), []
            w.r = r
        for i in range(8):          # a call leaves nothing useful behind in these
            e.setr(3 + i, 0xDEAD0000 + i)
        for i in range(14):
            e.setf(i, 12345.0 + i)
        for at, full in outs:
            w.fill(full, at, 3)
        if name in self.lists and outs:     # fills an array and returns how many: never more than its caller has room for
            at, full = outs[0]
            n = r.randrange(min(x[self.lists[name]] & 0xFFFF, 6) + 1)
            for i in range(1, n):
                w.fill(full, at + i * self.cxx.size(full), 3)
            e.setr(3, n)
            return
        if kind[0] == 'ptr':
            e.setr(3, w.pointer(sig['ret'], 2, sig['cls'], maybe_null=not kind[1].endswith('&')))
        elif kind[0] in ('float', 'double'):
            e.setf(1, f32(w.float()))
        elif kind[0] == 'int':
            t = self.cxx.resolve(sig['ret'], sig['cls'])
            if t in SCALARS or t in self.cxx.enums:
                v = int.from_bytes(w.scalar(t), 'big', signed='unsigned' not in t and t not in ('bool', '_Bool'))
                if kind[1] == 8:
                    e.setr(3, v >> 32 & 0xFFFFFFFF)
                    e.setr(4, v & 0xFFFFFFFF)
                else:
                    e.setr(3, v & 0xFFFFFFFF)
            else:
                a = w.alloc(16)
                w.fill(t, a, 3)
                e.setr(3, int.from_bytes(e.get(a, 4), 'big'))
                e.setr(4, int.from_bytes(e.get(a + 4, 4), 'big'))

    def libc(self, name, x):
        e = self.e
        if name in ('memset', 'memcpy', 'memmove', 'memcmp') and x[2] > 0x100000:
            raise MemoryError('huge copy')
        if name == 'memset':
            e.put(x[0], bytes([x[1] & 0xFF]) * x[2])
        elif name in ('memcpy', 'memmove'):
            if x[2]:
                e.put(x[0], e.get(x[1], x[2]))
        elif name == 'strcpy':
            e.put(x[0], self.cstr(x[1]) + b'\0')
        elif name == 'strncpy':
            e.put(x[0], self.cstr(x[1])[:x[2]].ljust(min(x[2], 0x10000), b'\0'))
        elif name == 'strlen':
            return len(self.cstr(x[0]))
        else:
            a, b = (e.get(x[0], x[2]), e.get(x[1], x[2])) if name == 'memcmp' else \
                (self.cstr(x[0]) + b'\0', self.cstr(x[1]) + b'\0')
            if name == 'strncmp':
                a, b = a[:x[2]], b[:x[2]]
            return (a > b) - (a < b)
        return x[0]

    def cstr(self, a):
        out = b''
        while b'\0' not in out and len(out) < 0x1000:
            out += self.e.get(a + len(out), 1)
        return out.split(b'\0')[0]

    def normal(self, v, pointee=None):
        """An address in a form both versions share: ours by the game's address, the stack by what is there."""
        if STACK <= v < STACK + STACK_SIZE:
            if pointee is None or not self.cxx.size(pointee):
                return 'stack'
            out = []
            for off, t, bits, _, owner in self.cxx.flat(pointee):
                n = self.cxx.size(t, owner)
                if bits or not n or n > 16:
                    continue
                if not self.e.isset(v + off, n):
                    out.append(UNSET)
                    continue
                raw = self.e.get(v + off, n)
                if t == 'float':
                    out.append(('f', struct.unpack('>f', raw)[0]))
                else:
                    val = int.from_bytes(raw, 'big')
                    out.append(self.normal(val) if n == 4 and (OURS <= val < OURS + OURS_MAX or
                                                               STACK <= val < STACK + STACK_SIZE) else val)
            return tuple(out)
        if OURS <= v < OURS + OURS_MAX:
            if v in self.mine:
                return self.mine[v]
            return Ours(self.clean[v - OURS:v - OURS + min(64, self.obj.room(v))], self.g)
        return v

    def same_address(self, x, y):
        """Whether the game's address and ours mean the same thing."""
        a, b = (self.normal(v) if isinstance(v, int) else v for v in (x, y))
        return a == b or isinstance(b, Ours) and b.same(a)

    # -- comparison
    def entries(self):
        """{address: arguments of each call} of the game's functions the run entered, whoever called them; None when
        there were too many to keep. Library functions and those of this unit, which clang may inline, are left out."""
        p = ctypes.POINTER(ctypes.c_uint32)()
        n = self.e.entries(ctypes.byref(p))
        if n > MAX_ENTRIES:
            return None
        out = {}
        for i in range(n):
            at = p[17 * i]
            if at not in self.leave_out:
                out.setdefault(at, []).append(self.arguments(self.sigs.get(at), p, 17 * i + 1))
        return out

    def arguments(self, sig, p, at):
        """What a logged call was given, as far as its declaration tells."""
        if not sig or '...' in sig['type'] or self.ret_kind(sig)[0] == 'sret':
            return []
        args, xi, fi = [], 0, 0
        for t in (['void*'] if sig['cls'] and not sig['static'] else []) + list(sig['params']):
            full = self.cxx.resolve(t, sig['cls'])
            size = 4 if full.endswith(('*', '&', ')')) else self.cxx.size(full)
            if full in ('float', 'double'):
                if fi == 8:
                    break
                args.append(('f', struct.unpack('<f', struct.pack('<I', p[at + 8 + fi]))[0]))
                fi += 1
            elif xi == 8 or size not in (1, 2, 4):
                break
            else:
                args.append(p[at + xi] & (1 << 8 * size) - 1)
                xi += 1
        return args

    def missing_call(self, a, b):
        """A call the game made and ours didn't, or made with other arguments. Extra ones of ours are fine: the game's
        compiler had inlined those."""
        if a.calls is None or b.calls is None:
            return None
        for at, calls in a.calls.items():
            left, pure = list(b.calls.get(at, [])), self.pure(at)
            for args in calls:
                k = next((k for k, other in enumerate(left) if all(self.same_address(p, q) if isinstance(p, int) and isinstance(q, int)
                                                                   else alike(p, q) < 2 for p, q in zip(args, other))), None)
                if k is not None:
                    if not pure:        # nobody can notice the order of calls that change nothing, or how many there are
                        del left[:k + 1]
                else:
                    return f'ours lacks the call {self.g.name(at)}({", ".join(map(brief, args))})'
        return None

    def differ_calls(self, a, b):
        for i, (x, y) in enumerate(zip(a.trace, b.trace)):
            if len(x) != len(y) or any(not (isinstance(p, int) and not isinstance(q, tuple) and self.same_address(p, q)) and
                                       alike(p, q) == 2 for p, q in zip(x, y)):
                return f'call {i}: game {short(x)}, ours {short(y)}'
        return None

    def differ_loose(self, a, b):
        """The same for the calls of pure functions, whose order between two others doesn't count: (what differs or None, near, the
        calls without a partner)."""
        near, alone = False, ([], [])
        for mine, others, missing, turned in (a.loose, b.loose, alone[0], False), (b.loose, a.loose, alone[1], True):
            there = {(y[0], key(y[2])) for y in others}
            for k, x in {(y[0], key(y[2])): y for y in mine}.items():      # how often it was asked the same doesn't count: nobody can notice it
                how = 0 if k in there else min((self.call_alike(*((y[2], x[2]) if turned else (x[2], y[2])))
                                                           for y in others if y[0] == x[0] and y[2][0] == x[2][0]), default=2)
                near = near or how == 1
                if how == 2:
                    missing.append(x)
        if any(alone):
            what = [short(x[0][2]) if x else 'nothing more' for x in alone]
            return f'a call of a pure function: game {what[0]}, ours {what[1]}', near, alone[0] + alone[1]
        return None, near, []

    def differ(self, sig, a, b):
        """(what differs or None, whether floats differ in their rounding)"""
        kind, near = self.ret_kind(sig), False
        for i, (x, y) in enumerate(zip(a.trace, b.trace)):
            how = 2 if len(x) != len(y) else max(
                0 if isinstance(p, int) and not isinstance(q, tuple) and self.same_address(p, q) else alike(p, q)
                for p, q in zip(x, y))
            near = near or how == 1
            if how == 2:
                return f'call {i}: game {short(x)}, ours {short(y)}', near
        if len(a.trace) != len(b.trace):
            longer = a.trace if len(a.trace) > len(b.trace) else b.trace
            return (f'{"game" if longer is a.trace else "ours"} also calls '
                    f'{short(longer[min(len(a.trace), len(b.trace))])}'), near
        d, how, _ = self.differ_loose(a, b)
        near = near or how
        if d:
            return d, near
        if kind[0] in ('float', 'double'):
            how = alike(('f', a.f), ('f', b.f))
            near = near or how == 1
            if how == 2:
                return f'returned {a.f} / {b.f}', near
        elif kind[0] == 'int':
            for i in range((kind[1] + 3) // 4):
                n = min(4, kind[1] - 4 * i)
                m = (1 << 8 * n) - 1
                if a.r[i] & m != b.r[i] & m:
                    if close(a.r[i], b.r[i]) and self.cxx.resolve(sig['ret'], sig['cls']) not in SCALARS:
                        near = True
                    else:
                        return f'returned r{3 + i} {a.r[i] & m:#x} / {b.r[i] & m:#x}', near
        elif kind[0] == 'ptr' and not self.same_address(a.r[0], b.r[0]):
            return f'returned pointer {self.normal(a.r[0])} / {self.normal(b.r[0])}', near
        if a.io != b.io:
            if len(a.io) != len(b.io):
                return f'{len(a.io) // 3} / {len(b.io) // 3} writes to hardware', near
            for i in range(0, len(a.io), 3):
                p, q = a.io[i:i + 3], b.io[i:i + 3]
                if p != q:
                    if p[:2] == q[:2] and p[1] == 4 and (close(p[2], q[2]) or {p[2], q[2]} == ZEROS):
                        near = True
                    else:
                        return f'hardware write {i // 3}: game {short(p)}, ours {short(q)}', near
        for at in sorted(set(a.mem) | set(b.mem)):
            was = (a.mem.get(at) or b.mem.get(at))[0]
            p, q = a.mem.get(at, (0, was))[1], b.mem.get(at, (0, was))[1]
            if p == q or self.same_address(p, q):
                continue
            if close(p, q) or {p, q} == ZEROS:
                if {p, q} == ZEROS or isnan(p) or self.may_be_float(at):
                    near = True
                else:
                    self.whole.append((at, p ^ q, f'memory {self.where(at)} game {p:#x}, ours {q:#x} (not a float)'))
                continue
            return f'memory {self.where(at)} game {p:#x}, ours {q:#x}', near
        return (None if self.mocked else self.missing_call(a, b)), near

    def may_be_float(self, at):
        """Whether the word at an address can be a float: not where the type of what lies there says something else."""
        sure = False
        for full, all_ in [*self.world.objects.items(), *((self.cxx.resolve(t), [a]) for a, t in self.globals if a <= at)]:
            size = self.cxx.size(full) or 0
            for o in all_:
                if o <= at < o + size:
                    kinds = self.kinds_at.get(full)
                    if kinds is None:
                        kinds = self.kinds_at[full] = {}
                        for off, t, bits, name, own in self.cxx.flat(full):
                            t = 'pointer' if t == 'vptr' else self.cxx.resolve(t, own)
                            known = t.endswith('*') or '(*' in t or t == 'pointer' or bits or t in self.cxx.enums or \
                                t in SCALARS and SCALARS[t] <= 4 and t not in ('unsigned char', 'char', 'float') and \
                                not (SCALARS[t] == 4 and re.match(r'x[0-9a-f]+_?$', name or 'x0'))     # a type nobody knows yet
                            kinds[off & ~3] = kinds.get(off & ~3, True) and bool(known)
                    if not kinds.get((at - o) & ~3, False):
                        return True         # one object may be known by two types
                    sure = True
        return not sure

    def spots(self, sig, a, b):
        """Everything two runs differ in: addresses, 'return', 'hardware', ('call', number); 'path' when they called
        other functions, so that anything may differ."""
        if a.err or b.err:
            return {'path'} if a.err != b.err else set()
        out = set()
        if len(a.trace) != len(b.trace) or any(x[0] != y[0] or len(x) != len(y) for x, y in zip(a.trace, b.trace)):
            out.add('path')
        for i, (x, y) in enumerate(zip(a.trace, b.trace)):
            for j, (p, q) in enumerate(zip(x, y)):
                if not (isinstance(p, int) and not isinstance(q, tuple) and self.same_address(p, q)):
                    out.update(('call', i, j, *k) for k in parts(p, q))
        for here, _, args in self.differ_loose(a, b)[2]:
            out.add(('call', 1 << 20 if here is None else here, args[0]))
        kind = self.ret_kind(sig)
        if kind[0] in ('float', 'double') and alike(('f', a.f), ('f', b.f)) == 2 or \
                kind[0] == 'int' and any((a.r[i] ^ b.r[i]) & (1 << 8 * min(4, kind[1] - 4 * i)) - 1 for i in range((kind[1] + 3) // 4)) or \
                kind[0] == 'ptr' and not self.same_address(a.r[0], b.r[0]):
            out.add('return')
        if a.io != b.io:
            out.add('hardware')
        for at in set(a.mem) | set(b.mem):
            was = (a.mem.get(at) or b.mem.get(at))[0]
            p, q = a.mem.get(at, (0, was))[1], b.mem.get(at, (0, was))[1]
            if p != q and not self.same_address(p, q) and not close(p, q) and {p, q} != {0, 0x80000000}:
                out.add(at)
        if not self.mocked:
            for at in set(a.calls or ()) | set(b.calls or ()):
                if len((a.calls or {}).get(at, ())) != len((b.calls or {}).get(at, ())):
                    out.add(('path', at))
        return out

    def where(self, at):
        for full, all_ in self.world.objects.items():
            size = self.cxx.size(full) or 0x400
            for o in all_:
                if o <= at < o + size:
                    return f'{full}+{at - o:#x}'
        best = max((a for a, _ in self.globals if a <= at), default=0)
        return f'{at:#x}' + (f' ({self.g.name(best)}+{at - best:#x})' if best and at - best < 0x4000 else '')

    def unsettled(self, theirs, regs, seed, sig, a, ours=None):
        """Does the game's function disagree with itself once the stack and the registers hold something else at the start?
        Then it reads what it never set (a table's copy past its end, a local, a register), and a run says nothing."""
        found, spots = False, set()
        for junk in (1, 2, 3):
            b = self.run(theirs, regs, seed, junk)
            if a.err != b.err or not a.err and self.differ(sig, a, b)[0]:
                found = True
                spots |= self.spots(sig, a, b)
        if found and ours and not a.err and not ours.err and 'path' not in spots and not any(x[0] == 'path' for x in spots if isinstance(x, tuple)):
            # the game is sure of the rest, so ours must agree there
            more = {x for x in self.spots(sig, a, ours) - spots if not isinstance(x, tuple) or x[0] == 'call'}
            if 'path' in more:      # the leftovers sent ours another way: only what came before that says something
                first = min((x[1] for x in spots if isinstance(x, tuple)), default=0)
                more = {x for x in more if isinstance(x, tuple) and x[1] < first}
            if more:
                self.hidden.append((seed, sorted(more, key=str)))
        return found

    def settled(self, theirs, regs, seed, a, words):
        """Of the words in `whole` those that the game doesn't fill with leftovers itself, in the bytes that differ."""
        loose = dict.fromkeys((at for at, _, _ in words), 0)
        for junk in (1, 2, 3):
            b = self.run(theirs, regs, seed, junk)
            for at in loose if not b.err else ():
                was = (a.mem.get(at) or b.mem.get(at) or (0, 0))[0]
                loose[at] |= a.mem.get(at, (0, was))[1] ^ b.mem.get(at, (0, was))[1]
        return [x for x in words if any(x[1] >> i & 0xFF and not loose[x[0]] >> i & 0xFF for i in (0, 8, 16, 24))]

    def compare(self, theirs, sig, size, ours, runs, seconds, mocked):
        """(verdict, detail, coverage, rounding): verdict True, False, or None when too few runs finished."""
        self.mode(mocked)
        self.here = self.constants([theirs])
        e = self.e
        e.cover(theirs, theirs + size, 1)
        good, nears, odds, lone, errs, t0, k = 0, 0, 0, 0, {}, time.time(), 0
        self.hidden, self.whole = [], []
        verdict, built, cut_ = None, self.building, 0
        for k in range(runs):
            if time.time() - t0 - (self.building - built) > seconds and k > 20:
                break
            r = random.Random(f'{theirs:x}:{k}')
            r.ties = TIES[k % 6]
            try:
                regs = self.start(sig, r, k % WORLDS)
            except MemoryError:
                e.restore(0)
                continue
            e.mark()
            had = good
            self.model = None
            a = self.run(theirs, regs, f'{theirs:x}:{k}')
            self.model = a
            b = self.run(ours, regs, f'{theirs:x}:{k}')
            if (a.err == STATUS[4]) != (b.err == STATUS[4]) and self.steps < 10 * STEPS:     # one was only a little slower?
                old, self.steps = self.steps, 15 * STEPS
                self.model = None
                a = self.run(theirs, regs, f'{theirs:x}:{k}')
                self.model = a
                b = self.run(ours, regs, f'{theirs:x}:{k}')
                self.steps = old
            d, before = None, good
            if a.err == b.err == 'too many calls' and mocked:       # never returns? Then what it calls says something too
                d = self.differ_calls(a, b)
                good, cut_ = good + 1, cut_ + 1
            elif a.err and b.err:
                errs[a.err] = errs.get(a.err, 0) + 1
            elif a.err or b.err:
                if any(s in (a.err or b.err) for s in ('stand-in', 'many calls')):
                    errs[a.err or b.err] = errs.get(a.err or b.err, 0) + 1
                else:
                    d = f'game {a.err or "ok"}, ours {b.err or "ok"}'
                    if a.err == STATUS[4] and not b.err and good:   # a made-up count of billions, a loop that clang shortened
                        errs[a.err] = errs.get(a.err, 0) + 1
                        if errs[a.err] <= runs // 20:
                            d = None
                    if a.err and a.err.startswith('bad address') and lone < runs // 100:
                        lone, d = lone + 1, None    # clang leaves out reads whose result isn't used
            else:
                good, seen = good + 1, len(self.whole)
                d, near = self.differ(sig, a, b)
                if not d and len(self.whole) > seen:
                    self.whole[seen:] = self.settled(theirs, regs, f'{theirs:x}:{k}', a, self.whole[seen:])
                    near = near or len(self.whole) > seen
                nears += near
            if d and a.coded and b.coded:       # wrote over the game's code, so what ran after that means nothing
                errs['wrote over the code'] = errs.get('wrote over the code', 0) + 1
                good -= not (a.err or b.err)
                d = None
            if d and self.unsettled(theirs, regs, f'{theirs:x}:{k}', sig, a, b):
                if len(self.hidden) == 1 and isinstance(self.hidden[0][1][0], int):
                    self.hidden[0] = self.hidden[0][0], ['memory ' + self.where(self.hidden[0][1][0])]
                if len(self.hidden) == 3:       # three times something the game is sure of
                    e.restore(0)
                    return False, f'run {self.hidden[0][0].split(":")[1]}: {self.hidden[0][1][0]} (the run also depends on leftovers, but not there)', 0, 0
                errs['depends on leftovers'] = errs.get('depends on leftovers', 0) + 1
                good = before
                d = None
            odd = self.world.odd
            e.restore(0)
            if d and odd:
                odds += 1               # not a mistake, but no agreement either
                good -= not (a.err or b.err)
                d = None
            if good <= had and not d:     # left out, so what it reached doesn't count
                e.unmark()
            if d:
                return False, f'run {k}: {d}', 0, 0
        cover = 4 * e.covered(None) / max(size, 4)
        if good >= max(8, (k + 1) // 8):
            verdict = True
        same = {}
        for _, _, x in self.whole:
            same.setdefault(x.split(' game ')[0], []).append(x)
        same = max(same.values(), key=len, default=())
        if len(same) >= 3 and len(same) > good // 20:   # here and there: made-up pointers into another object
            return False, same[0], 0, 0
        why = f'{good} runs, {cover:.0%} reached'
        if nears:
            why += f', {nears} with floats rounded differently'
        if cut_:
            why += f', {cut_} compared over their first 400 calls'
        if odds:
            why += f', {odds} differ with a value outside its enum'
        if lone:
            why += f', {lone} where only the game failed (an unused read?)'
        if errs:
            x = max(errs, key=errs.get)
            why += f', {sum(errs.values())} failed alike ({re.sub(r" 0x[0-9a-f]+", "", x)})'
        if self.hidden:
            why += f', {len(self.hidden)} of them differ elsewhere too: run {self.hidden[0][0].split(":")[1]}: {self.hidden[0][1][0]}'
        return verdict, why, cover, nears


class Regs:
    """Where a call's arguments go: r3-r10, f1-f8, then the stack."""

    def __init__(self):
        self.r, self.f, self.stack, self.sret = [], [], [], 0

    def word(self, v):
        (self.r if len(self.r) < 8 else self.stack).append(v)

    def pair(self, v):
        if len(self.r) % 2:
            self.r.append(None)
        if len(self.r) >= 8:
            self.stack += [0] * (len(self.stack) % 2)
        for x in (v >> 32, v):
            self.word(x)

    def float(self, v, double):
        if len(self.f) < 8:
            self.f.append(v)
        elif double:
            self.stack += [0] * (len(self.stack) % 2) + list(struct.unpack('>2I', struct.pack('>d', v)))
        else:
            self.stack.append(struct.unpack('>I', struct.pack('>f', v))[0])


class Out:
    pass


def short(call):
    s = ' '.join(f'{x:#x}' if isinstance(x, int) else str(x) for x in call)
    return s if len(s) < 160 else s[:157] + '...'
