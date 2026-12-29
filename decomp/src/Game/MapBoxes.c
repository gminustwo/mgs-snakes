#include "Engine/Actor.h"
#include "Engine/Vector.h"
#include "Game/Map.h"
#include "Game/MapBoxes.h"
#include "Game/MapLoad.h"

enum {
    kMadeBoxes = 4,
    kFacedMost = 2,
    kFacedAngle = 0x100
};

typedef struct ShortBox {
    s16 mMinX, mMinY, mMinZ, mFlags;
    s16 mMaxX, mMaxY, mMaxZ, xe_;
} ShortBox;

typedef struct FloatBox {
    Vec4 mMin, mMax;
} FloatBox;

/* What is being compared now. */
typedef struct BoxNow {
    Vec4 mPoint;                    /* 0x00  from the cell's place on */
    Vec4 mWorld;                    /* 0x10 */
    FloatBox mWide;                 /* 0x20 */
    ShortBox mBox;                  /* 0x40 */
    GroundCell* mCell;              /* 0x50 */
    WideBox* mFirstWide;            /* 0x54 */
    s32 mCount;                     /* 0x58 */
    u32 mNames[12];                 /* 0x5C  the boxes the watch was in before */
} BoxNow;


static s32 sFoundBox = -1;          /* 7F47A7B8  where MapBoxFind stopped: boxes left in the cell, */
static s32 sFoundCell = -1;         /* 7F47A7BC  cells left on the map */
static s32 sFoundName = -1;         /* 7F47A7C0 */
static u32 sFoundMaps;              /* 8056B6E0  and maps left */
static s32 sMadeCount;              /* 8056B6E4 */
static u32 sMadeBits;               /* 8056B6E8  which of sMade are used */
static FacedBox sMade[kMadeBoxes];  /* 8056B6EC */
static BoxNow sNow;                 /* 8056B8B0 */


static s32 HoldsWorld(void);
static s32 NamesAdd(u32* names, s32 count, u32 name);
static s32 NameTake(u32 name);
static s32 HoldsPoint(void);
static s32 BoxIsOff(s32 flags);

/* The boxes it is in now, into its list. */
static void WatchEnter(BoxWatch* watch, u32 map) {
    s32 count = 0;
    u32 wideName;

    if (sNow.mCell != NULL) {
        NamedBox* box = sNow.mCell->mBoxes;
        s32 left;

        for (left = sNow.mCell->mBoxCount; left > 0; left--, box++) {
            if (!BoxIsOff(box->mFlags)) {
                sNow.mBox = *(ShortBox*)box;
                if (HoldsPoint()) {
                    u32 name = box->mName;

                    watch->mBox = name;
                    if (!NameTake(name)) {
                        TrapsEvent(map, watch, kEventEnter);
                    } else {
                        TrapsEvent(map, watch, kEventInside);
                    }
                    count = NamesAdd(watch->mNames, count, name);
                }
            }
        }
    }
    if (sNow.mFirstWide != NULL) {
        WideBox* wide = sNow.mFirstWide;

        do {
            if (!BoxIsOff(wide->mFlags)) {
                sNow.mWide = *(FloatBox*)wide;
                if (HoldsWorld()) {
                    wideName = wide->mName;
                    watch->mBox = wideName;
                    if (!NameTake(wideName)) {
                        TrapsEvent(map, watch, kEventEnter);
                    } else {
                        TrapsEvent(map, watch, kEventInside);
                    }
                    count = NamesAdd(watch->mNames, count, wideName);
                }
            }
            wide = wide->mNext;
        } while (wide != NULL);
    }
    watch->mCount = count;
}

static s32 HoldsWorld(void) {
    if (sNow.mWorld.x < sNow.mWide.mMin.x || sNow.mWorld.x >= sNow.mWide.mMax.x) {
        return 0;
    }
    if (sNow.mWorld.z < sNow.mWide.mMin.z || sNow.mWorld.z >= sNow.mWide.mMax.z) {
        return 0;
    }
    if (sNow.mWorld.y < sNow.mWide.mMin.y || sNow.mWorld.y >= sNow.mWide.mMax.y) {
        return 0;
    }
    return 1;
}

/* returns how many there are then */
static s32 NamesAdd(u32* names, s32 count, u32 name) {
    s32 i;

    for (i = 0; i < count; i++) {
        if (*names++ == name) {
            return count;
        }
    }
    *names = name;
    return count + 1;
}

