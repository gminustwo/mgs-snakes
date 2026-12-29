"""A SpecialMenu whose states, rows and buttons go together, for the test runs: the album in each of its states, a chosen file on the page that
is shown, and one button at a time."""

MANY = (8, 9, 9, 9, 9, 9, 10, 10, 10, 12, 14, 16, 16, 16) * 6        # those with the most to do: a photo, its title, its color, the questions, writing
STATES, PLACES, PHOTOS, FILES = 25, 75, 10, 50


@shape('SpecialMenu')
def special_menu(w, cls, at, depth):
    r = w.r
    # the structs inside have fields of the same names, which w.field would find: these by a neighbor whose name is the only one
    beside = {'mCard': ('mHasHelp', -0x136E0), 'mPad': ('mTagsMenu', -0x90), 'mQueue': ('mIsMoving', 8), 'mQueueWrite': ('mLayouts', -8),
              'mQueueRead': ('mLayouts', -4), 'mWait': ('mLayouts', 12)}

    def part(name):
        near, off = beside.get(name, (name, 0))
        return at + w.field(cls, near) + off

    def put(kind, a, name, form, *values):
        w.put(a + w.field(kind, name), form, *values)

    album, card = part('mAlbum'), part('mCard')
    put('Album', album, 'mState', '>I', r.choice((*range(STATES), *MANY)))
    put('Album', album, 'mChoice', '>i', r.choice((0, 1, 2, 3, r.randrange(9))))
    put('Album', album, 'mPlace', '>i', r.choice((0, r.randrange(PLACES))))
    put('Album', album, 'mIsBroken', f'>{PHOTOS}B', *(r.randrange(2) for _ in range(PHOTOS)))
    put('Album', album, 'mTitle', '>32B', *(r.choice(b'\0 09AZBM5') for _ in range(31)), 0)
    put('Album', album, 'mStory', '>4B', *(r.choice(b'0123') for _ in range(2)), 0, 0)
    first, row = PHOTOS * r.randrange(3), r.randrange(PHOTOS)
    put('Card', card, 'mSlot', '>b', r.randrange(2))
    put('Card', card, 'mCount', '>b', r.choice((0, first + row + 1, FILES)))
    put('Card', card, 'mChosen', '>b', first + row)
    pad = part('mPad')
    press = lambda: r.choice((0x20, 0x80, 0x1000, 0x2000, 0x4000, 0x8000))
    put('PadRepeat', pad, 'mPressed', '>I', r.choice((0, 0, press())))
    put('PadRepeat', pad, 'mRepeated', '>I', press())
    w.put(part('mIsCardGone'), '>B', r.choice((0, 0, 0, 1)))
    w.put(part('mWait'), '>i', r.choice((0, 0, 1, 90)))
    for name in 'mAlbumMenu', 'mTagsMenu':
        menu = part(name)
        put('CardMenu', menu, 'mCard', '>II', card, pad)
        put('CardMenu', menu, 'mFirst', '>i', first)
        put('CardMenu', menu, 'mRows', '>ii', PHOTOS, PHOTOS)
        put('CardMenu', menu, 'mQueue', '>III', part('mQueue'), part('mQueueWrite'), part('mQueueRead'))
        put('CardMenu', menu, 'mIsNoFiles', '>B', r.randrange(2))
    w.put(part('mQueueWrite'), '>ii', r.randrange(10), r.randrange(10))
