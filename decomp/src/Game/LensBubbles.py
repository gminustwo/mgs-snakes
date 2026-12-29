"""A model whose second part has a few meshes of strips, and shapes with as many numbers and vertices as the display lists ask for (as
LensWater.py)."""


@shape('ModelLevel')
def model_level(w, cls, at, depth):
    part, mesh, strip = (w.cxx.size(n) for n in ('ModelPart', 'ModelMesh', 'ModelStrip'))
    parts = w.alloc(2 * part)
    for i in range(2):
        w.fill('ModelPart', parts + i * part, depth + 1)
        count = w.r.randrange(1, 4)
        meshes = w.alloc(count * mesh)
        for k in range(count):
            strips = w.r.randrange(1, 4)
            first = w.alloc(strips * strip)
            for n in range(strips):
                w.put(first + n * strip + w.field('ModelStrip', 'mPointCount'), '>H', w.r.randrange(3, 9))
            w.put(meshes + k * mesh + w.field('ModelMesh', 'mStripCount'), '>H', strips)
            w.put(meshes + k * mesh + w.field('ModelMesh', 'mStrips'), '>I', first)
        w.put(parts + i * part + w.field('ModelPart', 'mMeshCount'), '>H', count)
        w.put(parts + i * part + w.field('ModelPart', 'mMeshes'), '>I', meshes)
    w.put(at + w.field(cls, 'mParts'), '>I', parts)


@shape('BubbleShape')
def bubble_shape(w, cls, at, depth):
    for name in ('mPositions', 'mShifts'):
        for i in range(2):                          # the lists are made from the second shape
            morph = at + i * w.cxx.size(cls) + w.field(cls, name)
            numbers, vertices = w.alloc(2 * 74), w.alloc(16 * 37)
            w.put(numbers, '>74h', *(w.r.randrange(37) for _ in range(74)))
            w.put(vertices, '>148f', *(w.r.uniform(-600, 600) for _ in range(148)))
            w.put(morph + w.field('MorphList', 'mIndexCount'), '>I', w.r.randrange(1, 75))
            w.put(morph + w.field('MorphList', 'mVertices'), '>II', vertices, numbers)
