#include "Engine/Matrix.h"
#include "Engine/Vector.h"
#include "Game/Ground.h"
#include "Game/Map.h"
#include "Game/MapLoad.h"
#include "Game/Walls.h"

/* What is below and above a point: the nearest floors of the grounds, and of the things that move on them. */

typedef struct FloorFound {
    f32 mHeight;                    /* 0x0 */
    void* mPart;                    /* 0x4  a GroundPart or a MovingFloor */
    s32 mPoint;                     /* 0x8  its first corner's number in the part */
    GroundCell* mCell;              /* 0xC */
} FloorFound;

enum { kFoundBelow = 1, kFoundAbove = 2, kFoundBelowMoves = 4, kFoundAboveMoves = 8 };

typedef struct FloorSearch {
    s32 mFound;                     /* 0x00  kFound... */
    Vec4 mAt;                       /* 0x04 */
    FloorFound mBelow;              /* 0x14 */
    FloorFound mAbove;              /* 0x24 */
} FloorSearch;
CHECK_SIZEOF(FloorSearch, 0x34);

static FloorSearch sSearch;

s32 fn_7F105DB4(void* box) {
    return 0;
}

s32 fn_7F105DBC(GroundCell* cell) {
    return 0;
}

s32 fn_7F105DC4(MapRoutes* routes) {
    return 0;
}

s32 fn_7F105DCC(MapRoute* route) {
    return 0;
}

s32 fn_7F105DD4(MapWays* ways) {
    return 0;
}

s32 fn_7F105DDC(Ground* ground) {
    return 0;
}

s32 fn_7F105DE4(Patrol* patrol) {
    return 0;
}

s32 fn_7F105DEC(GroundPart* part) {
    return 0;
}

/* Seen from above. The corners go round so that the inside is always on the same side. */
static u8 IsOverCorners(const Vec4* at, s32 count, const Vec4* corners) {
    const Vec4* corner = corners;
    const Vec4* next;
    s32 i;

    for (i = 0; i < count; corner++, i++) {
        next = i == count - 1 ? corners : corner + 1;
        if ((next->x - corner->x) * (at->z - corner->z) - (next->z - corner->z) * (at->x - corner->x) < 0.0f) {
            return 0;
        }
    }
    return 1;
}

/* How high a floor is there. Its first corners' w: the normal. */
static f32 CornersHeight(const Vec4* at, const Vec4* corners) {
    return corners[0].y
           - (corners[0].w * (at->x - corners[0].x) + corners[2].w * (at->z - corners[0].z)) / corners[1].w;
}

static void CellFindFloors(GroundCell* cell, GroundPart* part, s32 count, s32 mask) {
    Vec4 at;
    Vec4 corners[4];
    f32 below, above, height;

    at.x = sSearch.mAt.x - cell->mX;
    at.y = sSearch.mAt.y - cell->mY;
    at.z = sSearch.mAt.z - cell->mZ;
    below = sSearch.mBelow.mHeight - cell->mY;
    above = sSearch.mAbove.mHeight - cell->mY;
    for (; count > 0; count--, part++) {
        s32 pointCount;
        s32 cornerCount;
        s32 i;
        GroundPoint* point;

        if (part->mFlags & mask) {
            continue;
        }
        if (part->mMin[0] > at.x || part->mMax[0] < at.x || part->mMin[2] > at.z || part->mMax[2] < at.z || part->mMin[1] > above
            || part->mMax[1] < below) {
            continue;
        }
        pointCount = part->mPointCount;
        cornerCount = part->mCorners;
        point = part->mPoints;
        for (i = 0; i < pointCount; i += cornerCount) {
            Vec4* corner = corners;
            s32 k;

            for (k = 0; k < cornerCount; k++) {
                ShortToFloat(&point->x, &corner->x);
                ShortToFloat(&point->y, &corner->y);
                ShortToFloat(&point->z, &corner->z);
                ShortToFloat(&point->w, &corner->w);
                point++;
                corner++;
            }
            if (part->mFlags & 1) {
                if ((at.x - corners[0].x) * (at.x - corners[2].x) > 0.0f) {
                    continue;
                }
                if ((at.z - corners[0].z) * (at.z - corners[2].z) > 0.0f) {
                    continue;
                }
            } else if (!IsOverCorners(&at, cornerCount, corners)) {
                continue;
            }
            if (part->mFlags & 2) {
                height = corners[0].y;
            } else {
                height = CornersHeight(&at, corners);
            }
            if (height - at.y > 0.0f) {
                if (above <= height) {
                    continue;
                }
                above = height;
                sSearch.mAbove.mHeight = height + cell->mY;
                sSearch.mAbove.mPart = part;
                sSearch.mAbove.mPoint = i;
                sSearch.mAbove.mCell = cell;
                sSearch.mFound |= kFoundAbove;
            } else {
                if (below >= height) {
                    continue;
                }
                below = height;
                sSearch.mBelow.mHeight = height + cell->mY;
                sSearch.mBelow.mPart = part;
                sSearch.mBelow.mPoint = i;
                sSearch.mBelow.mCell = cell;
                sSearch.mFound |= kFoundBelow;
            }
        }
    }
}