/* 1: it was among the names; the last one takes its place */
static s32 NameTake(u32 name) {
    u32* names = sNow.mNames;
    s32 i;

    for (i = 0; i < sNow.mCount; i++) {
        if (*names++ == name) {
            sNow.mCount--;
            names[-1] = sNow.mNames[sNow.mCount];
            return 1;
        }
    }
    return 0;
}

static s32 HoldsPoint(void) {
    if (sNow.mPoint.x < sNow.mBox.mMinX || sNow.mPoint.x >= sNow.mBox.mMaxX) {
        return 0;
    }
    if (sNow.mPoint.z < sNow.mBox.mMinZ || sNow.mPoint.z >= sNow.mBox.mMaxZ) {
        return 0;
    }
    if (sNow.mPoint.y < sNow.mBox.mMinY || sNow.mPoint.y >= sNow.mBox.mMaxY) {
        return 0;
    }
    return 1;
}

static s32 BoxIsOff(s32 flags) {
    s32 isOff = flags & kBoxIsOff;

    if (flags & (kBoxSwitchedOn | kBoxSwitchedOff)) {
        isOff = flags & kBoxSwitchedOff;
    }
    return isOff;
}

/* The names that nothing took are the boxes it isn't in any more. */
static void WatchLeave(BoxWatch* watch, u32 map) {
    u32* names = sNow.mNames;
    s32 left;

    for (left = sNow.mCount; left > 0; left--) {
        watch->mBox = *names;
        names++;
        TrapsEvent(map, watch, kEventLeave);
    }
}

/* The cell of the ground's grid that the point is in. */
static void CellFind(Ground* ground) {
    s32 x, y, z, number;

    sNow.mCell = NULL;
    if (ground->mCellCount == 0) {
        return;
    }
    x = ((s32)sNow.mPoint.x - ground->mX) / ground->mSizeX;
    y = ((s32)sNow.mPoint.y - ground->mY) / ground->mSizeY;
    z = ((s32)sNow.mPoint.z - ground->mZ) / ground->mSizeZ;
    if (x >= 0 && y >= 0 && z >= 0) {
        if (x >= ground->mCountX || y >= ground->mCountY || z >= ground->mCountZ) {
            return;
        }
        number = z * ground->mCountX + ground->mCountZ * (y * ground->mCountX);
        number = x + number;
        if (number >= 0 && number < ground->mCellCount) {
            sNow.mCell = &ground->mCells[number];
        }
    }
}

static void CellFindNearest(Ground* ground) {
    f32 nearest = 1e7f;
    GroundCell* cell = ground->mCells;
    GroundCell* found = NULL;
    s32 i;

    for (i = 0; i < ground->mCellCount; i++, cell++) {
        Vec4 middle;
        f32 length;

        middle.x = cell->mX;
        middle.y = cell->mY;
        middle.z = cell->mZ;
        length = VecDistance(&sNow.mPoint, &middle);
        if (length < nearest) {
            found = cell;
            nearest = length;
        }
    }
    sNow.mCell = found;
}

static void NamesCopy(BoxWatch* watch);

void fn_7F105008(u32 map, BoxWatch* watch) {
    s32 actorMap;
    Ground* ground;

    sNow.mPoint = *watch->mPosition;
    NamesCopy(watch);
    ground = fn_7F03379C(map);
    sNow.mFirstWide = ground->mMoving->mBoxes;
    CellFind(ground);
    if (sNow.mCell == NULL && sNow.mFirstWide == NULL) {
        if (watch->mFlags & 0x2000) {
            CellFindNearest(ground);
            if (sNow.mCell == NULL) {
                fn_7F10574C(map, watch);
                return;
            }
        } else {
            fn_7F10574C(map, watch);
            return;
        }
    }
    sNow.mWorld = sNow.mPoint;
    if (sNow.mCell != NULL) {
        sNow.mPoint.x -= sNow.mCell->mX;
        sNow.mPoint.y -= sNow.mCell->mY;
        sNow.mPoint.z -= sNow.mCell->mZ;
    }
    actorMap = gActorMap;
    gActorMap = gCurrentMap;
    WatchEnter(watch, map);
    WatchLeave(watch, map);
    gActorMap = actorMap;
}

static void NamesCopy(BoxWatch* watch) {
    u32* from = watch->mNames;
    u32* to = sNow.mNames;
    s32 left;

    sNow.mCount = watch->mCount;
    for (left = sNow.mCount; left > 0; left--) {
        *to++ = *from++;
    }
}

