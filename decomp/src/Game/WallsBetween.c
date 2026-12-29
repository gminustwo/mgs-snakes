#include "Engine/Matrix.h"
#include "Game/Ground.h"
#include "Game/Map.h"
#include "Game/MapLoad.h"
#include "Game/Walls.h"

/* What a straight line between two points meets first: the grounds' walls and floors, and those of the things that move on them. The line
   is cut into pieces, one for each cell of the grids that it goes through. */

/* A piece of the line in one cell, seen from there. */
typedef struct LinePiece {
    Vec4 mFrom;                     /* 0x00 */
    Vec4 mTo;                       /* 0x10 */
    Vec4 mMin;                      /* 0x20  the box around it */
    Vec4 mMax;                      /* 0x30 */
    GroundCell* mCell;              /* 0x40 */
} LinePiece;
CHECK_SIZEOF(LinePiece, 0x44);

enum { kHitWall = 1, kHitFloor = 2, kHitMoves = 4 };

typedef struct LineHit {
    Vec4 mAt;                       /* 0x00 */
    s32 mSort;                      /* 0x10  kHit..., 0: nothing */
    GroundCell* mCell;              /* 0x14  NULL: it moves */
    void* mPart;                    /* 0x18  a GroundPart, a MovingWall or a MovingFloor */
    s32 mPoint;                     /* 0x1C  its first corner's number in the part */
    f32 mDistance;                  /* 0x20  squared, from the line's first point */
    s32 mMap;                       /* 0x24 */
} LineHit;
CHECK_SIZEOF(LineHit, 0x28);

enum { kMostPieces = 64 };

typedef struct LineSearch {
    Vec4 mFrom;                     /* 0x0000 */
    Vec4 mTo;                       /* 0x0010 */
    s32 mFirst;                     /* 0x0020  the first piece of the map that is looked at */
    s32 mCounts[31];                /* 0x0024  pieces by map */
    s32 mMaps[31];                  /* 0x00A0  the numbers of the maps to look at */
    LinePiece mPieces[kMostPieces]; /* 0x011C */
    s32 mHits;                      /* 0x121C  how often something nearer was found */
    LineHit mHit;                   /* 0x1220 */
} LineSearch;
CHECK_SIZEOF(LineSearch, 0x1248);

static MovingWall sWall;            /* for fn_7F10ACDC */
static LineSearch sLine;

s32 fn_7F10B6F4(void);
void fn_7F10B6C8(Vec4* to);
static f32 EdgeSide(const Vec4* normal, const Vec4* a, const Vec4* b, const Vec4* at);
static void PlaneNormal(Vec4* to, const Vec4* a, const Vec4* b, const Vec4* c);

static void Swap(Vec4** a, Vec4** b) {
    Vec4* old = *a;

    *a = *b;
    *b = old;
}

/* The least and the greatest of two points. */
static void SortCorners(Vec4* min, Vec4* max, const Vec4* a, const Vec4* b) {
    if (a->x < b->x) {
        min->x = a->x;
        max->x = b->x;
    } else {
        max->x = a->x;
        min->x = b->x;
    }
    if (a->y < b->y) {
        min->y = a->y;
        max->y = b->y;
    } else {
        max->y = a->y;
        min->y = b->y;
    }
    if (a->z < b->z) {
        min->z = a->z;
        max->z = b->z;
    } else {
        max->z = a->z;
        min->z = b->z;
    }
}

/* 1: a point of a floor's plane is between its corners. */
static u8 IsInCorners(Vec4* at, s32 count, Vec4* corners) {
    Vec4 normal;
    f32 a, b, c, d;

    PlaneNormal(&normal, &corners[0], &corners[1], &corners[2]);
    /* not one of them is negative: their sign bits */
    a = EdgeSide(&normal, &corners[0], &corners[1], at);
    b = EdgeSide(&normal, &corners[1], &corners[2], at);
    if (count == 4) {
        c = EdgeSide(&normal, &corners[2], &corners[3], at);
        d = EdgeSide(&normal, &corners[3], &corners[0], at);
        if (!((*(s32*)&a | *(s32*)&b | *(s32*)&c | *(s32*)&d) & 0x80000000)) {
            return 1;
        }
    } else {
        f32 last = EdgeSide(&normal, &corners[2], &corners[0], at);

        if (!((*(s32*)&a | *(s32*)&b | *(s32*)&last) & 0x80000000)) {
            return 1;
        }
    }
    return 0;
}

