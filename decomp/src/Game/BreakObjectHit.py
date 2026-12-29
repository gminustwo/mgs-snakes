"""What a hit is told (void*) is one of a BreakObject's things, with an object and a model that breaks into pieces, for the test runs."""

PIECES = 4


@shape('Target')
def target(w, cls, at, depth):
    w.put(at + w.field(cls, 'mHit') + 4, '>I', w.r.choice((0, 1, 1, 1, 1, 1, 3, 5)))
    w.put(at + w.field(cls, 'mKind'), '>Q', w.r.choice((0x20, 0x200, 0x800, 0x20000, 0x10000000000, 0x800000000002, 8, 1 << 50)))
    if getattr(w, 'thing', None):
        return
    w.thing = thing = w.alloc(w.cxx.size('BreakThing'))
    w.fill('BreakThing', thing, depth + 1)
    made = {t: w.alloc(w.cxx.size(t)) for t in ('Object', 'Model', 'ModelLevel', 'BreakObject')}
    for t, a in made.items():
        w.fill(t, a, depth + 2)
    size = w.cxx.size('ModelPart')
    parts = w.alloc(size * PIECES)
    for i in range(PIECES):
        w.fill('ModelPart', parts + size * i, depth + 3)
    w.put(made['Model'] + w.field('Model', 'mSkeleton'), '>I', w.r.randrange(1, PIECES + 1))
    w.put(made['Model'] + w.field('Model', 'mLevel'), '>I', made['ModelLevel'])
    w.put(made['ModelLevel'] + w.field('ModelLevel', 'mParts'), '>I', parts)
    w.put(made['BreakObject'] + w.field('BreakObject', 'mBrokenModel'), '>I', made['Model'])
    w.put(made['BreakObject'] + w.field('BreakObject', 'mThings'), '>I', thing)
    w.put(thing + w.field('BreakThing', 'mObject'), '>I', made['Object'])
    w.put(thing + w.field('BreakThing', 'mOwner'), '>I', made['BreakObject'])
    w.objects['void'] = [thing] * 4
