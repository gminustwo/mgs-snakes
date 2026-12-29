#include "Engine/Matrix.h"
#include "Game/Ground.h"
#include "Game/Map.h"
#include "Game/MapLoad.h"
#include "Game/Walls.h"

/* The two walls nearest to a point, of the grounds and of the things that move on them, and how to get away from them. */

typedef struct WallNear {
    Vec4 mWay;                      /* 0x00  from the point to the nearest place of the wall; y: 0 */
    u8 mIsEnd;                      /* 0x10  that is one of its ends */
    f32 mDistance;                  /* 0x14  squared until all are found */
} WallNear;
CHECK_SIZEOF(WallNear, 0x18);

enum { kSortWall = 1, kSortMoves = 4 };

typedef struct WallSource {
    s32 mSort;                      /* 0x0  kSort... */
    void* mPart;                    /* 0x4  a GroundPart or a MovingWall */
    GroundCell* mCell;              /* 0x8  NULL: it moves */
    GroundPoint* mPoints;           /* 0xC  its two ends */
} WallSource;

typedef struct WallSearch {
    s32 mCells[256];                /* 0x000  the numbers of the cells to look at */
    s32 mCount;                     /* 0x400 */
    WallNear mNear[2];              /* 0x404  the nearer one first */
    WallSource mSources[2];         /* 0x434 */
    Vec4 mPush;                     /* 0x454 */
} WallSearch;
CHECK_SIZEOF(WallSearch, 0x464);

static WallSearch sSearch;

void fn_7F108740(Vec4* to);

/* line: a wall's ends, w: its height there. Which of the two nearest it is now, -1: neither. */
static s32 WallCompare(Vec4* line, Vec4* at) {
    WallNear near;
    f32 along[2];
    f32 way[2];
    f32 part;
    f32 length;
    f32 bottom;

    along[0] = line[1].x - line[0].x;
    along[1] = line[1].z - line[0].z;
    way[0] = at->x - line[0].x;
    way[1] = at->z - line[0].z;
    part = fn_7F114F00(along, way);
    if (part <= 0.0f) {
        PSVECSubtract(&line[0], at, &near.mWay);
        near.mIsEnd = 1;
        part = 0.0f;
    } else {
        length = fn_7F114F1C(along);
        if (length == 0.0f) {
            return -1;
        }
        part = part / length;
        if (part > 1.0f) {
            PSVECSubtract(&line[1], at, &near.mWay);
            near.mIsEnd = 1;
            part = 1.0f;
        } else {
            near.mIsEnd = 0;
            near.mWay.x = along[0] * part - way[0];
            near.mWay.z = along[1] * part - way[1];
        }
    }
    near.mDistance = near.mWay.x * near.mWay.x + near.mWay.z * near.mWay.z;
    if (near.mDistance >= sSearch.mNear[1].mDistance) {
        return -1;
    }
    bottom = line[0].y + part * (line[1].y - line[0].y);
    if (at->y < bottom) {
        return -1;
    }
    if (at->y > bottom + (line[0].w + part * (line[1].w - line[0].w))) {
        return -1;
    }
    if (near.mDistance < sSearch.mNear[0].mDistance) {
        sSearch.mNear[1] = sSearch.mNear[0];
        sSearch.mNear[0] = near;
        sSearch.mSources[1] = sSearch.mSources[0];
        sSearch.mCount++;
        return 0;
    }
    if ((s32)near.mWay.x == (s32)sSearch.mNear[0].mWay.x && (s32)near.mWay.z == (s32)sSearch.mNear[0].mWay.z) {
        return -1;
    }
    sSearch.mNear[1] = near;
    sSearch.mCount++;
    return 1;
}

