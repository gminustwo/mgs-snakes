"""A StreamSound whose ring, queue and list of requests agree with each other, for the test runs. The requests belong to a file of the driver,
which has room in its own queue for what it is told."""

RING, ROOM = 0x400, 16
WANTED, STOP = 1, 3


@shape('StreamSound')
def stream_sound(w, cls, at, depth):
    r = w.r
    file = w.alloc(w.cxx.size('StreamFile'))
    w.fill('StreamFile', file, 3)

    def request(state):
        a = w.alloc(w.cxx.size('StreamRequest'))
        w.fill('StreamRequest', a, 3)
        for name, kind, value in (('mTo', '>I', w.alloc(RING)), ('mSize', '>I', r.choice((0x20, 0x100, 0x200, RING))), ('mState', '>B', state),
                                  ('mFile', '>I', file), ('mSide', '>b', r.randrange(2)), ('mNext', '>I', 0)):
            w.put(a + w.field('StreamRequest', name), kind, value)
        return a

    # the queue inside has an mFirst, an mSize and an mUsed of its own, which w.field would find: these three by their neighbors
    beside = {'mFirst': ('mLast', -4), 'mSize': ('mStop', 4), 'mUsed': ('mRead', -4)}

    def put(name, value):
        near, off = beside.get(name, (name, 0))
        w.put(at + w.field(cls, near) + off, '>I', value)

    def queue(where, messages, first, used):
        w.put(where, '>8I', 0, 0, 0, 0, messages, ROOM, first, used)

    ring = w.alloc(RING)
    w.put(ring, f'>{RING}s', (bytes(r.randrange(256) for _ in range(61)) * 17)[:RING])
    put('mSize', RING)
    put('mMemory', ring)
    put('mRead', ring + r.randrange(0, RING, 0x20))
    put('mUsed', r.randrange(0, RING + 1, 0x20))
    waiting = [request(WANTED) for _ in range(r.randrange(4))]
    for a, b in zip(waiting, waiting[1:]):
        w.put(a + w.field('StreamRequest', 'mNext'), '>I', b)
    put('mFirst', waiting[0] if waiting else 0)
    put('mLast', waiting[-1] if waiting else 0)
    new = [request(r.choice((WANTED, WANTED, 2, STOP))) for _ in range(r.randrange(4))]
    first = r.randrange(ROOM)
    messages = at + w.field(cls, 'mMessages')
    queue(at + w.field(cls, 'mQueue'), messages, first, len(new))
    for i, a in enumerate(new):
        w.put(messages + 4 * ((first + i) % ROOM), '>I', a)
    queue(w.b.g.find('gStreamFileQueue'), w.alloc(4 * ROOM), r.randrange(ROOM), 0)