/* On which side of an edge a point is. */
static f32 EdgeSide(const Vec4* normal, const Vec4* a, const Vec4* b, const Vec4* at) {
    Vec4 edge;
    Vec4 way;

    PSVEC4Subtract(b, a, &edge);
    PSVEC4Subtract(at, a, &way);
    fn_7F1156FC(&edge, &edge, &way);
    return PSVECDotProduct(&edge, normal) + 1.0f;
}

/* The normal of the plane through three points, not one long. */
static void PlaneNormal(Vec4* to, const Vec4* a, const Vec4* b, const Vec4* c) {
    Vec4 first;
    Vec4 second;

    PSVEC4Subtract(b, a, &first);
    PSVEC4Subtract(c, b, &second);
    fn_7F1156FC(to, &first, &second);
}

/* The part of the line that is in a box. 0: none is. */
static u8 ClipLine(const Vec4* min, const Vec4* max, Vec4* from, Vec4* to) {
    Vec4 way;
    f32 all;
    f32 low;
    f32 high;

    *from = sLine.mFrom;
    *to = sLine.mTo;
    all = to->x - from->x;
    if (all != 0.0f) {
        Vec4 part;

        if (all < 0.0f) {
            Swap(&from, &to);
            all = -all;
        }
        low = min->x - from->x;
        high = max->x - from->x;
        if (low > all || high < 0.0f) {
            return 0;
        }
        if (low < 0.0f) {
            low = 0.0f;
        }
        if (high > all) {
            high = all;
        }
        PSVECSubtract(to, from, &way);
        PSVECScale(&way, &part, high / way.x);
        PSVECAdd(from, &part, to);
        PSVECScale(&way, &part, low / way.x);
        PSVECAdd(from, &part, from);
    }
    all = to->y - from->y;
    if (all != 0.0f) {
        Vec4 part;

        if (all < 0.0f) {
            Swap(&from, &to);
            all = -all;
        }
        low = min->y - from->y;
        high = max->y - from->y;
        if (low > all || high < 0.0f) {
            return 0;
        }
        if (low < 0.0f) {
            low = 0.0f;
        }
        if (high > all) {
            high = all;
        }
        PSVECSubtract(to, from, &way);
        PSVECScale(&way, &part, high / way.y);
        PSVECAdd(from, &part, to);
        PSVECScale(&way, &part, low / way.y);
        PSVECAdd(from, &part, from);
    }
    all = to->z - from->z;
    if (all != 0.0f) {
        Vec4 part;

        if (all < 0.0f) {
            Swap(&from, &to);
            all = -all;
        }
        low = min->z - from->z;
        high = max->z - from->z;
        if (low > all || high < 0.0f) {
            return 0;
        }
        if (low < 0.0f) {
            low = 0.0f;
        }
        if (high > all) {
            high = all;
        }
        PSVECSubtract(to, from, &way);
        PSVECScale(&way, &part, high / way.z);
        PSVECAdd(from, &part, to);
        PSVECScale(&way, &part, low / way.z);
        PSVECAdd(from, &part, from);
    }
    return 1;
}