static void MovingFindFloors(MovingFloor* floor, s32 mask) {
    mask |= 8;
    for (; floor != NULL; floor = floor->mNext) {
        Vec4 corners[4];
        f32 height;
        s32 i;

        if (floor->mFlags & mask) {
            continue;
        }
        if (floor->mMin[0] > sSearch.mAt.x || floor->mMax[0] < sSearch.mAt.x || floor->mMin[2] > sSearch.mAt.z
            || floor->mMax[2] < sSearch.mAt.z || floor->mMin[1] > sSearch.mAbove.mHeight
            || floor->mMax[1] < sSearch.mBelow.mHeight) {
            continue;
        }
        for (i = 0; i < 4; i++) {
            corners[i].x = floor->mPoints[i][0];
            corners[i].y = floor->mPoints[i][1];
            corners[i].z = floor->mPoints[i][2];
            corners[i].w = floor->mPoints[i][3];
        }
        if (floor->mFlags & 1) {
            if ((sSearch.mAt.x - corners[0].x) * (sSearch.mAt.x - corners[2].x) > 0.0f) {
                continue;
            }
            if ((sSearch.mAt.z - corners[0].z) * (sSearch.mAt.z - corners[2].z) > 0.0f) {
                continue;
            }
        } else if (!IsOverCorners(&sSearch.mAt, floor->mCorners, corners)) {
            continue;
        }
        if (floor->mFlags & 2) {
            height = corners[0].y;
        } else {
            height = CornersHeight(&sSearch.mAt, corners);
        }
        if (height - sSearch.mAt.y > 0.0f) {
            if (sSearch.mAbove.mHeight <= height) {
                continue;
            }
            sSearch.mAbove.mHeight = height;
            sSearch.mAbove.mPart = floor;
            sSearch.mFound |= kFoundAbove | kFoundAboveMoves;
        } else {
            if (sSearch.mBelow.mHeight >= height) {
                continue;
            }
            sSearch.mBelow.mHeight = height;
            sSearch.mBelow.mPart = floor;
            sSearch.mFound |= kFoundBelow | kFoundBelowMoves;
        }
    }
}

static void FoundToFloor(ControlWall* to, FloorFound* found) {
    GroundCell* cell = found->mCell;
    GroundPoint* point = &((GroundPart*)found->mPart)->mPoints[found->mPoint];
    f32 y;

    to->x0 = point[0].x + cell->mX;
    to->y0 = point[0].y + cell->mY;
    to->z0 = point[0].z + cell->mZ;
    ShortToFloat(&point[0].w, &to->mNormalX);
    to->x1 = point[1].x + cell->mX;
    to->y1 = point[1].y + cell->mY;
    to->z1 = point[1].z + cell->mZ;
    ShortToFloat(&point[1].w, &to->mNormalZ);
    to->x2 = point[2].x + cell->mX;
    to->y2 = point[2].y + cell->mY;
    to->z2 = point[2].z + cell->mZ;
    ShortToFloat(&point[2].w, &to->mNormalY);
    y = to->mNormalZ;
    to->mNormalZ = to->mNormalY;
    to->mNormalY = y;
    to->mCorners = ((GroundPart*)found->mPart)->mCorners;
    if (((GroundPart*)found->mPart)->mCorners != 3) {
        to->x3 = point[3].x + cell->mX;
        to->y3 = point[3].y + cell->mY;
        to->z3 = point[3].z + cell->mZ;
    }
}

static void MovingToFloor(ControlWall* to, MovingFloor* floor) {
    f32 y;

    IntsToFloats(floor->mPoints[0], &to->x0, 4);
    IntsToFloats(floor->mPoints[1], &to->x1, 4);
    IntsToFloats(floor->mPoints[2], &to->x2, 4);
    IntsToFloats(floor->mPoints[3], &to->x3, 3);
    y = to->y0;
    to->y0 = to->z0;
    to->z0 = y;
    y = to->y1;
    to->y1 = to->z1;
    to->z1 = y;
    y = to->y2;
    to->y2 = to->z2;
    to->z2 = y;
    y = to->y3;
    to->y3 = to->z3;
    to->z3 = y;
    y = to->mNormalZ;
    to->mNormalZ = to->mNormalY;
    to->mNormalY = y;
    to->mCorners = floor->mCorners;
}

