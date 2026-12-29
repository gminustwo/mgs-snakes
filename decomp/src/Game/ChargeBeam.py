"""A ChargeBeam that fades as the game's do, and a prim with room for all of its sprites, for the test runs."""
from shapes import prim_corners


@shape('Prim')
def prim(w, cls, at, depth):
    prim_corners(w, cls, at, 6 * 32 * 2)        # pieces, sprites of one; a sprite is larger than a corner


@shape('ChargeBeam')
def beam(w, cls, at, depth):
    fade = w.r.randrange(1, 121)                # ChargeBeamFade sets both to the same number, then mLeft goes down
    w.put(at + w.field(cls, 'mFade'), '>i', fade)
    w.put(at + w.field(cls, 'mLeft'), '>f', w.r.choice((0, w.r.uniform(0, fade), w.r.uniform(0, fade))))