/* Finds the pieces in a ground's cells. */
static void CutLine(Ground* ground, s32 map) {
    GroundCell* cell;
    s32 countX;
    s32 countY;
    s32 countZ;
    s32 x;
    s32 y;
    s32 z;
    s32 nextX;
    s32 nextY;
    s32 nextZ;
    s32 number;
    Vec4 from;
    Vec4 to;
    Vec4 min;
    Vec4 max;
    f32 sizeX, sizeY, sizeZ, lowX, lowY, lowZ;

    sLine.mCounts[map] = 0;
    sizeX = ground->mSizeX;
    sizeY = ground->mSizeY;
    sizeZ = ground->mSizeZ;
    lowX = ground->mX;
    lowY = ground->mY;
    lowZ = ground->mZ;
    countX = ground->mCountX;
    countY = ground->mCountY;
    countZ = ground->mCountZ;
    min.x = lowX + 1.0f;
    min.y = lowY + 1.0f;
    min.z = lowZ + 1.0f;
    max.x = sizeX * countX + lowX - 1.0f;
    max.y = sizeY * countY + lowY - 1.0f;
    max.z = sizeZ * countZ + lowZ - 1.0f;
    if (!ClipLine(&min, &max, &from, &to)) {
        return;
    }
    x = (from.x - lowX) / sizeX;
    z = (from.z - lowZ) / sizeZ;
    y = (from.y - lowY) / sizeY;
    number = x + countX * z + countZ * (y * countX);
    if (number < 0 || number >= ground->mCellCount) {
        return;
    }
    while (1) {
        cell = &ground->mCells[x + countX * z + countZ * (y * countX)];
        min.x = x * sizeX + lowX - 1.0f;
        max.x = min.x + sizeX + 2.0f;
        min.y = y * sizeY + lowY - 1.0f;
        max.y = min.y + sizeY + 2.0f;
        min.z = z * sizeZ + lowZ - 1.0f;
        max.z = min.z + sizeZ + 2.0f;
        if (!ClipLine(&min, &max, &from, &to)) {
            break;
        }
        if (cell->mWallCount != 0 || cell->mWallCount2 != 0 || cell->mFloorCount != 0 || cell->mFloorCount2 != 0) {
            number = sLine.mFirst + sLine.mCounts[map];
            if (number == kMostPieces) {
                break;
            }
            sLine.mPieces[number].mFrom.x = from.x - cell->mX;
            sLine.mPieces[number].mFrom.y = from.y - cell->mY;
            sLine.mPieces[number].mFrom.z = from.z - cell->mZ;
            sLine.mPieces[number].mTo.x = to.x - cell->mX;
            sLine.mPieces[number].mTo.y = to.y - cell->mY;
            sLine.mPieces[number].mTo.z = to.z - cell->mZ;
            SortCorners(&sLine.mPieces[number].mMin, &sLine.mPieces[number].mMax, &sLine.mPieces[number].mFrom, &sLine.mPieces[number].mTo);
            sLine.mPieces[number].mCell = cell;
            sLine.mCounts[map]++;
        }
        nextX = (to.x - lowX) / sizeX;
        nextZ = (to.z - lowZ) / sizeZ;
        nextY = (to.y - lowY) / sizeY;
        if (x == nextX && y == nextY && z == nextZ) {
            break;
        }
        if (nextX < 0 || nextX >= countX || nextY < 0 || nextY >= countY || nextZ < 0 || nextZ >= countZ) {
            break;
        }
        x = nextX;
        y = nextY;
        z = nextZ;
    }
    sLine.mFirst += sLine.mCounts[map];
}

/* Looks for a cell's walls in the way of a piece of the line. mask: those with one of these flags don't count. second: on the second list.
   1: one is nearer than hit, which it becomes. */
static u8 PieceMeetWalls(LineHit* hit, LinePiece* piece, s32 mask, u8 second) {
    s32 i;
    s32 k;
    GroundCell* cell;
    GroundPart* part;
    Vec4* to;
    u8 found;
    s32 left;
    GroundPoint* point;
    s32 count;
    Vec4 way;
    Vec4 a;
    Vec4 b;
    Vec4 at;
    Vec4 toPart;
    Vec4 fromPart;
    f32 distance, bottom, top, sideFrom, sideA, sideB, dx, dz, share, sideTo;

    cell = piece->mCell;
    if (second) {
        count = cell->mWallCount2;
        part = cell->mWalls2;
    } else {
        count = cell->mWallCount;
        part = cell->mWalls;
    }
    if (count <= 0) {
        return 0;
    }
    found = 0;
    to = &piece->mTo;
    PSVECSubtract(to, &piece->mFrom, &way);
    for (i = 0; i < count; i++, part++) {
        if (part->mFlags & mask) {
            continue;
        }
        if (part->mMin[0] > piece->mMax.x || part->mMin[1] > piece->mMax.y || part->mMin[2] > piece->mMax.z
            || part->mMax[0] < piece->mMin.x || part->mMax[1] < piece->mMin.y || part->mMax[2] < piece->mMin.z) {
            continue;
        }
        left = part->mPointCount - 1;
        point = part->mPoints;
        for (k = 0; k < left; k++) {
            ShortToFloat(&point->x, &a.x);
            ShortToFloat(&point->y, &a.y);
            ShortToFloat(&point->z, &a.z);
            ShortToFloat(&point->w, &a.w);
            point++;
            ShortToFloat(&point->x, &b.x);
            ShortToFloat(&point->y, &b.y);
            ShortToFloat(&point->z, &b.z);
            ShortToFloat(&point->w, &b.w);
            sideA = way.z * (a.x - piece->mFrom.x) - way.x * (a.z - piece->mFrom.z);
            sideB = way.z * (b.x - piece->mFrom.x) - way.x * (b.z - piece->mFrom.z);
            if (sideA * sideB > 0.0f) {
                continue;
            }
            dx = b.x - a.x;
            dz = b.z - a.z;
            sideFrom = dz * (piece->mFrom.x - a.x) - dx * (piece->mFrom.z - a.z);
            sideTo = dz * (to->x - a.x) - dx * (to->z - a.z);
            if (sideFrom * sideTo > 0.0f) {
                continue;
            }
            if (sideFrom == sideTo || sideA == sideB) {
                continue;
            }
            share = sideFrom / (sideFrom - sideTo);
            PSVECScale(to, &toPart, share);
            PSVECScale(&piece->mFrom, &fromPart, 1.0f - share);
            PSVECAdd(&toPart, &fromPart, &at);
            share = sideA / (sideA - sideB);
            bottom = b.y * share + a.y * (1.0f - share);
            if (bottom > at.y) {
                continue;
            }
            top = b.w * share + a.w * (1.0f - share);
            if (top + bottom < at.y) {
                continue;
            }
            distance = PSVECSquareDistance(&at, &piece->mFrom);
            if (distance >= hit->mDistance) {
                continue;
            }
            sLine.mHits++;
            hit->mAt = at;
            hit->mDistance = distance;
            hit->mSort = kHitWall;
            hit->mCell = cell;
            hit->mPart = part;
            hit->mPoint = k;
            found = 1;
        }
    }
    return found;
}

