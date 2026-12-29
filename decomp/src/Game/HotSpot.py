"""A HotSpot with its lights in one list that is seen and one that is free, and prims with room for all of them, for the test runs."""
from shapes import prim_corners

LIGHT, IN_GROUP = 0x2C, 32


@shape('Prim')
def prim(w, cls, at, depth):
    prim_corners(w, cls, at, 2 * IN_GROUP * 2)          # groups, sprites of one; a sprite is larger than a corner


@shape('HotSpot')
def spot(w, cls, at, depth):
    groups = w.r.randrange(1, 3)
    room = groups * IN_GROUP
    seen = w.r.choice((0, 1, w.r.randrange(room), room))
    lights = w.alloc(room * LIGHT)
    for i in range(room):
        light, life = lights + i * LIGHT, w.r.randrange(5, 400)
        w.put(light, '>5f', *(w.r.uniform(-1000, 1000) for _ in range(3)), 1, w.r.uniform(1, 20))       # mPlace, mSpeed
        w.put(light + 0x18, '>iifi', w.r.randrange(256), w.r.randrange(-5, life), w.r.uniform(0, 1), life)      # mAlpha, mLeft, mFacing, mLife
        w.put(light + 0x28, '>I', 0 if i in (seen - 1, room - 1) else light + LIGHT)                    # mNext
    for name, value in (('mLights', lights), ('mFirst', lights if seen else 0), ('mFree', lights + seen * LIGHT if seen < room else 0)):
        w.put(at + w.field(cls, name), '>I', value)
    w.put(at + w.field(cls, 'mCount'), '>i', seen)
    w.put(at + w.field(cls, 'mNumber'), '>i', max(seen, 1))
    w.put(at + w.field(cls, 'mGroups'), '>hh', groups, IN_GROUP)
