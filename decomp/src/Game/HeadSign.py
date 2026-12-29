"""A sign's programs: a header that fits them, and a start that names one of them, for the test runs."""


@shape('SignKind')
def sign_kind(w, cls, at, depth):
    count = w.r.randint(1, 5)
    size = 3 + 2 * count
    programs = w.alloc(size + 64)
    w.put(programs, '>HB', size + 64, count)
    for i in range(count):
        w.put(programs + 3 + 2 * i, '>Bb', 0, size + w.r.randrange(64))
    start = w.alloc(0x24)
    w.fill('SignStart', start, depth + 1)
    w.put(start + w.field('SignStart', 'mProgram'), '>h', w.r.randrange(count))
    w.put(at + w.field(cls, 'mStart'), '>I', start)
    w.put(at + w.field(cls, 'mPrograms'), '>I', programs)
