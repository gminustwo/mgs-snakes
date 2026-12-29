"""Hangings with their arrays as long as mCount says and things of each kind, for the test runs."""


@shape('Hangings')
def hangings(w, cls, at, depth):
    count = w.r.randrange(1, 5)
    things = w.cxx.size('Hanging')
    arrays = {'mObjects': 4 * count, 'mThings': things * count, 'mNumbers': 4 * count, 'mTimers': 8 * count, 'mIsAlwaysShown': count}
    made = {name: w.alloc(size) for name, size in arrays.items()}
    for name, a in made.items():
        w.put(at + w.field(cls, name), '>I', a)
    for i in range(count):
        thing = made['mThings'] + things * i
        kind = w.r.choice((1, 2, 3, 4, 15, 19))
        w.fill({1: 'HangSwing', 2: 'HangBetween', 3: 'HangLater', 4: 'HangLag', 15: 'HangFall', 19: 'HangLater'}[kind], thing, depth + 1)
        thingObject = w.alloc(w.cxx.size('Object'))
        w.fill('Object', thingObject, depth + 1)
        w.put(made['mObjects'] + 4 * i, '>I', thingObject)
        w.put(made['mNumbers'] + 4 * i, '>I', w.r.choice((0, kind << 24 | i, kind << 24 | i)))
        w.put(made['mTimers'] + 8 * i, '>I', w.r.randrange(2))
        w.put(made['mTimers'] + 8 * i + 4, '>i', w.r.choice((-1, 0, 1, 16)))
        w.put(made['mIsAlwaysShown'] + i, '>B', w.r.randrange(2))
    w.put(at + w.field(cls, 'mNext'), '>I', w.r.randrange(count))
    w.put(at + w.field(cls, 'mCount'), '>I', count)
