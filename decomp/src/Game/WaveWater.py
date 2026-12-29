"""A tile of water whose surface has all its points, and with whole tiles (or none) around it."""


@shape('WaveTile')
def wave_tile(w, cls, at, depth):
    size = w.cxx.size(cls)
    heights, room = w.field(cls, 'mHeights'), 15 * 15 * 2 + 15 * 2        # the speeds and the edges follow

    def waves(tile):
        w.put(tile + heights, f'>{room}f', *(w.r.uniform(-50, 50) for _ in range(room)))

    waves(at)
    surface = w.alloc(w.cxx.size('Surface'))
    w.fill('Surface', surface, depth + 1)
    w.put(at + w.field(cls, 'mSurface'), '>I', surface)
    w.put(surface + w.field('Surface', 'mSet'), '>I', w.r.randrange(2))
    for i in range(2):
        w.put(surface + w.field('Surface', 'mPoints') + 4 * i, '>I', w.alloc(w.cxx.size('SurfacePoint') * 16 * 16))
    for name in ('mLeft', 'mRight', 'mAbove', 'mBelow', 'mAboveLeft', 'mAboveRight', 'mBelowLeft', 'mBelowRight'):
        other = 0
        if w.r.randrange(2):
            other = w.alloc(size)
            waves(other)
        w.put(at + w.field(cls, name), '>I', other)
