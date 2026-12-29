@shape('GroundCell')
def ground_cell(w, cls, at, depth):
    """The made-up lists of floors have three entries: no cell counts more."""
    for name in 'mFloorCount', 'mFloorCount2':
        w.put(at + w.field(cls, name), '>H', w.r.randrange(4))
