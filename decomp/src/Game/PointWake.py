"""Prims with room for all of a PointWake, for the test runs."""
from shapes import prim_corners


@shape('Prim')
def prim(w, cls, at, depth):
    prim_corners(w, cls, at, 4 * 4 * 16 * 4)       # portions, pieces, waves, corners