s32 MapBoxHolds(u32 maps, Vec4* at, s32 name) {
    sNow.mPoint = *at;
    while (maps != 0) {
        s32 number = MapNumber(maps);
        s32 map = MapBit(number);
        WideBox* wide;

        maps &= ~map;
        if (number >= gMaps->mWays->mGroundCount) {
            continue;
        }
        sNow.mFirstWide = fn_7F03379C(map)->mMoving->mBoxes;
        CellFind(fn_7F03379C(map));
        if (sNow.mCell == NULL && sNow.mFirstWide == NULL) {
            continue;
        }
        sNow.mWorld = sNow.mPoint;
        if (sNow.mCell != NULL) {
            NamedBox* box;
            s32 left;

            sNow.mPoint.x -= sNow.mCell->mX;
            sNow.mPoint.y -= sNow.mCell->mY;
            sNow.mPoint.z -= sNow.mCell->mZ;
            box = sNow.mCell->mBoxes;
            for (left = sNow.mCell->mBoxCount; left > 0; left--, box++) {
                if (box->mName == name && !BoxIsOff(box->mFlags)) {
                    sNow.mBox = *(ShortBox*)box;
                    if (HoldsPoint()) {
                        return 1;
                    }
                }
            }
        }
        if (sNow.mFirstWide != NULL) {
            wide = sNow.mFirstWide;
            do {
                if (wide->mName == name && !BoxIsOff(wide->mFlags)) {
                    sNow.mWide = *(FloatBox*)wide;
                    if (HoldsWorld()) {
                        return 1;
                    }
                }
                wide = wide->mNext;
            } while (wide != NULL);
        }
    }
    return 0;
}

s32 MapBoxHoldsAnywhere(Vec4* at, s32 name) {
    NamedBox* box;
    Ground* ground;
    s32 left;
    s32 number;

    sNow.mPoint = *at;
    for (number = 0; number < gMaps->mWays->mGroundCount; number++) {
        WideBox* wide;
        s32 i;

        ground = &gMaps->mWays->mGrounds[number];
        sNow.mFirstWide = ground->mMoving->mBoxes;
        if (ground->mCellCount == 0) {
            continue;
        }
        sNow.mCell = ground->mCells;
        for (i = 0; i < ground->mCellCount; i++) {
            if (sNow.mCell->mBoxCount != 0) {
                sNow.mWorld = sNow.mPoint = *at;
                left = sNow.mCell->mBoxCount;
                sNow.mPoint.x -= sNow.mCell->mX;
                sNow.mPoint.y -= sNow.mCell->mY;
                sNow.mPoint.z -= sNow.mCell->mZ;
                for (box = sNow.mCell->mBoxes; left > 0; left--, box++) {
                    sNow.mBox = *(ShortBox*)box;
                    if (box->mName == name && HoldsPoint()) {
                        return 1;
                    }
                }
            }
            sNow.mCell++;
        }
        if (sNow.mFirstWide != NULL) {
            wide = sNow.mFirstWide;
            do {
                sNow.mWide = *(FloatBox*)wide;
                if (wide->mName == name && HoldsWorld()) {
                    return 1;
                }
                wide = wide->mNext;
            } while (wide != NULL);
        }
    }
    return 0;
}

void fn_7F10574C(u32 map, BoxWatch* watch) {
    s32 actorMap;

    NamesCopy(watch);
    actorMap = gActorMap;
    gActorMap = gCurrentMap;
    WatchLeave(watch, map);
    watch->mCount = 0;
    gActorMap = actorMap;
}

s32 MapBoxFind(u32 maps, s32 name, GroundCell** cell, NamedBox** box) {
    Maps* all = fn_7F039A44();

    *box = NULL;
    *cell = NULL;
    if (maps == 0) {
        maps = gAllGrounds;
    }
    while (maps != 0) {
        s32 number = MapNumber(maps);
        s32 map = MapBit(number);
        Ground* ground;
        GroundCell* nextCell;
        s32 cells;

        sFoundMaps = maps;
        maps &= ~map;
        if (number >= gMaps->mWays->mGroundCount) {
            continue;
        }
        ground = &all->mWays->mGrounds[number];
        cells = ground->mCellCount;
        nextCell = ground->mCells;
        while (--cells >= 0) {
            s32 boxes = nextCell->mBoxCount;
            NamedBox* next = nextCell->mBoxes;

            while (--boxes >= 0) {
                if (next->mName == name) {
                    *box = next;
                    *cell = nextCell;
                    sFoundBox = boxes;
                    sFoundCell = cells;
                    sFoundName = name;
                    return 1;
                }
                next++;
            }
            nextCell++;
        }
    }
    sFoundBox = -1;
    sFoundCell = -1;
    sFoundMaps = 0;
    sFoundName = -1;
    return 0;
}