/* The same for floors. */
static u8 PieceMeetFloors(LineHit* hit, LinePiece* piece, s32 mask, u8 second) {
    GroundCell* cell;
    s32 count;
    GroundPart* part;
    Vec4* to;
    u8 found;
    s32 i;
    s32 k;
    s32 total;
    s32 each;
    GroundPoint* point;
    Vec4* corner;
    s32 j;
    Vec4 at;
    Vec4 corners[4];
    Vec4 toPart;
    Vec4 fromPart;
    Vec4 normal;
    Vec4 way;
    f32 share, sideFrom, distance, sideTo;

    cell = piece->mCell;
    if (second) {
        count = cell->mFloorCount2;
        part = cell->mFloors2;
    } else {
        count = cell->mFloorCount;
        part = cell->mFloors;
    }
    if (count <= 0) {
        return 0;
    }
    to = &piece->mTo;
    found = 0;
    for (i = 0; i < count; i++, part++) {
        if (part->mFlags & mask) {
            continue;
        }
        if (part->mMin[0] > piece->mMax.x || part->mMin[1] > piece->mMax.y || part->mMin[2] > piece->mMax.z
            || part->mMax[0] < piece->mMin.x || part->mMax[1] < piece->mMin.y || part->mMax[2] < piece->mMin.z) {
            continue;
        }
        total = part->mPointCount;
        each = part->mCorners;
        point = part->mPoints;
        for (k = 0; k < total; k += each) {
            corner = corners;
            for (j = 0; j < each; j++) {
                ShortToFloat(&point->x, &corner->x);
                ShortToFloat(&point->y, &corner->y);
                ShortToFloat(&point->z, &corner->z);
                ShortToFloat(&point->w, &corner->w);
                point++;
                corner++;
            }
            if (part->mFlags & 2) {
                sideFrom = piece->mFrom.y - corners[0].y;
                sideTo = to->y - corners[0].y;
            } else {
                normal.x = corners[0].w;
                normal.y = corners[1].w;
                normal.z = corners[2].w;
                PSVECSubtract(&piece->mFrom, &corners[0], &way);
                sideFrom = PSVECDotProduct(&way, &normal);
                PSVECSubtract(to, &corners[0], &way);
                sideTo = PSVECDotProduct(&way, &normal);
            }
            if (sideFrom * sideTo > 0.0f) {
                continue;
            }
            if (sideFrom == sideTo) {
                continue;
            }
            share = sideFrom / (sideFrom - sideTo);
            PSVECScale(to, &toPart, share);
            PSVECScale(&piece->mFrom, &fromPart, 1.0f - share);
            PSVECAdd(&toPart, &fromPart, &at);
            distance = PSVECSquareDistance(&at, &piece->mFrom);
            if (distance >= hit->mDistance) {
                continue;
            }
            if (part->mFlags & 1) {
                if ((at.x - corners[0].x) * (at.x - corners[2].x) > 0.0f) {
                    continue;
                }
                if ((at.z - corners[0].z) * (at.z - corners[2].z) > 0.0f) {
                    continue;
                }
            } else if (!IsInCorners(&at, each, corners)) {
                continue;
            }
            sLine.mHits++;
            hit->mAt = at;
            hit->mDistance = distance;
            hit->mSort = kHitFloor;
            hit->mCell = cell;
            hit->mPart = part;
            hit->mPoint = k;
            found = 1;
        }
    }
    return found;
}

