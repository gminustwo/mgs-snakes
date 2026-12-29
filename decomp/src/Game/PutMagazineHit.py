"""A Magazine whose model has the parts, meshes and textures it says, for the test runs."""


@shape('Magazine')
def magazine(w, cls, at, depth):
    count = w.r.randrange(1, 3)
    corners = w.r.randrange(5)

    def make(t, many=1):
        size = w.cxx.size(t)
        first = w.alloc(size * many)
        for i in range(many):
            w.fill(t, first + size * i, 4)
        return first, size
    model, _ = make('Model')
    level, _ = make('ModelLevel')
    parts, size = make('ModelPart', count)
    for i in range(count):
        mesh, _ = make('ModelMesh')
        texture, _ = make('Texture')
        w.put(mesh + w.field('ModelMesh', 'mTextures'), '>I', texture)
        w.put(parts + size * i + w.field('ModelPart', 'mMeshes'), '>I', mesh)
    w.put(level + w.field('ModelLevel', 'mParts'), '>I', parts)
    w.put(model + w.field('Model', 'mSkeleton'), '>I', count)
    w.put(model + w.field('Model', 'mTexCoordCount'), '>h', corners)
    w.put(model + w.field('Model', 'mTexCoords'), '>I', w.alloc(4 * 8))
    w.put(model + w.field('Model', 'mLevel'), '>I', level)
    part = w.cxx.size('ObjectPart')
    whole = w.alloc(w.cxx.size('Object') + part * count)
    w.fill('Object', whole, 4)
    w.put(whole + w.field('Object', 'mModel'), '>I', model)
    for i in range(count):
        here = whole + w.field('Object', 'mParts') + part * i
        w.fill('ObjectPart', here, 4)
        w.put(here + w.field('ObjectPart', 'mModel'), '>I', parts + size * i)
    w.put(at + w.field(cls, 'mObject'), '>I', whole)
    if w.r.random() < 0.9:
        owner = w.alloc(w.cxx.size('PutMagazines'))
        w.fill('PutMagazines', owner, 4)
        w.put(owner + w.field('PutMagazines', 'mBoxesNumber'), '>i', w.r.choice((1, 1, 0, 5)))
        w.put(at + w.field(cls, 'mOwner'), '>I', owner)