void MapBoxesReset(void) {
    s32 cells;
    s32 boxes;
    Ground* ground;
    GroundCell* cell;
    NamedBox* box;
    Maps* maps = fn_7F039A44();
    MapWays* ways;
    s32 count;
    s32 i;

    if (maps == NULL || (ways = maps->mWays) == NULL) {
        return;
    }
    count = ways->mGroundCount;
    ground = ways->mGrounds;
    for (i = 0; i < count; i++) {
        cells = ground->mCellCount;
        cell = ground->mCells;
        while (--cells >= 0) {
            boxes = cell->mBoxCount;
            box = cell->mBoxes;
            while (--boxes >= 0) {
                box->mFlags &= ~(kBoxSwitchedOn | kBoxSwitchedOff);
                box++;
            }
            cell++;
        }
        ground++;
    }
}

void MapBoxSwitch(u32 maps, s32 name, s32 isOn) {
    Ground* ground;
    WideBox* wide;
    GroundCell* cell;
    s32 isWhole = (name & 0xFF000000) != 0;
    NamedBox* box;
    s32 cells;
    s32 boxes;
    Maps* all = fn_7F039A44();

    if (maps == 0) {
        maps = gAllGrounds;
    }
    while (maps != 0) {
        s32 number = MapNumber(maps);

        maps &= ~MapBit(number);
        if (number >= gMaps->mWays->mGroundCount) {
            continue;
        }
        ground = &all->mWays->mGrounds[number];
        cells = ground->mCellCount;
        cell = ground->mCells;
        while (--cells >= 0) {
            boxes = cell->mBoxCount;
            box = cell->mBoxes;
            while (--boxes >= 0) {
                if ((!isWhole && (box->mName & 0xFFFFFF) == name) || (isWhole && box->mName == name)) {
                    if (!isOn) {
                        box->mFlags |= kBoxSwitchedOff;
                        box->mFlags &= ~kBoxSwitchedOn;
                    } else {
                        box->mFlags |= kBoxSwitchedOn;
                        box->mFlags &= ~kBoxSwitchedOff;
                    }
                }
                box++;
            }
            cell++;
        }
        for (wide = ground->mMoving->mBoxes; wide != NULL; wide = wide->mNext) {
            if ((!isWhole && (wide->mName & 0xFFFFFF) == name) || (isWhole && wide->mName == name)) {
                if (!isOn) {
                    wide->mFlags |= kBoxSwitchedOff;
                    wide->mFlags &= ~kBoxSwitchedOn;
                } else {
                    wide->mFlags |= kBoxSwitchedOn;
                    wide->mFlags &= ~kBoxSwitchedOff;
                }
            }
        }
    }
}

void fn_7F105B6C(void) {
    sMadeCount = 0;
    sMadeBits = 0;
}

s32 FacedBoxesAt(u32 maps, FacedBox** out, Vec4* at, Angles* rotation) {
    s32 found;
    s32 i;
    s32 count;

    sNow.mWorld = *at;
    maps = MapsJoined(maps);
    found = 0;
    while (maps != 0) {
        s32 number = MapNumber(maps);
        s32 map = MapBit(number);
        Ground* ground;
        FacedBox* box;

        maps &= ~map;
        if (number >= gMaps->mWays->mGroundCount) {
            continue;
        }
        ground = fn_7F03379C(map);
        box = ground->mFacedBoxes;
        count = ground->mFacedBoxCount;
        for (i = 0; i < count; i++, box++) {
            sNow.mWide = *(FloatBox*)box;
            if (HoldsWorld() && (!(box->mFlags & kFacedBoxOneWay) || AngleBetween(rotation->y, box->mYaw) <= kFacedAngle)) {
                out[found] = box;
                found++;
                if (found == kFacedMost) {
                    break;
                }
            }
        }
    }
    if (found < kFacedMost && sMadeCount > 0) {
        for (i = 0; i < kMadeBoxes; i++) {
            FacedBox* made = &sMade[i];

            if (sMadeBits & 1 << i) {
                sNow.mWide = *(FloatBox*)made;
                if (HoldsWorld() && (!(made->mFlags & kFacedBoxOneWay) || AngleBetween(rotation->y, made->mYaw) <= kFacedAngle)) {
                    out[found] = made;
                    found++;
                    if (found == kFacedMost) {
                        break;
                    }
                }
            }
        }
    }
    return found;
}