/* The same for walls that move, with the whole line. */
static u8 MeetMovingWalls(LineHit* hit, MovingWall* part, s32 mask) {
    Vec4* from;
    Vec4* to;
    u8 found;
    Vec4 way;
    Vec4 min;
    Vec4 max;
    Vec4 a;
    Vec4 b;
    Vec4 at;
    Vec4 toPart;
    Vec4 fromPart;
    f32 sideA, sideB, share, sideFrom, sideTo, bottom, top, distance, dx, dz;

    to = &sLine.mTo;
    from = &sLine.mFrom;
    found = 0;
    PSVECSubtract(to, from, &way);
    SortCorners(&min, &max, from, to);
    mask |= 8;
    for (; part != NULL; part = part->mNext) {
        if (part->mFlags & mask) {
            continue;
        }
        if (part->mMin[0] > max.x || part->mMin[1] > max.y || part->mMin[2] > max.z || part->mMax[0] < min.x || part->mMax[1] < min.y
            || part->mMax[2] < min.z) {
            continue;
        }
        a.x = part->mFrom[0];
        a.y = part->mFrom[1];
        a.z = part->mFrom[2];
        a.w = part->mFrom[3];
        b.x = part->mTo[0];
        b.y = part->mTo[1];
        b.z = part->mTo[2];
        b.w = part->mTo[3];
        sideA = way.z * (a.x - from->x) - way.x * (a.z - from->z);
        sideB = way.z * (b.x - from->x) - way.x * (b.z - from->z);
        if (sideA * sideB >= 0.0f) {
            continue;
        }
        dx = b.x - a.x;
        dz = b.z - a.z;
        sideFrom = dz * (from->x - a.x) - dx * (from->z - a.z);
        sideTo = dz * (to->x - a.x) - dx * (to->z - a.z);
        if (sideFrom * sideTo >= 0.0f) {
            continue;
        }
        share = sideFrom / (sideFrom - sideTo);
        PSVECScale(to, &toPart, share);
        PSVECScale(from, &fromPart, 1.0f - share);
        PSVECAdd(&toPart, &fromPart, &at);
        share = sideA / (sideA - sideB);
        bottom = b.y * share + a.y * (1.0f - share);
        if (bottom > at.y) {
            continue;
        }
        top = b.w * share + a.w * (1.0f - share);
        top += bottom;
        if (top < at.y) {
            continue;
        }
        distance = PSVECSquareDistance(&at, from);
        if (distance >= hit->mDistance) {
            continue;
        }
        sLine.mHits++;
        hit->mAt = at;
        hit->mDistance = distance;
        hit->mSort = kHitWall | kHitMoves;
        hit->mCell = NULL;
        hit->mPart = part;
        hit->mPoint = 0;
        found = 1;
    }
    return found;
}

