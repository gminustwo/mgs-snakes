"""A prim with room for the four sprites of a LeakCloud, for the test runs."""
from shapes import prim_corners


@shape('Prim')
def prim(w, cls, at, depth):
    prim_corners(w, cls, at, 8)         # a PrimSprite is larger than a corner
