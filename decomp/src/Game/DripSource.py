"""Both prims with room for all drops, and places for the drops of the frame, for the test runs."""
from shapes import prim_corners


@shape('DripSource')
def drip_source(w, cls, at, depth):
    for name in ('mLight', 'mShade'):
        prim = w.alloc(w.cxx.size('Prim'))
        w.fill('Prim', prim, depth + 1)
        w.put(prim + w.field('Prim', 'mBuffer'), '>i', w.r.randrange(2))
        prim_corners(w, 'Prim', prim, 64)       # a sprite is larger than a vertex, 32 of them fit
        w.put(at + w.field(cls, name), '>I', prim)
    places = w.alloc(16 * 32)
    w.put(places, '>128f', *(w.r.uniform(-1000, 1000) for _ in range(128)))
    w.put(at + w.field(cls, 'mDrips'), '>32I', *(places + 16 * i for i in range(32)))
    w.put(at + w.field(cls, 'mDripCount'), '>i', w.r.randrange(32))
    w.put(at + w.field(cls, 'mBoxCount'), '>i', w.r.randrange(5))
