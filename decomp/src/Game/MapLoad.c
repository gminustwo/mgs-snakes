#include "Game/MapLoad.h"
#include "Engine/Actor.h"
#include "Engine/Matrix.h"
#include "Engine/Memory.h"
#include "Engine/Resource.h"
#include "Engine/Script.h"
#include "Game/EventTrap.h"
#include "Game/Map.h"
#include "Game/MapBoxes.h"
#include "Sdk/MTX.h"

enum { kFiles = 14, kCrossings = 64, kLetter = 7, kSecondList = 0x400, kGateMap = 5 };

#define MIN(a, b) ((a) < (b) ? (a) : (b))
#define MAX(a, b) ((a) > (b) ? (a) : (b))

typedef struct BoxSwitch {
    struct BoxSwitch* mNext;        /* 0x0 */
    s32 mName;                      /* 0x4 */
    s32 mIsOn;                      /* 0x8 */
    s32 xc_;
} BoxSwitch;
CHECK_SIZEOF(BoxSwitch, 0x10);

typedef struct BoxSwitcher {
    ActorListEnd mActor;            /* 0x00 */
    BoxSwitch* mFirst;              /* 0x20 */
    s32 x24_[3];
} BoxSwitcher;
CHECK_SIZEOF(BoxSwitcher, 0x30);

Maps* gMaps;                        /* 8056B448 */
s32 gShownGrounds;                  /* 8056B44C */
s32 gAllGrounds;                    /* 8056B450 */
static BoxSwitcher sSwitcher;       /* 8056B454 */
MapCrossing* gCrossings;            /* 8056B484 */
s32 gCrossingCount;                 /* 8056B488 */
static Maps* sFiles[kFiles];        /* 8056B490 */
static s32 sFileCount;              /* 8056B4C8 */
s32 gJoinedMaps[kMaps];             /* 7F47A738  bits of the maps that go with each, set by the script */

static void MapFilesStart(void);
static void SetQuantizers(void);
static void ShownClear(void);
static void FileFree(Maps* maps);
static void FirstFree(void);
static void FilesForget(void);

static void BoxSwitcherUpdate(BoxSwitcher* self) {
    BoxSwitch* item = self->mFirst;
    BoxSwitch* next;

    while (item != NULL) {
        next = item->mNext;
        MapBoxSwitch(0, item->mName, item->mIsOn);
        GV_FreeMemory(item);
        item = next;
    }
    self->mFirst = NULL;
}

static void BoxSwitcherEnd(BoxSwitcher* self) {
    BoxSwitch* item = self->mFirst;
    BoxSwitch* next;

    while (item != NULL) {
        next = item->mNext;
        GV_FreeMemory(item);
        item = next;
    }
    self->mFirst = NULL;
}

struct Actor* BoxSwitcherInit(void) {
    MemClear(&sSwitcher, sizeof(BoxSwitcher));
    ActorSetFree(&sSwitcher, NULL);
    ActorSetFlags(&sSwitcher, 0x8000);
    ActorSetGroups(&sSwitcher, 7);
    ActorInsert(1, (Actor*)&sSwitcher, 0);
    ActorSetFuncs(&sSwitcher, (ActorFunc)BoxSwitcherUpdate, (ActorFunc)BoxSwitcherEnd);
    sSwitcher.mFirst = NULL;
    MapBoxesReset();
    return (Actor*)&sSwitcher;
}

s32 BoxSwitchLater(s32 name, s32 isOn) {
    BoxSwitch* item = GV_AllocMemory(sizeof(BoxSwitch));
    BoxSwitch** link;

    if (item == NULL) {
        return 0;
    }
    link = &sSwitcher.mFirst;
    while (*link != NULL) {
        link = &(*link)->mNext;
    }
    item->mName = name;
    item->mIsOn = isOn;
    item->mNext = NULL;
    *link = item;
    return 1;
}

void fn_7F10046C(void) {
}

static void JoinedClear(void) {
    s32 i;

    for (i = 0; i < kMaps; i++) {
        gJoinedMaps[i] = 0;
    }
}

