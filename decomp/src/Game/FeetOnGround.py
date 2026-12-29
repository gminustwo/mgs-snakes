"""A figure with the 21 parts that its legs are among, each hanging on one before it, and as many turns in its motion's pose, for the test runs."""

PARTS = 21


@shape('Body')
def figure(w, cls, at, depth):
    made = {t: w.alloc(w.cxx.size(t)) for t in ('Object', 'Model', 'ModelLevel', 'Motion')}
    for t, a in made.items():
        w.fill(t, a, depth + 2)
    size = w.cxx.size('ModelPart')
    parts, pose = w.alloc(size * PARTS), w.alloc(16 * PARTS)
    for i in range(PARTS):
        w.fill('ModelPart', parts + size * i, depth + 4)
        w.put(parts + size * i + w.field('ModelPart', 'mParent'), '>h', w.r.randrange(max(0, i - 4), i) if i else -1)
        w.fill('Vec4', pose + 16 * i, depth + 4)
    w.put(at + w.field(cls, 'mObject'), '>I', made['Object'])
    w.put(at + w.field(cls, 'mMotion'), '>I', made['Motion'])
    w.put(made['Object'] + w.field('Object', 'mModel'), '>I', made['Model'])
    w.put(made['Model'] + w.field('Model', 'mLevel'), '>I', made['ModelLevel'])
    w.put(made['ModelLevel'] + w.field('ModelLevel', 'mParts'), '>I', parts)
    w.put(made['Motion'] + w.field('Motion', 'mPose'), '>I', pose)
