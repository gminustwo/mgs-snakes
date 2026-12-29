"""Prims with room for all the sprites of a PuffCloud, for the test runs."""
from shapes import prim_corners


@shape('Prim')
def prim(w, cls, at, depth):
    prim_corners(w, cls, at, 340)          # 255 sprites, a third longer than the corners it counts
