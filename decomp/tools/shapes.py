"""How to build data whose fields must agree with each other (lists, counted arrays, handles...).

After an object is filled with made-up values, the builder registered for its class puts it in order. Builders get the
World, the class's full name, the address and the nesting depth:
  w.r                         the random source: use nothing else, so both versions get the same world
  w.field(cls, 'mName')       a field's offset
  w.alloc(size)               room for more data;  w.fill(type, address, depth + 1)  made-up values for a type
  w.put(address, '>If', ...)  write numbers (big-endian)
Add one here when functions come out "untested" or fail alike because of such data.
"""
import functools
import struct

SHAPES = {}


@functools.lru_cache(None)
def template(cls):
    """A class's own name: no scope, no arguments."""
    return cls.split('<')[0].split('::')[-1]


def shape(*names):
    def add(fn):
        for n in names:
            SHAPES[n] = fn
        return fn
    return add


@shape('ActorList')
def actor_list(w, cls, at, depth):
    """A ring of actors between the list's own two ends."""
    head, tail = at + w.field(cls, 'mHead'), at + w.field(cls, 'mTail')
    nxt, prev = w.field('Actor', 'mNext'), w.field('Actor', 'mPrev')
    chain = [head]
    for _ in range(w.r.randrange(4)):
        a = w.alloc(w.cxx.size('Actor'))
        w.fill('Actor', a, depth + 1)
        chain.append(a)
    chain.append(tail)
    for a, b in zip(chain, chain[1:]):
        w.put(a + nxt, '>I', b)
        w.put(b + prev, '>I', a)
    w.put(head + prev, '>I', 0)
    w.put(tail + nxt, '>I', 0)


def prim_corners(w, cls, at, count):
    """A Prim with room for that many corners in both buffers, for functions that go through all of them. Not a shape by itself: it is large,
    and the number is the effect's own. A unit's .py uses it: from shapes import prim_corners."""
    places = [w.r.uniform(-1000, 1000) for _ in range(64)]
    for k in range(2):
        points, vertices = w.alloc(16 * count), w.alloc(12 * count)
        w.put(points, f'>{4 * count}f', *(places[i * 7 % 64] + i for i in range(4 * count)))
        alphas = [w.r.choice((0, 0x80, w.r.randrange(256))) for _ in range(61)]
        w.put(vertices, f'>{12 * count}s', b''.join(
            struct.pack('>BBBBHHhH', 0x60, 0x60, 0x60, alphas[i // 4 % 61], 0, 0x1000, 0x1000, 0xFFF) for i in range(count)))
        w.put(at + w.field(cls, 'mPoints') + 4 * k, '>I', points)
        w.put(at + w.field(cls, 'mVertices') + 4 * k, '>I', vertices)
    w.put(at + w.field(cls, 'mBuffer'), '>i', w.r.randrange(2))