static void CellFindWalls(GroundCell* cell, GroundPart* part, s32 count, Vec4* from, s32 mask, s32 radius) {
    Vec4 line[2];
    Vec4 at;
    f32 lowX, lowY, lowZ, highX, highY, highZ;

    at.x = from->x - cell->mX;
    at.y = from->y - cell->mY;
    at.z = from->z - cell->mZ;
    lowX = at.x - radius;
    lowY = at.y - radius;
    lowZ = at.z - radius;
    highX = at.x + radius;
    highY = at.y + radius;
    highZ = at.z + radius;
    for (; count > 0; count--, part++) {
        s32 left;
        GroundPoint* point;
        s32 i;

        if (part->mFlags & mask) {
            continue;
        }
        if (part->mMin[0] > highX || part->mMax[0] < lowX || part->mMin[1] > highY || part->mMax[1] < lowY || part->mMin[2] > highZ
            || part->mMax[2] < lowZ) {
            continue;
        }
        left = part->mPointCount - 1;
        point = part->mPoints;
        for (i = 0; i < left; i++) {
            s32 which;

            ShortToFloat(&point->x, &line[0].x);
            ShortToFloat(&point->y, &line[0].y);
            ShortToFloat(&point->z, &line[0].z);
            ShortToFloat(&point->w, &line[0].w);
            point++;
            ShortToFloat(&point->x, &line[1].x);
            ShortToFloat(&point->y, &line[1].y);
            ShortToFloat(&point->z, &line[1].z);
            ShortToFloat(&point->w, &line[1].w);
            which = WallCompare(line, &at);
            if (which >= 0) {
                sSearch.mSources[which].mSort = kSortWall;
                sSearch.mSources[which].mPart = part;
                sSearch.mSources[which].mCell = cell;
                sSearch.mSources[which].mPoints = point - 1;
            }
        }
    }
}

static void MovingFindWalls(MovingWall* wall, Vec4* at, s32 mask, s32 radius) {
    f32 lowX = at->x - radius;
    f32 lowY = at->y - radius;
    f32 lowZ = at->z - radius;
    f32 highX = at->x + radius;
    f32 highY = at->y + radius;
    f32 highZ = at->z + radius;

    mask |= 8;
    for (; wall != NULL; wall = wall->mNext) {
        Vec4 line[2];
        s32 which;

        if (wall->mFlags & mask) {
            continue;
        }
        if (wall->mMin[0] > highX || wall->mMax[0] < lowX || wall->mMin[1] > highY || wall->mMax[1] < lowY || wall->mMin[2] > highZ
            || wall->mMax[2] < lowZ) {
            continue;
        }
        line[0].x = wall->mFrom[0];
        line[0].y = wall->mFrom[1];
        line[0].z = wall->mFrom[2];
        line[0].w = wall->mFrom[3];
        line[1].x = wall->mTo[0];
        line[1].y = wall->mTo[1];
        line[1].z = wall->mTo[2];
        line[1].w = wall->mTo[3];
        which = WallCompare(line, at);
        if (which >= 0) {
            sSearch.mSources[which].mSort = kSortWall | kSortMoves;
            sSearch.mSources[which].mPart = wall;
            sSearch.mSources[which].mCell = NULL;
            sSearch.mSources[which].mPoints = NULL;
        }
    }
}

/* Lists the cells with walls around a point; how many. Not all: those of its own layer only. */
static s32 CellsAround(Ground* ground, const Vec4* at, s32 radius, s32 all) {
    s32 x0;
    s32 x1;
    s32 x;
    s32 z0;
    s32 low;
    s32 z1;
    s32 countX;
    s32 size;
    s32 countY;
    s32 countZ;
    s32 y0;
    s32 z;
    s32 y;
    s32 y1;
    s32 count;

    countX = ground->mCountX;
    countZ = ground->mCountZ;
    countY = ground->mCountY;
    low = ground->mX;
    size = ground->mSizeX;
    x0 = ((s32)at->x - radius - low) / size;
    x1 = ((s32)at->x + radius - low) / size;
    if (x0 < 0) {
        x0 = 0;
    }
    if (x1 >= countX) {
        x1 = countX - 1;
    }
    z0 = ((s32)at->z - radius - ground->mZ) / ground->mSizeZ;
    z1 = ((s32)at->z + radius - ground->mZ) / ground->mSizeZ;
    if (z0 < 0) {
        z0 = 0;
    }
    if (z1 >= countZ) {
        z1 = countZ - 1;
    }
    low = ground->mY;
    size = ground->mSizeY;
    if (all == 0) {
        y1 = y0 = ((s32)at->y - low) / size;
    } else {
        y0 = ((s32)at->y - radius - low) / size;
        y1 = ((s32)at->y + radius - low) / size;
    }
    if (y0 < 0) {
        y0 = 0;
    }
    if (y1 >= countY) {
        y1 = countY - 1;
    }
    count = 0;
    for (y = y0; y <= y1; y++) {
        for (z = z0; z <= z1; z++) {
            for (x = x0; x <= x1; x++) {
                s32 number = x + z * countX + countZ * (y * countX);

                if (number >= 0 && number < ground->mCellCount && ground->mCells[number].mWallCount != 0) {
                    sSearch.mCells[count] = number;
                    count++;
                }
            }
        }
        if (all == 0) {
            break;
        }
    }
    return count;
}

