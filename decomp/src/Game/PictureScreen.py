"""Pictures as Game/Picture.c makes them: of a kind there is, an order below 6, a texture with a size, and chains that end."""


@shape('MantisPicture')
def picture(w, cls, at, depth):
    def put(name, form, *values):
        w.put(at + w.field(cls, name), form, *values)

    kind = w.r.randrange(10)
    put('mKind', '>B', kind)
    put('x15_', '>B', w.r.randrange(8))
    put('mOrder', '>B', w.r.randrange(6))
    put('mWhole', '>4i', 0, 0, 16 * w.r.choice((8, 64, 200)), 16 * w.r.choice((8, 64, 200)))
    if kind == 3:
        count = w.r.randrange(4)
        points = w.alloc(w.cxx.size('PicturePoint') * 4)
        for i in range(count):
            w.fill('PicturePoint', points + w.cxx.size('PicturePoint') * i, depth + 1)
        put('mLines', '>i', count)
        w.put(at + w.field(cls, 'mLines') + 8, '>I', points)
    if kind == 7:
        w.put(at + w.field(cls, 'mTurned') + w.field('PictureTurned', 'mAngle'), '>f', w.r.uniform(-10, 10))
    for name in ('mNext', 'mChild'):
        other = 0
        if depth < 3 and w.r.randrange(3):
            other = w.alloc(w.cxx.size(cls))
            w.fill(cls, other, depth + 1)
        put(name, '>I', other)