/* The same for floors that move. */
static u8 MeetMovingFloors(LineHit* hit, MovingFloor* part, s32 mask) {
    Vec4* from;
    Vec4* to;
    u8 found;
    s32 count;
    s32* point;
    s32 i;
    Vec4 corners[4];
    Vec4 min;
    Vec4 max;
    Vec4 at;
    Vec4 toPart;
    Vec4 fromPart;
    Vec4 normal;
    Vec4 way;
    f32 distance, sideFrom, sideTo, share;

    to = &sLine.mTo;
    found = 0;
    from = &sLine.mFrom;
    SortCorners(&min, &max, from, to);
    for (; part != NULL; part = part->mNext) {
        if (part->mFlags & mask) {
            continue;
        }
        if (part->mMin[0] > max.x || part->mMin[1] > max.y || part->mMin[2] > max.z || part->mMax[0] < min.x || part->mMax[1] < min.y
            || part->mMax[2] < min.z) {
            continue;
        }
        point = part->mPoints[0];
        count = part->mCorners;
        for (i = 0; i < count; i++) {
            corners[i].x = point[0];
            corners[i].y = point[1];
            corners[i].z = point[2];
            corners[i].w = point[3];
            point += 4;
        }
        if (part->mFlags & 2) {
            sideFrom = from->y - corners[0].y;
            sideTo = to->y - corners[0].y;
        } else {
            normal.x = corners[0].w;
            normal.y = corners[1].w;
            normal.z = corners[2].w;
            PSVECSubtract(from, &corners[0], &way);
            sideFrom = PSVECDotProduct(&way, &normal);
            PSVECSubtract(to, &corners[0], &way);
            sideTo = PSVECDotProduct(&way, &normal);
        }
        if (sideFrom * sideTo >= 0.0f) {
            continue;
        }
        share = sideFrom / (sideFrom - sideTo);
        PSVECScale(to, &toPart, share);
        PSVECScale(from, &fromPart, 1.0f - share);
        PSVECAdd(&toPart, &fromPart, &at);
        distance = PSVECSquareDistance(&at, from);
        if (distance >= hit->mDistance) {
            continue;
        }
        if (part->mFlags & 1) {
            if ((at.x - corners[0].x) * (at.x - corners[2].x) > 0.0f) {
                continue;
            }
            if ((at.z - corners[0].z) * (at.z - corners[2].z) > 0.0f) {
                continue;
            }
        } else if (!IsInCorners(&at, count, corners)) {
            continue;
        }
        sLine.mHits++;
        hit->mAt = at;
        hit->mDistance = distance;
        hit->mSort = kHitFloor | kHitMoves;
        hit->mCell = NULL;
        hit->mPart = part;
        hit->mPoint = 0;
        found = 1;
    }
    return found;
}

#define ABS_DIFFERENCE(a, b) ((a) - (b) < 0.0f ? -((a) - (b)) : (a) - (b))

/* What is between two points. grounds: whose; kinds: 1: floors, 2: those that move, 4: walls, 8: those that move, 0x40: the second lists only,
   0x80: them too; the masks: walls and floors with one of these flags don't count, 4: the second lists too.
   Walls and floors with 0x40000 count only if kinds has 0x100, walls with 0x80000 only if it has 0x200. */
s32 fn_7F10A700(u32 grounds, Vec4* from, Vec4* to, s32 kinds, s32 wallMask, s32 floorMask) {
    LineSearch* search;
    Maps* maps;
    s32 i;
    u8 onlySecond;
    u8 secondWalls;
    u8 secondFloors;
    s32 k;
    s32 number;
    s32 piece;
    u8 found;
    s32 left;           /* bits of the maps still to be cut through */
    s32 map;
    s32 bit;
    s32 count;
    Ground* ground;
    LineHit hit;
    GroundCell* cell;
    f32 distance;

    count = 0;
    sLine.mFrom = *from;
    sLine.mTo = *to;
    if (ABS_DIFFERENCE(from->x, to->x) < 0.01f && ABS_DIFFERENCE(from->y, to->y) < 0.01f && ABS_DIFFERENCE(from->z, to->z) < 0.01f) {
        return 0;
    }
    maps = fn_7F039A44();
    search = &sLine;
    search->mHit.mSort = 0;
    search->mHit.mDistance = 3.40282e38f;
    search->mHits = 0;
    search->mFirst = 0;
    if (kinds & 0x100) {
        wallMask &= ~0x40000;
        floorMask &= ~0x40000;
    } else {
        wallMask |= 0x40000;
        floorMask |= 0x40000;
    }
    wallMask = (u32)(kinds & 0x200 ? wallMask & ~0x80000 : wallMask | 0x80000);
    grounds = MapsJoined(grounds);
    left = grounds | MapsJoined(gShownGrounds);
    while (left != 0) {
        map = MapNumber(left);
        bit = MapBit(map);
        if (map >= 0 && map < maps->mWays->mGroundCount) {
            ground = &maps->mGrounds[map];
            if (ground->mCellCount != 0) {
                sLine.mMaps[count] = map;
                count++;
                CutLine(ground, map);
            }
        }
        left &= ~bit;
    }
    if (kinds & 0x40) {
        secondFloors = 1;
        secondWalls = 1;
        onlySecond = 1;
    } else {
        onlySecond = 0;
        secondWalls = (wallMask & 4 || kinds & 0x80) != 0;
        secondFloors = (floorMask & 4 || kinds & 0x80) != 0;
    }
    search->mFirst = i = 0;
    for (; i < count; i++) {
        number = sLine.mMaps[i];
        ground = &maps->mGrounds[number];
        for (k = 0; k < sLine.mCounts[number]; k++) {
            piece = search->mFirst + k;
            found = 0;
            hit.mDistance = 3.40282e38f;
            if (kinds & 4) {
                if (!onlySecond) {
                    found = PieceMeetWalls(&hit, &sLine.mPieces[piece], wallMask, 0);
                }
                if (secondWalls) {
                    found = PieceMeetWalls(&hit, &sLine.mPieces[piece], wallMask, 1) || found;
                }
            }
            if (kinds & 1) {
                if (!onlySecond) {
                    found = PieceMeetFloors(&hit, &sLine.mPieces[piece], floorMask, 0) || found;
                }
                if (secondFloors) {
                    found = PieceMeetFloors(&hit, &sLine.mPieces[piece], floorMask, 1) || found;
                }
            }
            if (found) {
                cell = sLine.mPieces[piece].mCell;
                hit.mAt.x += cell->mX;
                hit.mAt.y += cell->mY;
                hit.mAt.z += cell->mZ;
                distance = PSVECSquareDistance(from, &hit.mAt);
                if (distance < search->mHit.mDistance) {
                    sLine.mHit = hit;
                    sLine.mHit.mDistance = distance;
                    sLine.mHit.mMap = number;
                }
                break;
            }
        }
        search->mFirst += sLine.mCounts[number];
        if (kinds & 8 && ground->mMoving->mWallCount != 0) {
            MeetMovingWalls(&sLine.mHit, ground->mMoving->mWalls, wallMask);
        }
        if (kinds & 2 && ground->mMoving->mFloorCount != 0) {
            MeetMovingFloors(&sLine.mHit, ground->mMoving->mFloors, floorMask);
        }
    }
    return search->mHit.mSort & 3;
}