/* kinds: 1: the maps' floors, 2: those that move, 0x10, 0x20: not those of cells below, above, 0x40: the second lists only, 0x80: them too.
   mask: floors with one of these flags don't count. */
s32 fn_7F106A30(u32 map, Vec4* at, s32 kinds, s32 mask) {
    Maps* maps;
    GroundCell* next;
    GroundCell* cell;
    s32 i;
    u8 second;
    u8 onlySecond;
    Ground* ground;
    s32 x, y, z;
    s32 layer;
    s32 first;
    s32 number;

    sSearch.mAt = *at;
    sSearch.mBelow.mHeight = -3.40282e38f;
    sSearch.mAbove.mHeight = 3.40282e38f;
    maps = fn_7F039A44();
    sSearch.mFound = 0;
    if (kinds & 0x40) {
        second = 1;
        onlySecond = 1;
    } else {
        onlySecond = 0;
        second = (mask & 4 || kinds & 0x80) ? 1 : 0;
    }
    mask = (u32)(kinds & 0x100 ? mask & ~0x40000 : mask | 0x40000);
    map = MapsJoined(map);
    while (map != 0) {
        number = MapNumber(map);
        map &= ~MapBit(number);
        ground = &maps->mGrounds[number];
        if (ground->mCellCount != 0 && kinds & 1) {
            x = ((s32)at->x - ground->mX) / ground->mSizeX;
            y = ((s32)at->y - ground->mY) / ground->mSizeY;
            z = ((s32)at->z - ground->mZ) / ground->mSizeZ;
            if (x >= 0 && x < ground->mCountX && z >= 0 && z < ground->mCountZ) {
                if (y >= ground->mCountY) {
                    y = ground->mCountY - 1;
                }
                if (y < 0) {
                    y = 0;
                }
                layer = ground->mCountX * ground->mCountZ;
                first = x + ground->mCountX * z;
                cell = &ground->mCells[first + layer * y];
                if (!onlySecond && cell->mFloorCount != 0) {
                    CellFindFloors(cell, cell->mFloors, cell->mFloorCount, mask);
                }
                if (second && cell->mFloorCount2 != 0) {
                    CellFindFloors(cell, cell->mFloors2, cell->mFloorCount2, mask);
                }
                if (!(kinds & 0x10)) {
                    for (i = y - 1; i >= 0 && !(sSearch.mFound & kFoundBelow); i--) {
                        next = &ground->mCells[first + layer * i];

                        if (!onlySecond && next->mFloorCount != 0) {
                            CellFindFloors(next, next->mFloors, next->mFloorCount, mask);
                        }
                        if (second && next->mFloorCount2 != 0) {
                            CellFindFloors(next, next->mFloors2, next->mFloorCount2, mask);
                        }
                    }
                }
                if (!(kinds & 0x20)) {
                    for (i = y + 1; i < ground->mCountY && !(sSearch.mFound & kFoundAbove); i++) {
                        next = &ground->mCells[first + layer * i];

                        if (!onlySecond && next->mFloorCount != 0) {
                            CellFindFloors(next, next->mFloors, next->mFloorCount, mask);
                        }
                        if (second && next->mFloorCount2 != 0) {
                            CellFindFloors(next, next->mFloors2, next->mFloorCount2, mask);
                        }
                    }
                }
            }
        }
        if (kinds & 2 && ground->mMoving->mFloorCount != 0) {
            MovingFindFloors(ground->mMoving->mFloors, mask);
        }
    }
    return sSearch.mFound & (kFoundBelow | kFoundAbove);
}

/* The floors found: the one below, then the one above. kinds: their flags, or NULL. */
void fn_7F106DDC(ControlWall* floors, s32* kinds) {
    if (sSearch.mFound & kFoundBelow) {
        if (sSearch.mFound & kFoundBelowMoves) {
            MovingToFloor(&floors[0], sSearch.mBelow.mPart);
            floors[0].mMoving = sSearch.mBelow.mPart;
            if (kinds != NULL) {
                kinds[0] = ((MovingFloor*)sSearch.mBelow.mPart)->mFlags;
            }
            floors[0].mIsFloor = 1;
            floors[0].mFlags = ((MovingFloor*)sSearch.mBelow.mPart)->mFlags;
        } else {
            FoundToFloor(&floors[0], &sSearch.mBelow);
            floors[0].mMoving = NULL;
            if (kinds != NULL) {
                kinds[0] = ((GroundPart*)sSearch.mBelow.mPart)->mFlags;
            }
            floors[0].mFlags = ((GroundPart*)sSearch.mBelow.mPart)->mFlags;
        }
    }
    if (kinds != NULL) {
        kinds++;
    }
    if (sSearch.mFound & kFoundAbove) {
        if (sSearch.mFound & kFoundAboveMoves) {
            MovingToFloor(&floors[1], sSearch.mAbove.mPart);
            if (kinds != NULL) {
                kinds[0] = ((MovingFloor*)sSearch.mAbove.mPart)->mFlags;
            }
            floors[1].mFlags = ((MovingFloor*)sSearch.mAbove.mPart)->mFlags;
            floors[1].mMoving = sSearch.mAbove.mPart;
        } else {
            FoundToFloor(&floors[1], &sSearch.mAbove);
            floors[1].mMoving = NULL;
            if (kinds != NULL) {
                kinds[0] = ((GroundPart*)sSearch.mAbove.mPart)->mFlags;
            }
            floors[1].mFlags = ((GroundPart*)sSearch.mAbove.mPart)->mFlags;
        }
    }
}