void MapFilesClear(void) {
    fn_7F10046C();
    TrapsClear();
    JoinedClear();
}

void MapFilesReset(void) {
    FilesForget();
    FirstFree();
    gMaps = NULL;
    ShownClear();
    gAllGrounds = 0;
    gCrossingCount = 0;
    gCrossings = NULL;
}

static void ShownClear(void) {
    gShownGrounds = 0;
}

static void MapFilesStart(void) {
    gMaps = NULL;
    gCrossings = NULL;
    MapFilesClear();
    MapFilesReset();
    SetQuantizers();
}

/* The number types that psq_l and psq_st use, as Engine/CR_System.c sets them. */
static void SetQuantizers(void) {
#ifdef __MWERKS__
    asm {
        li r3, 4
        oris r3, r3, 4
        mtspr 914, r3
        li r3, 5
        oris r3, r3, 5
        mtspr 915, r3
        li r3, 6
        oris r3, r3, 6
        mtspr 916, r3
        li r3, 7
        oris r3, r3, 7
        mtspr 917, r3
    }
#else
    __builtin_ppc_mtspr(914, 0x00040004);
    __builtin_ppc_mtspr(915, 0x00050005);
    __builtin_ppc_mtspr(916, 0x00060006);
    __builtin_ppc_mtspr(917, 0x00070007);
#endif
}

void MapFilesInit(void) {
    ResourceSetLoader('h', (ResourceLoader)MapFileLoad);
    MapFilesStart();
}

s32 BoxSwitchCommand(char* at) {
    s32 name, isOn;

    ScriptFind('t');
    name = ScriptNextNumber();
    ScriptFind('s');
    isOn = ScriptNextNumber();
    BoxSwitchLater(name, isOn);
    return 0;
}

s32 MapJoinCommand(char* at) {
    s32 map = ScriptNumber('h', -1);
    s32 bit = MapBit(ScriptNumber('a', -1));

    gJoinedMaps[map] |= bit;
    return 0;
}

s32 MapPartCommand(char* at) {
    s32 map = ScriptNumber('h', -1);
    s32 others = ~MapBit(ScriptNumber('a', -1));

    gJoinedMaps[map] &= others;
    return 0;
}

u32 MapsJoined(u32 maps) {
    u32 all = maps;
    s32 number;

    while (maps != 0) {
        number = MapNumber(maps);
        maps &= ~MapBit(number);
        all |= gJoinedMaps[number];
    }
    return all;
}

/* The file's places become pointers. */
#define PLACE(pointer, file) ((pointer) = (void*)((u8*)(file) + (s32)(pointer)))

static void PatrolsPlace(Patrol* patrol, s32 count, u8* file) {
    while (--count >= 0) {
        fn_7F105DE4(patrol);
        PLACE(patrol->mPoints, file);
        patrol++;
    }
}

static void RoutesPlace(MapRoutes* routes, s32 count, u8* file) {
    MapRoute* route;
    s32 left;

    while (--count >= 0) {
        fn_7F105DC4(routes);
        PLACE(routes->mRoutes, file);
        left = routes->mCount;
        route = routes->mRoutes;
        while (--left >= 0) {
            fn_7F105DCC(route);
            PLACE(route->mPoints, file);
            route++;
        }
        routes++;
    }
}

Maps* MapFileFind(u32 id) {
    s32 i;

    id |= kLetter << 24;
    for (i = 0; i < sFileCount; i++) {
        Maps* maps = sFiles[i];

        if (maps->x10_ == id) {
            return maps;
        }
    }
    return NULL;
}

static void FileFree(Maps* maps) {
    if (maps != NULL) {
        if (maps->mWays->mGrounds->mMoving != NULL) {
            GV_FreeMemory(maps->mWays->mGrounds->mMoving);
        }
        if (maps->mMemory != NULL) {
            GV_FreeMemory(maps->mMemory);
        }
        if (gCrossings != NULL) {
            GV_FreeMemory(gCrossings);
        }
        GV_FreeMemory(maps);
    }
}

