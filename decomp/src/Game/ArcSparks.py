"""Prims with room for all the ribbons and glows of an ArcSparks, for the test runs."""
from shapes import prim_corners


@shape('Prim')
def prim(w, cls, at, depth):
    prim_corners(w, cls, at, 11 * 64)          # strips, points of one
