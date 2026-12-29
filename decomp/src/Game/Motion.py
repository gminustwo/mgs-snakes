"""A Motion whose layers and arrays go with its counts, and models whose bones hang on earlier ones, for the test runs."""

# Without an object the game's fn_7F10F9E8 reads its parts from bad addresses for part 0, and doesn't use them; clang leaves the read out.
# So 0 is rare here: check.py lets a few such runs pass.
PARTS = (-1,) * 6 + (0,) + tuple(range(1, 9)) * 2


def many(w, kind, n, depth):
    size = w.cxx.size(kind)
    at = w.alloc(size * n)
    for i in range(n):
        w.fill(kind, at + size * i, depth + 1)
    return at


@shape('Motion')
def motion(w, cls, at, depth):
    bones, layers = 1 + w.r.randrange(5), 1 + w.r.randrange(4)
    size = w.cxx.size('MotionLayer')
    first = many(w, 'MotionLayer', layers, depth)

    def layer(i, name, value):
        w.put(first + size * i + w.field('MotionLayer', name), '>I', value)

    for i in range(layers):
        data = many(w, 'MotionData', 1, depth)
        w.put(data + w.field('MotionData', 'mBoneCount'), '>i', bones)
        # not kMotionHasSecond: SecondNext (it matches) stores a w that is never set, whatever the stack held
        w.put(data + w.field('MotionData', 'mFlags'), '>i', w.r.randrange(0x80) & ~0x10)
        foot = many(w, 'MotionFoot', 1, depth)
        w.put(foot + w.field('MotionFoot', 'mPart'), '>i', w.r.choice(PARTS))
        layer(i, 'mData', data)
        layer(i, 'mPath', many(w, 'MotionPath', 1, depth))
        layer(i, 'mSecond', many(w, 'MotionSecond', 1, depth))
        layer(i, 'mFoot', foot if w.r.random() < 0.8 else 0)
        layer(i, 'mTurns', many(w, 'MotionTurn', bones, depth))
        layer(i, 'mMoves', many(w, 'MotionBoneMove', bones, depth))
    w.put(at + w.field(cls, 'mLayers'), '>I', first)
    w.put(at + w.field(cls, 'mLayerCount'), '>i', layers)
    w.put(at + w.field(cls, 'mStepLayer'), '>i', w.r.randrange(layers))
    w.put(at + w.field(cls, 'mBoneCount'), '>i', bones)
    for name in ('x2c_', 'mTurns', 'mPose', 'x38_', 'mMoves', 'x40_'):
        w.put(at + w.field(cls, name), '>I', many(w, 'Vec4', bones, depth))


@shape('ModelLevel')
def model_level(w, cls, at, depth):
    parts, size = many(w, 'ModelPart', 9, depth), w.cxx.size('ModelPart')
    for i in range(9):
        w.put(parts + size * i + w.field('ModelPart', 'mParent'), '>h', w.r.randrange(i) if i else -1)
    w.put(at + w.field(cls, 'mParts'), '>I', parts)


@shape('Model')
def model(w, cls, at, depth):
    w.put(at + w.field(cls, 'mLevel'), '>I', many(w, 'ModelLevel', 1, depth))
    w.put(at + w.field(cls, 'mTurnCount'), '>I', w.r.randrange(2))      # an Object has room for one part here


@shape('ObjectPart')
def object_part(w, cls, at, depth):
    part = many(w, 'ModelPart', 1, depth)
    w.put(part + w.field('ModelPart', 'mParent'), '>h', -1)
    w.put(at + w.field(cls, 'mModel'), '>I', part)


@shape('BodyShadow')
def body_shadow(w, cls, at, depth):
    count, size = 1 + w.r.randrange(5), w.cxx.size('SkeletonBone')
    skeleton = w.alloc(w.field('Skeleton', 'mBones') + size * count)
    for i in range(count):
        bone = skeleton + w.field('Skeleton', 'mBones') + size * i
        w.fill('SkeletonBone', bone, depth + 1)
        w.put(bone + w.field('SkeletonBone', 'mParent'), '>i', w.r.randrange(i) if i else -1)
    w.put(at + w.field(cls, 'mSkeleton'), '>I', skeleton)
    w.put(at + w.field(cls, 'mBoneCount'), '>i', count)


@shape('Object')
def object_(w, cls, at, depth):
    w.put(at + w.field(cls, 'mModel'), '>I', many(w, 'Model', 1, depth))