static void FirstFree(void) {
    FileFree(gMaps);
}

static void FilesForget(void) {
    sFileCount = 0;
}

/* The box around the sides where the two zones meet: one of each, on one line and next to each other. */
static void CrossingMakeBox(Maps* maps, MapCrossing* crossing) {
    Vec4 side = lbl_7F493220;
    Vec4 way = lbl_7F493220;
    Vec4 way2 = lbl_7F493220;
    Vec4 unused = lbl_7F493220;
    Vec4 from[5];
    Vec4 to[5];
    MapZone* zone;
    MapZone* zone2;
    f32 low, high, low2, high2, dot, dot2;
    s32 i, j, isFound;
    Ground* ground;
    Ground* ground2;

    ground = &maps->mWays->mGrounds[MapNumber(crossing->mMap1)];
    ground2 = &maps->mWays->mGrounds[MapNumber(crossing->mMap2)];
    zone = &ground->mZones[crossing->mZone1];
    zone2 = &ground2->mZones[crossing->mZone2];
    from[0].x = zone->x - zone->mHalfX;
    from[0].z = zone->z - zone->mHalfZ;
    from[1].x = zone->x + zone->mHalfX;
    from[1].z = zone->z - zone->mHalfZ;
    from[2].x = zone->x + zone->mHalfX;
    from[2].z = zone->z + zone->mHalfZ;
    from[3].x = zone->x - zone->mHalfX;
    from[3].z = zone->z + zone->mHalfZ;
    from[4].x = zone->x - zone->mHalfX;
    from[4].z = zone->z - zone->mHalfZ;
    to[0].x = zone2->x - zone2->mHalfX;
    to[0].z = zone2->z - zone2->mHalfZ;
    to[1].x = zone2->x + zone2->mHalfX;
    to[1].z = zone2->z - zone2->mHalfZ;
    to[2].x = zone2->x + zone2->mHalfX;
    to[2].z = zone2->z + zone2->mHalfZ;
    to[3].x = zone2->x - zone2->mHalfX;
    to[3].z = zone2->z + zone2->mHalfZ;
    to[4].x = zone2->x - zone2->mHalfX;
    to[4].z = zone2->z - zone2->mHalfZ;
    isFound = 0;
    for (i = 0; i < 4; i++) {
        side.x = from[i + 1].x - from[i].x;
        side.z = from[i + 1].z - from[i].z;
        VecNormalize(&side, &side);
        for (j = 0; j < 4; j++) {
            way.x = to[j].x - from[i].x;
            way.z = to[j].z - from[i].z;
            VecNormalize(&way, &way);
            dot = PSVECDotProduct(&way, &side);
            way2.x = to[j + 1].x - from[i].x;
            way2.z = to[j + 1].z - from[i].z;
            VecNormalize(&way2, &way2);
            dot2 = PSVECDotProduct(&way2, &side);
            if ((AbsF(way.x) > 0.01f || AbsF(way.z) > 0.01f) && AbsF(dot) < 0.99f) {
                continue;
            }
            if ((AbsF(way2.x) > 0.01f || AbsF(way2.z) > 0.01f) && AbsF(dot2) < 0.99f) {
                continue;
            }
            low = MIN(from[i].x, from[i + 1].x);
            high = MAX(from[i].x, from[i + 1].x);
            low2 = MIN(to[j].x, to[j + 1].x);
            high2 = MAX(to[j].x, to[j + 1].x);
            if (AbsF(low - high) > 0.1f && (low >= high2 || low2 >= high)) {
                continue;
            }
            low = MIN(from[i].z, from[i + 1].z);
            high = MAX(from[i].z, from[i + 1].z);
            low2 = MIN(to[j].z, to[j + 1].z);
            high2 = MAX(to[j].z, to[j + 1].z);
            if (AbsF(low - high) > 0.1f && (low >= high2 || low2 >= high)) {
                continue;
            }
            low = MIN(from[i].x, from[i + 1].x);
            low = MIN(low, to[j].x);
            crossing->mMin.x = MIN(low, to[j + 1].x);
            high = MAX(from[i].x, from[i + 1].x);
            high = MAX(high, to[j].x);
            crossing->mMax.x = MAX(high, to[j + 1].x);
            low = MIN(from[i].z, from[i + 1].z);
            low = MIN(low, to[j].z);
            crossing->mMin.y = MIN(low, to[j + 1].z);
            high = MAX(from[i].z, from[i + 1].z);
            high = MAX(high, to[j].z);
            crossing->mMax.y = MAX(high, to[j + 1].z);
            crossing->mMin.z = crossing->mMax.z = MIN(zone->y, zone2->y) - 500.0f;
            crossing->mMin.w = crossing->mMax.w = 2000.0f + MAX(zone->y, zone2->y) - crossing->mMin.z;
            crossing->x54_ = 0;
            crossing->x58_ = 0;
            isFound = 1;
            break;
        }
        if (isFound) {
            break;
        }
    }
}