/* The same for one wall. */
s32 fn_7F10ACDC(ControlWall* wall, Vec4* from, Vec4* to) {
    s32 ends[2][4];

    if (ABS_DIFFERENCE(from->x, to->x) < 0.1f && ABS_DIFFERENCE(from->y, to->y) < 0.1f && ABS_DIFFERENCE(from->z, to->z) < 0.1f) {
        return 0;
    }
    sLine.mFrom = *from;
    sLine.mTo = *to;
    sLine.mHit.mSort = 0;
    sLine.mHit.mDistance = 3.40282e38f;
    sLine.mHits = 0;
    ends[0][0] = wall->x0;
    ends[0][1] = wall->y0;
    ends[0][2] = wall->z0;
    ends[0][3] = wall->mNormalX;
    ends[1][0] = wall->x1;
    ends[1][1] = wall->y1;
    ends[1][2] = wall->z1;
    ends[1][3] = wall->mNormalZ;
    sWall.mRiders = NULL;
    fn_7F10BB20(&sWall, ends[0], ends[1]);
    sWall.mSort = 2;
    sWall.x14_ = -1;
    sWall.mNumber = 0;
    sWall.mMap = 0;
    sWall.mNext = NULL;
    sWall.mFlags = 0;
    MeetMovingWalls(&sLine.mHit, &sWall, 0);
    return sLine.mHits;
}