static s32 SourceToWall(ControlWall* to, GroundCell* cell, GroundPoint* points) {
    if (cell == NULL || points == NULL) {
        return -1;
    }
    to->x0 = points[0].x + cell->mX;
    to->y0 = points[0].y + cell->mY;
    to->z0 = points[0].z + cell->mZ;
    ShortToFloat(&points[0].w, &to->mNormalX);
    to->x1 = points[1].x + cell->mX;
    to->y1 = points[1].y + cell->mY;
    to->z1 = points[1].z + cell->mZ;
    ShortToFloat(&points[1].w, &to->mNormalZ);
    return 0;
}

static void MovingToWall(ControlWall* to, MovingWall* wall) {
    to->x0 = wall->mFrom[0];
    to->y0 = wall->mFrom[1];
    to->z0 = wall->mFrom[2];
    to->mNormalX = wall->mFrom[3];
    to->x1 = wall->mTo[0];
    to->y1 = wall->mTo[1];
    to->z1 = wall->mTo[2];
    to->mNormalZ = wall->mTo[3];
}

static void SourcesFlags(s32* flags) {
    s32 i;

    for (i = 0; i < sSearch.mCount; i++) {
        if (sSearch.mSources[i].mSort & kSortMoves) {
            flags[i] = ((MovingWall*)sSearch.mSources[i].mPart)->mFlags;
        } else {
            flags[i] = ((GroundPart*)sSearch.mSources[i].mPart)->mFlags;
        }
    }
}

/* How many walls are nearer than radius, up to two. kinds: 4: the maps' walls, 8: those that move, 0x40: the second lists only, 0x80: them
   too. mask: walls with one of these flags don't count. keep: how far fn_7F108740 wants it to stay from them. */
