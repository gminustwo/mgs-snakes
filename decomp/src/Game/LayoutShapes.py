"""A layout whose shapes are there, and a list of states that names only those and their points, for the test runs."""

SHAPES_THERE, POINTS = 6, 4


@shape('LayoutData')
def layout_data(w, cls, at, depth):
    size = w.cxx.size('LayoutShape')
    first = w.alloc(size * SHAPES_THERE)
    for i in range(SHAPES_THERE):
        w.fill('LayoutShape', first + size * i, depth + 1)
        w.put(first + size * i + w.field('LayoutShape', 'mPointCount'), '>i', POINTS)
    w.put(at + w.field(cls, 'mShapes'), '>I', first)
    w.put(at + w.field(cls, 'mShapeCount'), '>i', SHAPES_THERE)
    w.put(at + w.field(cls, 'mSetCount'), '>i', w.r.randrange(17))


def half(r):
    """a number of 16 bits, not too large"""
    return r.randrange(2) << 15 | r.randrange(8, 23) << 10 | r.randrange(1024)


def command(r):
    kind = r.randrange(1, 15)
    if kind in (3, 4):                          # places, colors
        start = r.randrange(POINTS)
        count = r.randrange(POINTS - start + 1)
        return [kind << 28 | count << 8 | start] + [half(r) << 16 | half(r) if kind == 3 else r.getrandbits(32) for _ in range(count)]
    if kind in (5, 6, 7, 10):                   # a pair
        return [kind << 28, half(r) << 16 | half(r)]
    if kind in (11, 12):                        # a number
        return [kind << 28 | half(r)]
    if kind in (13, 14):                        # two fractions, 12 bits each: above and below the line
        return [kind << 28 | r.randrange(4096) << 16 | r.randrange(1, 4096), r.randrange(4096) << 16 | r.randrange(1, 4096)]
    return [kind << 28 | r.getrandbits(24)]


@shape('LayoutStateList')
def layout_state_list(w, cls, at, depth):
    r = w.r
    count = r.randrange(1, 4)
    words = [count]
    for _ in range(count):
        if r.random() < 0.3:
            words += [0xFFFFFFFF, r.getrandbits(24)]            # a set of textures
            continue
        states = r.randrange(1, 4)
        words.append(r.randrange(SHAPES_THERE) << 16 | states)
        for _ in range(states):
            words.append(r.getrandbits(24))
            for _ in range(r.randrange(6)):
                words += command(r)
            words.append(0)
    words = words[:256]
    w.put(at, '>I', count)
    w.put(at + w.field(cls, 'mWords'), f'>{len(words) - 1}I', *words[1:])
