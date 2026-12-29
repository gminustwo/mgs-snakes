"""Both prims with room for all corners, for the test runs."""
from shapes import prim_corners


@shape('FoamPatches')
def foam_patches(w, cls, at, depth):
    for name in ('mLight', 'mShade'):
        prim = w.alloc(w.cxx.size('Prim'))
        w.fill('Prim', prim, depth + 1)
        w.put(prim + w.field('Prim', 'mBuffer'), '>i', w.r.randrange(2))
        prim_corners(w, 'Prim', prim, 64)
        w.put(at + w.field(cls, name), '>I', prim)
    w.put(at + w.field(cls, 'mNext'), '>i', w.r.randrange(16))
    w.put(at + w.field(cls, 'mCount'), '>H', w.r.randrange(4))
