"""A Waterfall with as many drops as its counts say, and prims with room for all of them, for the test runs."""
from shapes import prim_corners

PIECES, MOST = 16, 6


@shape('Prim')
def prim(w, cls, at, depth):
    prim_corners(w, cls, at, 2 * PIECES * MOST)         # a PrimSprite is larger than a corner


@shape('Waterfall')
def waterfall(w, cls, at, depth):
    drops = w.r.randrange(MOST + 1)
    count = PIECES * MOST
    w.put(at + w.field(cls, 'mPieces'), '>i', PIECES)
    w.put(at + w.field(cls, 'mInPiece'), '>i', drops)
    for name, numbers in (('mWays', 4), ('mSpeeds', 1), ('mSizes', 1)):
        array = w.alloc(4 * numbers * count)
        w.put(array, f'>{numbers * count}f', *(w.r.uniform(0, 300) for _ in range(numbers * count)))
        w.put(at + w.field(cls, name), '>I', array)