/* How many corners those have. */
void fn_7F106F54(s32* corners) {
    if (sSearch.mFound & kFoundBelow) {
        if (sSearch.mFound & kFoundBelowMoves) {
            corners[0] = ((MovingFloor*)sSearch.mBelow.mPart)->mCorners;
        } else {
            corners[0] = ((GroundPart*)sSearch.mBelow.mPart)->mCorners;
        }
    }
    if (sSearch.mFound & kFoundAbove) {
        if (sSearch.mFound & kFoundAboveMoves) {
            corners[1] = ((MovingFloor*)sSearch.mAbove.mPart)->mCorners;
        } else {
            corners[1] = ((GroundPart*)sSearch.mAbove.mPart)->mCorners;
        }
    }
}

void fn_7F106FC0(f32* heights) {
    heights[0] = sSearch.mBelow.mHeight;
    heights[1] = sSearch.mAbove.mHeight;
}

f32 fn_7F106FDC(void) {
    return sSearch.mBelow.mHeight;
}

/* x, y, z to x, z, y */
static void ToFloorOrder(const Vec4* from, Vec4* to) {
    to->x = from->x;
    to->z = from->y;
    to->y = from->z;
}

/* at: x, z, y */
static f32 FloorHeightAt(const ControlWall* floor, const Vec4* at) {
    Vec4 way;
    Vec4 along;
    Vec4 cross;
    f32 rise;

    way.y = at->y - floor->z0;
    way.x = at->x - floor->x0;
    way.z = way.w = 0.0f;
    along.x = -floor->mNormalZ;
    along.y = floor->mNormalX;
    along.z = along.w = 0.0f;
    fn_7F1156FC(&cross, &way, &along);
    rise = cross.z;
    return floor->y0 - rise / (floor->mNormalY ? floor->mNormalY : 0.00001f);
}

/* How high a floor is at a place. */
void fn_7F1070C0(f32* height, const Vec4* at, const ControlWall* floor) {
    Vec4 place __attribute__((aligned(16)));

    ToFloorOrder(at, &place);
    *height = FloorHeightAt(floor, &place);
}

/* The cell a point is in, in the first of these grounds that has one there. */
GroundCell* fn_7F107124(s32 grounds, const Vec4* at) {
    Maps* maps = fn_7F039A44();
    Ground* ground = maps->mGrounds;
    s32 i;

    for (i = 0; i < maps->mWays->mGroundCount; i++, ground++) {
        if (grounds & MapBit(i) && ground->mCellCount != 0) {
            GroundCell* cells = ground->mCells;
            s32 x = (at->x - ground->mX) / ground->mSizeX;
            s32 z = (at->z - ground->mZ) / ground->mSizeZ;
            s32 y = (at->y - ground->mY) / ground->mSizeY;
            s32 number;

            /* the game does test z twice; the second one was surely meant for y */
            if (x < 0 || y < 0 || z < 0 || x >= ground->mCountX || z >= ground->mCountZ || z >= ground->mCountZ) {
                return NULL;
            }
            number = x + ground->mCountX * z + ground->mCountZ * (y * ground->mCountX);
            if (number >= 0 && number < ground->mCellCount) {
                return &cells[number];
            }
        }
    }
    return NULL;
}

/* fn_7F106A30 for the floors that move, from this one on. */
s32 fn_7F1072F0(void* floor, Vec4* at, s32 mask) {
    sSearch.mAt = *at;
    sSearch.mBelow.mHeight = -3.40282e38f;
    sSearch.mAbove.mHeight = 3.40282e38f;
    sSearch.mFound = 0;
    MovingFindFloors(floor, mask | 0x40000);
    return sSearch.mFound & (kFoundBelow | kFoundAbove);
}