/* Every two gates that lead to each other count once, if they are about as high. */
static void CrossingsMake(Maps* maps) {
    s32 zones1[kCrossings];
    s32 zones2[kCrossings];
    u32 maps1[kCrossings];
    u32 maps2[kCrossings];
    s32 count, i, j, k, number, number2;
    ZoneGate* gate;
    Ground* ground;
    MapZone* zone;
    u32 bit, bit2;
    Ground* other;
    MapCrossing* crossing;

    ground = maps->mWays->mGrounds;
    count = 0;
    for (i = 0; i < maps->mWays->mGroundCount; i++) {
        bit = MapBit(i);
        gate = ground->mGates;
        for (j = 0; j < ground->mGateCount; j++, gate++) {
            number = gate->mZone;
            zone = &ground->mZones[number];
            bit2 = MapBit(zone->mNextFlags[kGateMap]);
            number2 = zone->mNext[kGateMap];
            for (k = 0; k < count; k++) {
                if ((bit | bit2) == (maps1[k] | maps2[k])) {
                    if (number == zones1[k] && number2 == zones2[k]) {
                        break;
                    }
                    if (number2 == zones1[k] && number == zones2[k]) {
                        break;
                    }
                }
            }
            other = &maps->mWays->mGrounds[MapNumber(bit2)];
            if (!(AbsF(zone->y - other->mZones[number2].y) > 2400.0f) && k == count) {
                maps1[count] = bit;
                maps2[count] = bit2;
                zones1[count] = number;
                zones2[count] = number2;
                count++;
            }
        }
        ground++;
    }
    if (count != 0) {
        crossing = GV_AllocMemory(count * (s32)sizeof(MapCrossing));
        MemClear(crossing, count * (s32)sizeof(MapCrossing));
        gCrossings = crossing;
        gCrossingCount = count;
        for (i = 0; i < count; i++, crossing++) {
            crossing->mMap1 = maps1[i];
            crossing->mMap2 = maps2[i];
            crossing->mZone1 = zones1[i];
            crossing->mZone2 = zones2[i];
            CrossingMakeBox(maps, crossing);
        }
    }
}

static void MapsPrepare(Maps* maps) {
    GroundMoving* moving;
    s32 left;
    Ground* ground;
    s32 size, i;
    u8* steps;

    ground = maps->mWays->mGrounds;
    maps->mGrounds = ground;
    maps->mCells = ground->mCells;
    left = maps->mWays->mGroundCount;
    while (--left >= 0) {
        s32 count = ground->mZoneCount;

        if (count > 1) {
            size = count - 1 + (count - 1) * (count - 2) / 2;
            steps = GV_AllocMemory(size);
            GroundMakeSteps(ground, steps);
            ground->mSteps = steps;
            if (left == 2) {
                for (i = 0; i < size; i++) {        /* something for a debugger was here (a guess) */
                }
            }
        }
        ground++;
    }
    maps->mSteps = maps->mWays->mGrounds->mSteps;
    left = maps->mWays->mGroundCount;
    ground = maps->mWays->mGrounds;
    moving = GV_AllocMemory(left * (s32)sizeof(GroundMoving));
    while (--left >= 0) {
        moving->mWalls = NULL;
        moving->mFloors = NULL;
        moving->mBoxes = NULL;
        moving->mWallCount = 0;
        moving->mFloorCount = 0;
        moving->mBoxCount = 0;
        ground->mMoving = moving;
        moving++;
        ground++;
    }
    CrossingsMake(maps);
}

