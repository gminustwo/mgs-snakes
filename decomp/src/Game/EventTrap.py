"""Traps with counts and places that their tables have, and a watch that is mostly Snake's, for the test runs."""


@shape('EventTrap')
def event_trap(w, cls, at, depth):
    r = w.r
    put = lambda name, kind, *values: w.put(at + w.field(cls, name), f'>{len(values)}{kind}', *values)
    put('mMap', 'I', r.choice((0xFFFFFFFF, 0xFFFFFFFF, 0xFFFFFFFF, 0, 1)))
    put('mOptions', 'H', r.choice((0, 1, 4, 5, 8, 12, r.randrange(16))))
    conditions = 0
    for _ in range(r.randrange(1, 4)):
        conditions |= 1 << r.randrange(8)
    put('mConditions', 'H', conditions)
    put('mDirections', 'h', r.randrange(4))
    put('mDirection', 'h', *(r.choice((-1, r.randrange(4096))) for _ in range(4)))
    put('mRange', 'h', *(r.choice((0, 0x100, 0x400, 0x800)) for _ in range(3)))
    put('mHold', 'H', r.randrange(2))
    for name, most in (('mButtons', 16), ('mStances', 18), ('mItems', 40), ('mWeapons', 20)):
        put(name, 'b', r.randrange(4), *(r.choice((-1, r.randrange(4), r.randrange(most), r.randrange(most))) for _ in range(3)))


@shape('BoxWatch')
def box_watch(w, cls, at, depth):
    snake = int.from_bytes(w.b.e.get(w.b.g.find('gSnakeControl'), 4), 'big')
    if snake and w.r.random() < 0.8:
        w.put(at + w.field(cls, 'mName'), '>4s', w.b.e.get(snake + w.field('Control', 'mName'), 4))
    w.put(at + w.field(cls, 'mTrapCount'), '>H', w.r.randrange(25))
