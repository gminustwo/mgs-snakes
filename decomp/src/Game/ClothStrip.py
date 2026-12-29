"""A ClothStrip whose model has as many parts as it says, for the test runs."""


@shape('ClothStrip')
def cloth_strip(w, cls, at, depth):
    count = w.r.randrange(1, 6)
    made = {t: w.alloc(w.cxx.size(t)) for t in ('Object', 'Model', 'ModelLevel')}
    for t, a in made.items():
        w.fill(t, a, depth + 1)
    size = w.cxx.size('ModelPart')
    parts = w.alloc(size * count)
    for i in range(count):
        w.fill('ModelPart', parts + size * i, depth + 3)
    w.put(at + w.field(cls, 'mObject'), '>I', made['Object'])
    w.put(made['Object'] + w.field('Object', 'mModel'), '>I', made['Model'])
    w.put(made['Model'] + w.field('Model', 'mSkeleton'), '>I', count)
    w.put(made['Model'] + w.field('Model', 'mLevel'), '>I', made['ModelLevel'])
    w.put(made['ModelLevel'] + w.field('ModelLevel', 'mParts'), '>I', parts)
