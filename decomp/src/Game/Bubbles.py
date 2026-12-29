"""The bubble's mesh for the test runs: its strips' points are numbered in the shape's list, and a bubble has room for each of them."""

STRIPS, POINTS, VERTICES = 3, 4, 8


@shape('Model')
def model(w, cls, at, depth):
    made = {t: w.alloc(w.cxx.size(t)) for t in ('ModelLevel', 'ModelPart')}
    for t, a in made.items():
        w.fill(t, a, depth + 3)
    mesh, strip = w.cxx.size('ModelMesh'), w.cxx.size('ModelStrip')
    meshes = w.alloc(mesh * 2)
    for i in range(2):
        strips = w.alloc(strip * STRIPS)
        w.fill('ModelMesh', meshes + mesh * i, depth + 3)
        for k in range(STRIPS):
            w.fill('ModelStrip', strips + strip * k, depth + 3)
            w.put(strips + strip * k + w.field('ModelStrip', 'mPointCount'), '>H', w.r.randrange(POINTS + 1))
        w.put(meshes + mesh * i + w.field('ModelMesh', 'mStripCount'), '>H', w.r.randrange(STRIPS + 1))
        w.put(meshes + mesh * i + w.field('ModelMesh', 'mStrips'), '>I', strips)
    w.put(made['ModelPart'] + w.field('ModelPart', 'mMeshCount'), '>H', w.r.randrange(3))
    w.put(made['ModelPart'] + w.field('ModelPart', 'mMeshes'), '>I', meshes)
    w.put(made['ModelLevel'] + w.field('ModelLevel', 'mParts'), '>I', made['ModelPart'])
    w.put(at + w.field(cls, 'mLevel'), '>I', made['ModelLevel'])


@shape('MorphList')
def numbers(w, cls, at, depth):
    size = w.cxx.size('VertexNumber')
    room = 2 * STRIPS * POINTS
    index = w.alloc(size * room)
    for i in range(room):
        w.fill('VertexNumber', index + size * i, depth + 3)
        w.put(index + size * i + w.field('VertexNumber', 'mNumber'), '>h', w.r.randrange(VERTICES))
    vertices = w.alloc(16 * VERTICES)
    for i in range(VERTICES):
        w.fill('Vec4', vertices + 16 * i, depth + 3)
    w.put(at + w.field(cls, 'mIndexCount'), '>i', w.r.randrange(room + 1))
    w.put(at + w.field(cls, 'mIndex'), '>I', index)
    w.put(at + w.field(cls, 'mVertices'), '>I', vertices)


@shape('Bubble')
def bubble(w, cls, at, depth):
    for name in ('mPoints', 'mTexCoords'):
        for k in range(2):
            w.put(at + w.field(cls, name) + 4 * k, '>I', w.alloc(4 * VERTICES))
