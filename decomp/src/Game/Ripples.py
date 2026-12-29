"""Prims with room for all of Ripples, for the test runs."""
from shapes import prim_corners


@shape('Prim')
def prim(w, cls, at, depth):
    prim_corners(w, cls, at, 32 * 16 * 4)          # strips, ripples, corners
