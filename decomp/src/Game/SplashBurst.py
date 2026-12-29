"""Prims with room for all of a SplashBurst, for the test runs."""
from shapes import prim_corners


@shape('Prim')
def prim(w, cls, at, depth):
    prim_corners(w, cls, at, 512 * 2 * 4)          # splashes, squares, corners
