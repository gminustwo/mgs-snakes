"""A guard who looks for Snake, and a Snake with as many parts as there are bits for them, for the test runs."""

SNAKE = 0x80580A90      # lbl_80580A90, where he is: fn_7F133830 compares the address
PARTS = 32


@shape('WatcherWork')
def watcher_work(w, cls, at, depth):
    seen = at + w.field(cls, 'mSnake')
    if w.r.random() < 0.8:
        w.put(seen + w.field('WatcherThing', 'mAt'), '>I', SNAKE)
    w.put(seen + w.field('WatcherThing', 'mSeen'), '>h', w.r.randrange(4))


@shape('Body')
def body(w, cls, at, depth):
    part = w.cxx.size('ObjectPart')
    thing = w.alloc(w.field('Object', 'mParts') + part * PARTS)
    w.fill('Object', thing, depth + 1)
    for i in range(1, PARTS):
        w.fill('Matrix', thing + w.field('Object', 'mParts') + part * i + w.field('ObjectPart', 'mMatrix'), depth + 1)
    w.put(at + w.field(cls, 'mObject'), '>I', thing)
