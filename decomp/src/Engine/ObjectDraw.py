"""A model's part with as many meshes as it says, whose strips have as many points and vertices, for the test runs."""

def strip(w, at):
    points, vertices = w.r.randrange(1, 6), w.r.randrange(1, 11)

    def numbers(name, low, high, count):
        a = w.alloc(2 * count)
        for i in range(count):
            w.put(a + 2 * i, '>h', w.r.randrange(low, high))
        w.put(at + w.field('ModelStrip', name), '>I', a)

    for name in ('x0_', 'x4_', 'x8_', 'xc_', 'x10_'):
        numbers(name, 0, 8, points)
    numbers('mVertices', -1, 4, vertices)
    numbers('x18_', 0, vertices, points)
    w.put(at + w.field('ModelStrip', 'mPointCount'), '>HH', points, vertices)


@shape('ModelPart')
def model_part(w, cls, at, depth):
    count, size = w.r.randrange(3), w.cxx.size('ModelMesh')
    meshes = w.alloc(size * count) if count else 0
    for i in range(count):
        mesh = meshes + size * i
        w.fill('ModelMesh', mesh, depth + 1)
        for k in range(3):              # the first one is always there
            texture = w.alloc(w.cxx.size('Texture')) if k == 0 or w.r.random() < 0.7 else 0
            if texture:
                w.fill('Texture', texture, depth + 2)
                w.put(texture + w.field('Texture', 'mArchive'), '>I', w.r.choice((0x573DE0, 0x1C6F3, 0x8001C6F3, 5, 6)))
            w.put(mesh + w.field('ModelMesh', 'mTextures') + 4 * k, '>I', texture)
        uvs = w.alloc(64)
        w.put(mesh + w.field('ModelMesh', 'x14_'), '>I', uvs)
        w.put(mesh + w.field('ModelMesh', 'x18_'), '>I', w.r.choice((0, uvs + 16)))
        strips = w.r.randrange(3)
        at_strips = w.alloc(w.cxx.size('ModelStrip') * (strips + 1))
        for k in range(strips):
            strip(w, at_strips + w.cxx.size('ModelStrip') * k)
        w.put(mesh + w.field('ModelMesh', 'mStripCount'), '>H', strips)
        w.put(mesh + w.field('ModelMesh', 'mStrips'), '>I', at_strips)
    w.put(at + w.field(cls, 'mMeshCount'), '>H', count)
    w.put(at + w.field(cls, 'mMeshes'), '>I', meshes)