/* The wall or floor that was met. kinds: its flags, or NULL. */
void fn_7F10AEFC(ControlWall* to, s32* kinds) {
    if (sLine.mHit.mSort == 0) {
        return;
    }
    if (kinds != NULL) {
        *kinds = fn_7F10B6F4();
    }
    to->mFlags = fn_7F10B6F4();
    if (sLine.mHit.mSort & kHitWall) {
        to->mIsFloor = 0;
    } else {
        to->mIsFloor = 1;
    }
    if (sLine.mHit.mSort & kHitMoves) {
        if (sLine.mHit.mSort & kHitWall) {
            MovingWall* wall = sLine.mHit.mPart;

            to->mMoving = wall;
            to->x0 = wall->mFrom[0];
            to->y0 = wall->mFrom[1];
            to->z0 = wall->mFrom[2];
            to->mNormalX = wall->mFrom[3];
            to->x1 = wall->mTo[0];
            to->y1 = wall->mTo[1];
            to->z1 = wall->mTo[2];
            to->mNormalZ = wall->mTo[3];
        } else {
            MovingFloor* floor = sLine.mHit.mPart;

            to->mMoving = floor;
            to->x0 = floor->mPoints[0][0];
            to->y0 = floor->mPoints[0][1];
            to->z0 = floor->mPoints[0][2];
            to->mNormalX = floor->mPoints[0][3];
            to->x1 = floor->mPoints[1][0];
            to->y1 = floor->mPoints[1][1];
            to->z1 = floor->mPoints[1][2];
            to->mNormalZ = floor->mPoints[1][3];
            /* these are the first two again: a bug, it seems */
            to->x2 = floor->mPoints[0][0];
            to->y2 = floor->mPoints[0][1];
            to->z2 = floor->mPoints[0][2];
            to->mNormalY = floor->mPoints[0][3];
            to->x3 = floor->mPoints[1][0];
            to->y3 = floor->mPoints[1][1];
            to->z3 = floor->mPoints[1][2];
            to->mCorners = floor->mCorners;
        }
    } else if (sLine.mHit.mSort & kHitWall) {
        GroundPart* part = sLine.mHit.mPart;
        GroundPoint* point = &part->mPoints[sLine.mHit.mPoint];

        to->mMoving = NULL;
        to->x0 = point[0].x + sLine.mHit.mCell->mX;
        to->y0 = point[0].y + sLine.mHit.mCell->mY;
        to->z0 = point[0].z + sLine.mHit.mCell->mZ;
        to->mNormalX = point[0].w;
        to->x1 = point[1].x + sLine.mHit.mCell->mX;
        to->y1 = point[1].y + sLine.mHit.mCell->mY;
        to->z1 = point[1].z + sLine.mHit.mCell->mZ;
        to->mNormalZ = point[1].w;
    } else {
        GroundPart* part = sLine.mHit.mPart;
        GroundPoint* point = &part->mPoints[sLine.mHit.mPoint];
        f32 old;

        to->mMoving = NULL;
        to->x0 = point[0].x + sLine.mHit.mCell->mX;
        to->y0 = point[0].y + sLine.mHit.mCell->mY;
        to->z0 = point[0].z + sLine.mHit.mCell->mZ;
        to->mNormalX = point[0].w;
        to->x1 = point[1].x + sLine.mHit.mCell->mX;
        to->y1 = point[1].y + sLine.mHit.mCell->mY;
        to->z1 = point[1].z + sLine.mHit.mCell->mZ;
        to->mNormalZ = point[1].w;
        to->x2 = point[2].x + sLine.mHit.mCell->mX;
        to->y2 = point[2].y + sLine.mHit.mCell->mY;
        to->z2 = point[2].z + sLine.mHit.mCell->mZ;
        to->mNormalY = point[2].w;
        old = to->mNormalZ;
        to->mNormalZ = to->mNormalY;
        to->mNormalY = old;
        if ((to->mCorners = ((GroundPart*)sLine.mHit.mPart)->mCorners) != 3.0f) {
            to->x3 = point[3].x + sLine.mHit.mCell->mX;
            to->y3 = point[3].y + sLine.mHit.mCell->mY;
            to->z3 = point[3].z + sLine.mHit.mCell->mZ;
        }
    }
}

/* Where it was met, seen from the line's first point, */
void fn_7F10B688(Vec4* to) {
    fn_7F10B6C8(to);
    PSVECSubtract(to, &sLine.mFrom, to);
}

/* and the place itself. */
void fn_7F10B6C8(Vec4* to) {
    *to = sLine.mHit.mAt;
}

/* Its flags. */
s32 fn_7F10B6F4(void) {
    if (sLine.mHit.mSort & kHitMoves) {
        if (sLine.mHit.mSort & kHitFloor) {
            return ((MovingFloor*)sLine.mHit.mPart)->mFlags;
        }
        return ((MovingWall*)sLine.mHit.mPart)->mFlags;
    }
    return ((GroundPart*)sLine.mHit.mPart)->mFlags;
}

s32 fn_7F10B734(void) {
    return sLine.mHit.mSort;
}

/* The same functions for the rest of the game. */
s32 fn_7F10B744(u32 grounds, const Vec4* from, const Vec4* to, s32 kinds, s32 wallMask, s32 floorMask) {
    return fn_7F10A700(grounds, (Vec4*)from, (Vec4*)to, kinds, wallMask, floorMask);
}

s32 fn_7F10B764(void* wall, const Vec4* from, const Vec4* to) {
    return fn_7F10ACDC(wall, (Vec4*)from, (Vec4*)to);
}

void fn_7F10B784(ControlWall* wall, s32* kinds) {
    fn_7F10AEFC(wall, kinds);
}

void fn_7F10B7A4(Vec4* to) {
    fn_7F10B688(to);
}

void fn_7F10B7C4(Vec4* to) {
    fn_7F10B6C8(to);
}

s32 fn_7F10B7E4(void) {
    return fn_7F10B734() & 3;
}
