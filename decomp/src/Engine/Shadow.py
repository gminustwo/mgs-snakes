"""The lists of a Channel, for the test runs: objects, and shadows that fall on some of them."""

@shape('Channel')
def channel(w, cls, at, depth):
    size, items, count = w.cxx.size('DrawList'), w.field('DrawList', 'mItems'), w.field('DrawList', 'mCount')
    lists = w.alloc(size * 5)
    w.put(at + w.field(cls, 'mLists'), '>I', lists)
    objects = []

    def fill(which, kind, n):
        array = w.alloc(4 * n + 4)
        made = []
        for i in range(n):
            a = w.alloc(w.cxx.size(kind))
            w.fill(kind, a, depth + 1)
            w.put(array + 4 * i, '>I', a)
            made.append(a)
        w.put(lists + which * size + items, '>I', array)
        w.put(lists + which * size + count, '>i', n)
        return made

    groups = (0, 1, 2, 3)
    for a in fill(0, 'Object', 1 + w.r.randrange(4)):
        objects.append(a)
        w.put(a + w.field('Object', 'mFlags'), '>I', w.r.choice((0x1000000, 0x2000000, 0x8000000, 0xA000010, 0x9000010, 0x3000000, 0x2003000)))
        w.put(a + w.field('Object', 'mShadowGroup'), '>i', w.r.choice(groups))
        w.put(a + w.field('Object', 'mGroups'), '>I', w.r.choice((0, 0, 0xFFFFFFFF, 1)))
        w.put(a + w.field('Object', 'mNext'), '>I', 0)
    for a in fill(2, 'Shadow', 1 + w.r.randrange(3)):
        w.put(a + w.field('Shadow', 'mFlags'), '>I', w.r.choice((0, 0, 0, 0x1000)))
        w.put(a + w.field('Shadow', 'mNumber'), '>i', w.r.choice((-1, 0, 1, 2)))
        for i in range(20):
            w.put(a + w.field('Shadow', 'mGroups') + 4 * i, '>i', w.r.choice(groups) if i < 3 else 0)
        w.put(a + w.field('Shadow', 'mObject'), '>I', w.r.choice(objects))
        for i in range(20):
            w.put(a + w.field('Shadow', 'mMore') + 4 * i, '>I', w.r.choice(objects + [0]))
