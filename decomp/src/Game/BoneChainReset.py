"""An Object whose model has as many parts as it says, for the test runs, and a BoneChain with room for them."""

MOST = 5


@shape('Object')
def object_(w, cls, at, depth):
    made = {t: w.alloc(w.cxx.size(t)) for t in ('Model', 'ModelLevel')}
    for t, a in made.items():
        w.fill(t, a, depth + 1)
    size = w.cxx.size('ModelPart')
    parts = w.alloc(size * MOST)
    for i in range(MOST):
        w.fill('ModelPart', parts + size * i, depth + 3)
    w.put(at + w.field(cls, 'mModel'), '>I', made['Model'])
    w.put(made['Model'] + w.field('Model', 'mSkeleton'), '>I', w.r.randrange(1, MOST + 1))
    w.put(made['Model'] + w.field('Model', 'mLevel'), '>I', made['ModelLevel'])
    w.put(made['ModelLevel'] + w.field('ModelLevel', 'mParts'), '>I', parts)


@shape('BoneChain')
def bone_chain(w, cls, at, depth):
    for name in ('mPoints', 'mSpeeds', 'mForces'):
        w.put(at + w.field(cls, name), '>I', w.alloc(16 * MOST))
