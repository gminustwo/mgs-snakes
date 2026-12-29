"""Models with parts enough for the object's count, for the test runs."""


@shape('ModelLevel')
def model_level(w, cls, at, depth):
    size = w.cxx.size('ModelPart')
    parts = w.alloc(size * 5)
    for i in range(5):
        w.fill('ModelPart', parts + size * i, depth + 3)
    w.put(at + w.field(cls, 'mParts'), '>I', parts)


@shape('Object')
def object_(w, cls, at, depth):
    made = {t: w.alloc(w.cxx.size(t)) for t in ('Model', 'ModelLevel')}
    for t, a in made.items():
        w.fill(t, a, depth + 1)
    w.put(made['Model'] + w.field('Model', 'mLevel'), '>I', made['ModelLevel'])
    w.put(at + w.field(cls, 'mModel'), '>I', made['Model'])
