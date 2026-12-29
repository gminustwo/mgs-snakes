"""An ItemWindow whose lists agree with each other and with the tables of the groups, for the test runs: as ItemWindowMakeGroups,
ItemWindowMakeList and the two functions that make one leave it."""

WEAPONS = (3, 4, 4, 2, 1, 1, 2, 1, 2, 1)                                # how many each group's table has, in the order they are shown
ITEMS = (2, 5, 1, 3, 3, 5, 1, 1, 3, 1, 3, 2, 3, 1, 3, 4)
WEAPON_KINDS = [n for n in range(22) if n != 2]                         # those that are in the tables
ITEM_KINDS = [n for n in range(43) if n not in (28, 35)]
FRAMES = 6
ROW_LEFT, ROW_RIGHT = 5, 6
NONE = {0: 4, 1: 7}                                                     # the group with "nothing": Snake always has that


@shape('ItemWindow')
def item_window(w, cls, at, depth):
    def put(name, *values):
        w.put(at + w.field(cls, name), f'>{len(values)}i', *values)
    r = w.r
    items = r.randrange(2)
    rooms = ITEMS if items else WEAPONS
    has = [[r.randrange(2) for _ in range(n)] for n in rooms]
    has[NONE[items]][0] = 1
    used = [g for g, x in enumerate(has) if any(x)]
    chosen = [r.choice([i for i, x in enumerate(g) if x] or [0]) for g in has]
    rest = [0] * (16 - len(rooms))
    put('mIsItems', items)
    put('mGroupCount', len(rooms))
    for g, x in enumerate(has):
        w.put(at + w.field(cls, 'mHas') + 64 * g, f'>{len(x)}i', *x)
    put('mGroupCounts', *(sum(x) for x in has), *rest)
    put('mChosen', *chosen, *rest)
    put('mGroupsUsed', len(used))
    put('mGroupsBelow', min(4, len(used)))
    put('mGroupsAbove', min(1, len(used) - min(4, len(used))))
    for name in ('mGroup', 'mNext', 'mGroupInHand', 'mGroupLast'):
        put(name, r.choice(used))
    put('mOrderCount', 41 if items else 21)
    kinds = ITEM_KINDS if items else WEAPON_KINDS
    hand = w.alloc(4)
    w.put(hand, '>2h', r.choice(kinds), 0)
    put('mInHand', hand)
    pad = w.alloc(w.cxx.size('Pad'))
    w.fill('Pad', pad, depth + 1)
    put('mPad', pad)
    count = r.randrange(1, len(kinds) + 1)
    row = r.sample(kinds, count)
    put('mCount', count)
    put('mAt', r.randrange(count))
    put('mList', *row, row[0])
    put('mMoved', r.randrange(FRAMES + 1))
    put('mOpened', r.randrange(9))
    put('mRowsOpened', r.randrange(-4, FRAMES + 1))
    put('mStep', -0x62 if items else 0x62)
    put('mGap', -0x1C if items else 0x1C)
    put('mStateBack', *((ROW_RIGHT, ROW_LEFT) if items else (ROW_LEFT, ROW_RIGHT)))      # and mStateOn
