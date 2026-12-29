"""Prims with room for all the bands and glows of a SceneRings, for the test runs."""
from shapes import prim_corners


@shape('Prim')
def prim(w, cls, at, depth):
    prim_corners(w, cls, at, 11 * 64)          # kAllPoints: pieces, points of one
