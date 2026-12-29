"""A map's file as it is read from the disc, for the test runs: its lists stand behind its head, and its pointers are places in it."""


@shape('MapWays')
def map_ways(w, cls, at, depth):
    r, size = w.r, w.cxx.size

    def many(kind, count, each):
        """A list in the file. Returns its place there, 0 for none."""
        if not count:
            return 0
        a = w.alloc(size(kind) * count)
        for i in range(count):
            w.fill(kind, a + size(kind) * i, 4)
            each(a + size(kind) * i)
        return a - at

    def put(kind, a, name, form, *values):
        w.put(a + w.field(kind, name), form, *values)

    def part(a):
        count = r.randrange(1, 6)
        put('GroundPart', a, 'mPointCount', '>h', count)
        put('GroundPart', a, 'mCorners', '>h', r.choice((3, 4)))
        put('GroundPart', a, 'mPoints', '>I', many('GroundPoint', count, lambda p: None))

    def cell(a):
        for number, name in ('mWallCount', 'mWalls'), ('mFloorCount', 'mFloors'), ('mWallCount2', 'mWalls2'), ('mFloorCount2', 'mFloors2'):
            count = r.randrange(3)
            put('GroundCell', a, number, '>H', count)
            put('GroundCell', a, name, '>I', many('GroundPart', count, part))
        count = r.randrange(3)
        put('GroundCell', a, 'mBoxCount', '>H', count)
        put('GroundCell', a, 'mBoxes', '>I', w.alloc(0x14 * count) - at if count else 0)

    def zone(a):
        put('MapZone', a, 'mNext', '>6B', *(r.randrange(zones[0]) for _ in range(6)))
        put('MapZone', a, 'mNextFlags', '>6B', *(r.randrange(grounds) for _ in range(6)))

    def ground(a):
        zones[0] = r.choice((1, 2, 4))
        gates, cells = r.randrange(3), r.randrange(3)
        put('Ground', a, 'mFacedBoxCount', '>2i', r.randrange(2), zones[0])
        put('Ground', a, 'mFacedBoxes', '>I', w.alloc(0x70) - at)
        put('Ground', a, 'mZones', '>I', many('MapZone', 4, zone))
        put('Ground', a, 'mGateCount', '>i', gates)
        put('Ground', a, 'mGates', '>I', many('ZoneGate', gates, lambda g: put('ZoneGate', g, 'mZone', '>B', r.randrange(zones[0]))))
        put('Ground', a, 'mSteps', '>2I', *(w.alloc(64) - at for _ in range(2)))
        put('Ground', a, 'mLengths', '>4I', *(w.alloc(64) - at for _ in range(4)))
        put('Ground', a, 'mCellCount', '>H', cells)
        put('Ground', a, 'mCells', '>I', many('GroundCell', cells, cell))

    def route(a):
        put('MapRoute', a, 'mPoints', '>I', w.alloc(0x40) - at)

    def routes(a):
        count = r.randrange(3)
        put('MapRoutes', a, 'mCount', '>H', count)
        put('MapRoutes', a, 'mRoutes', '>I', many('MapRoute', count, route))

    zones, grounds, patrols, ways = [1], r.randrange(1, 4), r.randrange(3), r.randrange(3)
    put(cls, at, 'mGroundCount', '>3H', grounds, patrols, ways)
    put(cls, at, 'mPatrols', '>I', many('Patrol', patrols, lambda a: put('Patrol', a, 'mPoints', '>I', w.alloc(0x40) - at)) or size(cls))
    for name in 'x2c_', 'x34_', 'x38_':
        put(cls, at, name, '>I', size(cls))
    put(cls, at, 'mRoutes', '>I', many('MapRoutes', ways, routes) or size(cls))
    put(cls, at, 'mGrounds', '>I', many('Ground', grounds, ground))