static Maps* NewMaps(MapWays* file, u32 id, s32 r5) {
    Maps* maps = GV_AllocMemory(sizeof(Maps));

    if (maps != NULL) {
        maps->mWays = file;
        maps->x18_ = 1;
        maps->x10_ = id;
        MapsPrepare(maps);
        return maps;
    }
    return NULL;
}

static void WallSetMore(WallMore* more, GroundCell* cell, GroundPart* wall, s32 number, s32 map) {
    wall->mMore = more;
    wall->mBlocks = (wall->mPointCount * sizeof(GroundPoint) + 15) / 16;
    more->mPointCount = wall->mPointCount;
    more->x4_ = cell->x1e_;
    more->mNumber = number;
    more->mMap = map;
}

static void FloorSetMore(FloorMore* more, GroundCell* cell, GroundPart* floor, s32 number, s32 map) {
    floor->mBlocks = (floor->mPointCount * sizeof(GroundPoint) + 15) / 16;
    floor->mMore = more;
    more->mPointCount = floor->mPointCount;
    more->x4_ = cell->x1e_;
    more->mNumber = number;
    more->mMap = map;
    more->mHasFour = floor->mCorners - 3;
    more->mIsBox = floor->mFlags & 1;
    more->mIsLevel = floor->mFlags & 2;
    more->x1c_ = 0;
    more->mLow = floor->mMin[1] + cell->mY;
    more->mHigh = floor->mMax[1] + cell->mY;
}

