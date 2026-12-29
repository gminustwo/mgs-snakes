"""A LineCloud as LineCloudInit leaves it: a few lines in one block, and a prim with room for all of their points, for the test runs."""
from shapes import prim_corners

LINES = 12                                      # kLinePoints = 5 points each: one or two pieces of 64


@shape('Prim')
def prim(w, cls, at, depth):
    prim_corners(w, cls, at, 64 + 5 * LINES)    # every line may need all of its points; room to spare


@shape('LineCloud')
def cloud(w, cls, at, depth):
    count = w.r.randrange(1, LINES + 1)
    size = count * 0x68                         # CloudLine
    lines = w.alloc(size)
    for i in range(count):
        line, life = lines + i * 0x68, w.r.randrange(2, 90)
        w.put(line, '>B', w.r.choice((0, 1, 1)))
        w.put(line + 4, '>8f', *(w.r.uniform(-20, 20) for _ in range(8)))       # mSpeed, mPush
        w.put(line + 0x24, '>4B', *(w.r.randrange(256) for _ in range(4)))
        w.put(line + 0x28, '>iiif', w.r.randrange(4), w.r.randrange(3), life, w.r.uniform(0, life))     # mCount, mNewest, mLife, mAge
        w.put(line + 0x38, '>12f', *(w.r.uniform(-1000, 1000) for _ in range(12)))
    w.put(at + w.field(cls, 'mCount'), '>H', count)
    w.put(at + w.field(cls, 'mPieces'), '>I', (count * 5 + 63) // 64)
    w.put(at + w.field(cls, 'mLines'), '>I', lines)
    w.put(at + w.field(cls, 'mSize'), '>i', size)
    w.put(at + w.field(cls, 'mStep'), '>f', w.r.choice((0.5, 1.0, 1.0, 2.0)))
