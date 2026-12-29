def rows(w, cls, at, size):
    """The planes as NewWavePicture makes them (brightness, then two colors of half the size), only smaller than a photo; a picture and
    a table of one run have the same size."""
    wide, high = (32, 64)[w.turn % 2], (32, 48)[w.turn // 2 % 2]
    sizes = [(wide, high), (wide // 2, high // 2), (wide // 2, high // 2)]
    planes = w.alloc(12)
    for i, (x, y) in enumerate(sizes):
        points, lines = w.alloc((x * y + x) * size), w.alloc(4 * (y + 1))
        w.put(points, f'>{x * y}' + 'hf'[size == 4], *(w.r.randrange(-300, 300) for _ in range(x * y)))
        w.put(lines, f'>{y + 1}I', *(points + x * size * k for k in range(y + 1)))
        w.put(planes + 4 * i, '>I', lines)
        w.put(at + w.field(cls, 'mWidth') + 4 * i, '>i', x)
        w.put(at + w.field(cls, 'mHeight') + 4 * i, '>i', y)
        w.put(at + w.field(cls, 'mLevels') + 4 * i, '>i', 3 if w.turn % 3 else 2)
    w.put(at + w.field(cls, 'mPlanes'), '>i', 3)
    w.put(at + w.field(cls, 'mRows'), '>I', planes)


@shape('WavePicture')
def wave_picture(w, cls, at, depth):
    rows(w, cls, at, 2)


@shape('WaveTable')
def wave_table(w, cls, at, depth):
    rows(w, cls, at, 4)