static void MapFilePlace(MapWays* file, u32 id, Maps** out) {
    s32 left;
    s32 cellsLeft;
    s32 map;
    WallMore* walls;
    FloorMore* floors;
    s32 count;
    GroundCell* cell;
    Ground* ground;
    s32 floorCount;
    s32 wallCount;
    s32 i;
    GroundPart* part;
    FloorMore* memory;

    fn_7F105DD4(file);
    if ((u32)file->mPatrols < (u32)file) {
        PLACE(file->mPatrols, file);
        PLACE(file->x2c_, file);
        PLACE(file->mRoutes, file);
        PLACE(file->x34_, file);
        PLACE(file->x38_, file);
        PLACE(file->mGrounds, file);
        PatrolsPlace(file->mPatrols, file->mPatrolCount, (u8*)file);
        RoutesPlace(file->mRoutes, file->mRoutesCount, (u8*)file);
        left = file->mGroundCount;
        ground = file->mGrounds;
        wallCount = 0;
        floorCount = 0;
        while (--left >= 0) {
            fn_7F105DDC(ground);
            if ((u32)ground->mFacedBoxCount != 0) {
                PLACE(ground->mFacedBoxes, file);
            }
            if ((u32)ground->mZoneCount != 0) {
                PLACE(ground->mZones, file);
            }
            if ((u32)ground->mZoneCount > 1) {
                PLACE(ground->mSteps, file);
            }
            if ((u32)ground->mZoneCount > 1) {
                PLACE(ground->mApart, file);
            }
            if ((u32)ground->mZoneCount > 1) {
                PLACE(ground->mLengths[0], file);
                PLACE(ground->mLengths[1], file);
                PLACE(ground->mLengths[2], file);
                PLACE(ground->mLengths[3], file);
            }
            if ((u32)ground->mGateCount != 0) {
                PLACE(ground->mGates, file);
            }
            if (ground->mCellCount != 0) {
                PLACE(ground->mCells, file);
            }
            cellsLeft = ground->mCellCount;
            cell = ground->mCells;
            while (--cellsLeft >= 0) {
                fn_7F105DBC(cell);
                if (cell->mWallCount != 0) {
                    PLACE(cell->mWalls, file);
                } else {
                    cell->mWalls = NULL;
                }
                if (cell->mFloorCount != 0) {
                    PLACE(cell->mFloors, file);
                } else {
                    cell->mFloors = NULL;
                }
                if (cell->mWallCount2 != 0) {
                    PLACE(cell->mWalls2, file);
                } else {
                    cell->mWalls2 = NULL;
                }
                if (cell->mFloorCount2 != 0) {
                    PLACE(cell->mFloors2, file);
                } else {
                    cell->mFloors2 = NULL;
                }
                if (cell->mBoxCount != 0) {
                    PLACE(cell->mBoxes, file);
                    for (i = 0; i < cell->mBoxCount; i++) {
                        fn_7F105DB4((NamedBox*)cell->mBoxes + i);
                    }
                } else {
                    cell->mBoxes = NULL;
                }
                count = cell->mWallCount;
                part = cell->mWalls;
                wallCount += count;
                while (--count >= 0) {
                    fn_7F105DEC(part);
                    PLACE(part->mPoints, file);
                    part++;
                }
                count = cell->mFloorCount;
                part = cell->mFloors;
                floorCount += count;
                while (--count >= 0) {
                    fn_7F105DEC(part);
                    PLACE(part->mPoints, file);
                    part++;
                }
                count = cell->mWallCount2;
                part = cell->mWalls2;
                wallCount += count;
                while (--count >= 0) {
                    fn_7F105DEC(part);
                    PLACE(part->mPoints, file);
                    part++;
                }
                count = cell->mFloorCount2;
                part = cell->mFloors2;
                floorCount += count;
                while (--count >= 0) {
                    fn_7F105DEC(part);
                    PLACE(part->mPoints, file);
                    part++;
                }
                cell++;
            }
            ground->mMoving = NULL;
            ground++;
        }
        ground = file->mGrounds;
        if (floorCount + wallCount > 0) {
            floors = GV_AllocMemory(floorCount * sizeof(FloorMore) + wallCount * sizeof(WallMore));
            memory = floors;
            walls = (WallMore*)(floors + floorCount);
        } else {
            memory = NULL;
            floors = NULL;
            walls = NULL;
        }
        for (map = 0; map < file->mGroundCount; map++) {
            cellsLeft = ground->mCellCount;
            cell = ground->mCells;
            while (--cellsLeft >= 0) {
                part = cell->mWalls;
                for (i = 0; i < cell->mWallCount; i++, part++) {
                    WallSetMore(walls, cell, part, i, map);
                    walls++;
                }
                part = cell->mFloors;
                for (i = 0; i < cell->mFloorCount; i++, part++) {
                    FloorSetMore(floors, cell, part, i, map);
                    floors++;
                }
                part = cell->mWalls2;
                for (i = 0; i < cell->mWallCount2; i++, part++) {
                    WallSetMore(walls, cell, part, i + kSecondList, map);
                    walls++;
                }
                part = cell->mFloors2;
                for (i = 0; i < cell->mFloorCount2; i++, part++) {
                    FloorSetMore(floors, cell, part, i + kSecondList, map);
                    floors++;
                }
                cell++;
            }
            ground++;
        }
    }
    /* The game's own mistake: a file that is placed already gets whatever was in this register. */
    *out = NewMaps(file, id, 0);
    (*out)->mMemory = memory;
    sFiles[sFileCount] = *out;
    sFileCount++;
}

s32 MapFileLoad(MapWays* file, u32 id) {
    Maps* maps = NULL;

    MapFilePlace(file, id, &maps);
    gMaps = maps;
    return 1;
}

s32 MapFileLoadMore(MapWays* file, u32 id) {
    Maps* maps = NULL;

    MapFilePlace(file, id, &maps);
    return 1;
}

void MapFilesFreeMore(void) {
    s32 i;

    if (sFileCount > 1) {
        for (i = 1; i < sFileCount; i++) {
            FileFree(sFiles[i]);
            sFiles[i] = NULL;
        }
        sFileCount = 1;
    }
}