s32 fn_7F1081A8(u32 map, Vec4* at, s32 radius, s32 kinds, s32 mask, s32 keep) {
    f32 most = radius * radius;
    Maps* maps = fn_7F039A44();
    u8 onlySecond;
    u8 second;

    sSearch.mNear[0].mDistance = most;
    sSearch.mCount = 0;
    sSearch.mNear[1].mDistance = most;
    if (kinds & 0x40) {
        second = 1;
        onlySecond = 1;
    } else {
        onlySecond = 0;
        second = mask & 4 || kinds & 0x80;
    }
    mask = kinds & 0x100 ? mask & ~0x40000 : mask | 0x40000;
    mask = (u32)(kinds & 0x200 ? mask & ~0x80000 : mask | 0x80000);
    map = MapsJoined(map);
    while (map != 0) {
        s32 number = MapNumber(map);

        map &= ~MapBit(number);
        if (number >= 0 && number < maps->mWays->mGroundCount) {
            Ground* ground = &maps->mWays->mGrounds[number];

            if (ground->mCellCount != 0) {
                if (kinds & 4) {
                    s32 count = CellsAround(ground, at, radius, 0);
                    s32 i;

                    for (i = 0; i < count; i++) {
                        GroundCell* cell = &ground->mCells[sSearch.mCells[i]];

                        if (!onlySecond && cell->mWallCount != 0) {
                            CellFindWalls(cell, cell->mWalls, cell->mWallCount, at, mask, radius);
                        }
                        if (second && cell->mWallCount2 != 0) {
                            CellFindWalls(cell, cell->mWalls2, cell->mWallCount2, at, mask, radius);
                        }
                    }
                }
                if (kinds & 8 && ground->mMoving->mWallCount != 0) {
                    MovingFindWalls(ground->mMoving->mWalls, at, mask, radius);
                }
            }
        }
    }
    sSearch.mNear[0].mWay.y = 0.0f;
    sSearch.mNear[1].mWay.y = 0.0f;
    if (sSearch.mCount > 2) {
        sSearch.mCount = 2;
    }
    if (sSearch.mCount != 0) {
        f32 part;

        sSearch.mNear[0].mDistance = SqrtAbs(sSearch.mNear[0].mDistance);
        if (sSearch.mNear[0].mDistance == 0.0f) {
            sSearch.mNear[0].mDistance = 0.000001f;
        }
        part = 1.0f - keep / sSearch.mNear[0].mDistance;
        if (part < 0.0f) {
            f32 first[2];

            first[0] = sSearch.mNear[0].mWay.x * part;
            first[1] = sSearch.mNear[0].mWay.z * part;
            if (sSearch.mCount == 2) {
                sSearch.mNear[1].mDistance = SqrtAbs(sSearch.mNear[1].mDistance);
                part = 1.0f - keep / sSearch.mNear[1].mDistance;
                if (part < 0.0f) {
                    f32 next[2];
                    f32 dot;
                    f32 nextLength;

                    next[0] = sSearch.mNear[1].mWay.x * part;
                    next[1] = sSearch.mNear[1].mWay.z * part;
                    dot = fn_7F114F00(first, next);
                    nextLength = fn_7F114F1C(next);
                    if (nextLength > dot) {
                        /* away from both: where the two lines meet */
                        f32 firstLength = fn_7F114F1C(first);
                        f32 cross = fn_7F114F34(first, next);

                        if (cross == 0.0f) {
                            cross = 0.000001f;
                        }
                        cross = 1.0f / cross;
                        sSearch.mPush.x = cross * (firstLength * next[1] - nextLength * first[1]);
                        sSearch.mPush.y = 0.0f;
                        sSearch.mPush.z = cross * (nextLength * first[0] - firstLength * next[0]);
                        sSearch.mPush.w = 0.0f;
                        return sSearch.mCount;
                    }
                }
            }
            sSearch.mPush.x = first[0];
            sSearch.mPush.y = 0.0f;
            sSearch.mPush.z = first[1];
            sSearch.mPush.w = 0.0f;
            return sSearch.mCount;
        }
    }
    sSearch.mPush.x = 0.0f;
    sSearch.mPush.y = 0.0f;
    sSearch.mPush.z = 0.0f;
    sSearch.mPush.w = 0.0f;
    return sSearch.mCount;
}

/* The walls found. */
void fn_7F108634(ControlWall* walls, s32* flags) {
    s32 i;

    for (i = 0; i < sSearch.mCount; i++) {
        if (sSearch.mSources[i].mSort & kSortMoves) {
            MovingToWall(&walls[i], sSearch.mSources[i].mPart);
            walls[i].mMoving = sSearch.mSources[i].mPart;
        } else {
            SourceToWall(&walls[i], sSearch.mSources[i].mCell, sSearch.mSources[i].mPoints);
        }
        walls[i].mIsFloor = 0;
    }
    if (flags != NULL) {
        SourcesFlags(flags);
    }
}

/* The ways to them, */
void fn_7F1086D8(Vec4* ways) {
    ways[0] = sSearch.mNear[0].mWay;
    ways[1] = sSearch.mNear[1].mWay;
}

/* whether those lead to one of their ends, */
void fn_7F108724(u8* isEnd) {
    isEnd[0] = sSearch.mNear[0].mIsEnd;
    isEnd[1] = sSearch.mNear[1].mIsEnd;
}

/* and what moves the point as far away from them as fn_7F1081A8 was asked to. */
void fn_7F108740(Vec4* to) {
    *to = sSearch.mPush;
}

/* The numbers of a ground's cells with walls around a point, up and down as well. */
s32* fn_7F10876C(Ground* ground, const Vec4* at, s32 radius, s32* count) {
    *count = 0;
    if (ground->mCellCount != 0) {
        *count = CellsAround(ground, at, radius, 1);
    }
    return sSearch.mCells;
}
