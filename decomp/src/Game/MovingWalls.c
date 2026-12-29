#include "Engine/Matrix.h"
#include "Engine/Memory.h"
#include "Engine/ObjectDraw.h"
#include "Engine/Transform.h"
#include "Engine/Vector.h"
#include "Game/Control.h"
#include "Game/Ground.h"
#include "Game/MovingWalls.h"
#include "Game/Walls.h"
#include "Runtime/String.h"

/* Walls and floors that things bring along: made, moved and turned with what rides on them. Whole millimeters. */

#define INTS(p) (*(Ints4*)(p))

Rider* RiderAdd(void* thing, Rider* rider, RiderFunc func, void* self, s32 value) {
    MovingWall* wall = thing;

    rider->mFunc = func;
    rider->mSelf = self;
    rider->mValue = value;
    if (wall == NULL) {
        return rider;
    }
    if (wall->mSort != 2) {
        MovingFloor* floor = (MovingFloor*)wall;
        Rider* next = floor->mRiders;

        floor->mRiders = rider;
        rider->mNext = next;
    } else {
        Rider* next = wall->mRiders;

        wall->mRiders = rider;
        rider->mNext = next;
    }
    return rider;
}

void RiderRemove(void* thing, Rider* rider) {
    MovingWall* wall = thing;
    MovingFloor* floor;
    Rider* at;
    Rider* before;
    s32 isFloor;

    if (wall == NULL) {
        return;
    }
    if (wall->mSort != 2) {
        floor = (MovingFloor*)wall;
        isFloor = 1;
        at = floor->mRiders;
    } else {
        at = wall->mRiders;
        floor = NULL;
        isFloor = 0;
    }
    before = NULL;
    while (at != NULL) {
        if (at == rider) {
            if (before == NULL) {
                if (!isFloor) {
                    wall->mRiders = at->mNext;
                } else {
                    floor->mRiders = at->mNext;
                }
            } else {
                before->mNext = at->mNext;
            }
            return;
        }
        before = at;
        at = at->mNext;
    }
}

static void RidersTell(void* thing, Rider* rider, s32 what) {
    while (rider != NULL) {
        rider->mFunc(thing, rider->mSelf, rider->mValue, what);
        rider = rider->mNext;
    }
}

void WallTellRiders(MovingWall* wall, s32 what) {
    RidersTell(wall, wall->mRiders, what);
}

void FloorTellRiders(MovingFloor* floor, s32 what) {
    RidersTell(floor, floor->mRiders, what | 1);
}

/* w stays a's. */
static void CornerAdd(s32* to, const s32* a, const s32* b) {
    to[0] = a[0] + b[0];
    to[1] = a[1] + b[1];
    to[2] = a[2] + b[2];
    to[3] = a[3];
}

void fn_7F10B9D8(MovingWall* wall) {
    INTS(wall->mStart[0]) = INTS(wall->mFrom);
    INTS(wall->mStart[1]) = INTS(wall->mTo);
    wall->mMatrix = kIdentity;
    wall->mBefore = kIdentity;
}

static s32 Least(s32 a, s32 b);
static s32 Most(s32 a, s32 b);

/* The end with the smaller x (or z) comes first. */
void fn_7F10BB20(MovingWall* wall, s32* from, s32* to) {
    Vec4 place;

    if (wall == NULL) {
        return;
    }
    if (from[0] == to[0]) {
        if (from[2] < to[2]) {
            INTS(wall->mFrom) = INTS(from);
            INTS(wall->mTo) = INTS(to);
        } else {
            INTS(wall->mFrom) = INTS(to);
            INTS(wall->mTo) = INTS(from);
        }
    } else if (from[0] < to[0]) {
        INTS(wall->mFrom) = INTS(from);
        INTS(wall->mTo) = INTS(to);
    } else {
        INTS(wall->mFrom) = INTS(to);
        INTS(wall->mTo) = INTS(from);
    }
    wall->mMin[0] = Least(from[0], to[0]);
    wall->mMin[1] = Least(from[1], to[1]);
    wall->mMin[2] = Least(from[2], to[2]);
    wall->mMax[0] = Most(from[0], to[0]);
    wall->mMax[1] = Most(from[1] + from[3], to[1] + to[3]);
    wall->mMax[2] = Most(from[2], to[2]);
    wall->mBefore.mRow[3].x = wall->mMatrix.mRow[3].x;
    wall->mBefore.mRow[3].y = wall->mMatrix.mRow[3].y;
    wall->mBefore.mRow[3].z = wall->mMatrix.mRow[3].z;
    place.x = from[0] - wall->mStart[0][0];
    place.y = from[1] - wall->mStart[0][1];
    place.z = from[2] - wall->mStart[0][2];
    MatrixSetPlace(&place, &wall->mMatrix);
    RidersTell(wall, wall->mRiders, 0);
}

static s32 Most(s32 a, s32 b) {
    return a > b ? a : b;
}

static s32 Least(s32 a, s32 b) {
    return a < b ? a : b;
}

void WallTurn(MovingWall* wall, s32* middle, Angles* angles) {
    Vec4 points[2];
    Ints4 ends[2];
    Vec4 at;
    Angles turn;

    if (wall == NULL) {
        return;
    }
    turn = gNoAngles;
    turn.y = angles->y;
    IntsToFloats(middle, &at.x, 3);
    IntsToFloats(&wall->mStart[0][0], &points[0].x, 8);
    PSVEC4Subtract(&points[0], &at, &points[0]);
    PSVEC4Subtract(&points[1], &at, &points[1]);
    TransformMake(&at, &turn);
    TransformPoints(points, points, 2);
    FloatsToInts(&points[0].x, &ends[0].x, 7);
    ends[0].w = wall->mStart[0][3];
    ends[1].w = wall->mStart[1][3];
    wall->mBefore = wall->mMatrix;
    MatrixGetPlace(&wall->mMatrix, &at);
    TransformGet2(&wall->mMatrix);
    MatrixSetPlace(&at, &wall->mMatrix);
    fn_7F10BB20(wall, &ends[0].x, &ends[1].x);
}

void fn_7F10BF44(MovingWall* wall, s32* middle, Matrix* matrix) {
    Matrix turn;
    Vec4 points[2];
    Ints4 ends[2];
    Vec4 at;

    if (wall == NULL) {
        return;
    }
    if (middle == NULL) {
        at.x = matrix->mRow[3].x;
        at.y = matrix->mRow[3].y;
        at.z = matrix->mRow[3].z;
    } else {
        IntsToFloats(middle, &at.x, 3);
    }
    IntsToFloats(&wall->mStart[0][0], &points[0].x, 8);
    PSVEC4Subtract(&points[0], &at, &points[0]);
    PSVEC4Subtract(&points[1], &at, &points[1]);
    turn = *matrix;
    MatrixSetPlace(&at, &turn);
    TransformSet(&turn);
    TransformPoints(points, points, 2);
    FloatsToInts(&points[0].x, &ends[0].x, 7);
    ends[0].w = wall->mStart[0][3];
    ends[1].w = wall->mStart[1][3];
    wall->mBefore = wall->mMatrix;
    MatrixGetPlace(&wall->mMatrix, &at);
    TransformGet2(&wall->mMatrix);
    MatrixSetPlace(&at, &wall->mMatrix);
    fn_7F10BB20(wall, &ends[0].x, &ends[1].x);
}

void fn_7F10C154(MovingWall* wall, s32* by) {
    Ints4 ends[2];

    if (wall == NULL) {
        return;
    }
    CornerAdd(&ends[0].x, &wall->mFrom[0], by);
    CornerAdd(&ends[1].x, &wall->mTo[0], by);
    fn_7F10BB20(wall, &ends[0].x, &ends[1].x);
}

static const s32 kNewWall[4] = {2, -1, 0, 0};
static const s32 kNewFloor[12] = {4, -1, 0, 0, 1, 0, 0, 0, 0, 0, 0, 0};

void* fn_7F10C1C8(s32 map, const s32* from, const s32* to, s32 flags) {
    Maps* maps;
    Ground* ground;
    MovingWall* wall;
    s32 number;

    maps = fn_7F039A44();
    number = fn_7F024358(map);
    ground = &maps->mGrounds[number];
    wall = GV_AllocMemory(sizeof(MovingWall));
    if (wall == NULL) {
        return NULL;
    }
    INTS(wall->mStart[0]) = INTS(from);
    INTS(wall->mStart[1]) = INTS(to);
    wall->mRiders = NULL;
    wall->xc_ = 0;
    wall->mMatrix = kIdentity;
    wall->mBefore = kIdentity;
    wall->mFlags = flags | kMovingThing | 0x800;
    memcpy(&wall->mSort, kNewWall, sizeof(kNewWall));
    wall->mNumber = ground->mMoving->mWallCount;
    wall->mMap = number;
    wall->mNext = ground->mMoving->mWalls;
    fn_7F10BB20(wall, (s32*)from, (s32*)to);
    ground->mMoving->mWalls = wall;
    ground->mMoving->mWallCount++;
    return wall;
}

void fn_7F10C3F0(void* thing) {
    GroundMoving* moving;
    MovingWall* before;
    MovingWall* at;
    s32 i;

    if (thing == NULL) {
        return;
    }
    RidersTell(thing, ((MovingWall*)thing)->mRiders, 0x1000);
    moving = fn_7F039A44()->mGrounds[((MovingWall*)thing)->mMap].mMoving;
    before = moving->mWalls;
    at = before;
    if (at == thing) {
        moving->mWalls = ((MovingWall*)thing)->mNext;
        moving->mWallCount--;
        MemoryFreeLater(thing);
    } else {
        while (at != NULL) {
            if (at == thing) {
                before->mNext = ((MovingWall*)thing)->mNext;
                moving->mWallCount--;
                MemoryFreeLater(thing);
                break;
            }
            before = at;
            at = at->mNext;
        }
    }
    at = moving->mWalls;
    for (i = moving->mWallCount - 1; i >= 0; i--) {
        at->mNumber = i;
        at = at->mNext;
    }
}

static s32 CornersBox(const s32* a, const s32* b, const s32* c, const s32* d) {
    if (a[0] == b[0] && c[0] == d[0] && a[2] == d[2] && b[2] == c[2]) {
        return kFloorIsBox;
    }
    if (a[2] == b[2] && c[2] == d[2] && a[0] == d[0] && b[0] == c[0]) {
        return kFloorIsBox;
    }
    return 0;
}

static s32 CornersLevel3(const s32* a, const s32* b, const s32* c) {
    if (a[1] == b[1] && b[1] == c[1]) {
        return kFloorIsLevel;
    }
    return 0;
}

static s32 CornersLevel4(const s32* a, const s32* b, const s32* c, const s32* d) {
    if (a[1] == b[1] && b[1] == c[1] && c[1] == d[1]) {
        return kFloorIsLevel;
    }
    return 0;
}

/* Which way is up. Corners in the wrong order are turned round. */
static void CornersNormal(s32* to, s32* a, s32* b, s32* c, s32* d, s32 count) {
    Vec normal;
    f32 length;

    normal.x = (c[1] - b[1]) * (b[2] - a[2]) - (b[1] - a[1]) * (c[2] - b[2]);
    normal.y = (c[2] - b[2]) * (b[0] - a[0]) - (b[2] - a[2]) * (c[0] - b[0]);
    normal.z = (c[0] - b[0]) * (b[1] - a[1]) - (b[0] - a[0]) * (c[1] - b[1]);
    if (normal.y < 0.0f) {
        normal.x = -normal.x;
        normal.y = -normal.y;
        normal.z = -normal.z;
        if (count == 3) {
            Ints4 first = INTS(a);

            INTS(a) = INTS(c);
            INTS(c) = first;
        } else {
            Ints4 second;
            Ints4 first;

            first = INTS(a);
            INTS(a) = INTS(d);
            INTS(d) = first;
            second = INTS(b);
            INTS(b) = INTS(c);
            INTS(c) = second;
        }
    }
    length = PSVECMag(&normal);
    if (length != 0.0f) {
        PSVECScale(&normal, &normal, 32000.0f / length);
        to[0] = normal.x;
        to[1] = normal.y;
        to[2] = normal.z;
    } else {
        to[0] = 0;
        to[1] = 0;
        to[2] = 0;
    }
}

void fn_7F10C8AC(MovingFloor* floor) {
    if (floor == NULL) {
        return;
    }
    INTS(floor->mStart[0]) = INTS(floor->mPoints[0]);
    INTS(floor->mStart[1]) = INTS(floor->mPoints[1]);
    INTS(floor->mStart[2]) = INTS(floor->mPoints[2]);
    INTS(floor->mStart[3]) = INTS(floor->mPoints[3]);
    floor->mMatrix = kIdentity;
    floor->mBefore = kIdentity;
}

void fn_7F10CA3C(MovingFloor* floor, s32* a, s32* b, s32* c, s32* d) {
    Ints4 normal;
    Vec4 place;
    s32 count;
    s32 x, y, z;

    if (floor == NULL) {
        return;
    }
    count = floor->mCorners;
    x = a[0];
    y = a[1];
    z = a[2];
    CornersNormal(&normal.x, a, b, c, d, count);
    INTS(floor->mPoints[0]) = INTS(a);
    INTS(floor->mPoints[1]) = INTS(b);
    INTS(floor->mPoints[2]) = INTS(c);
    INTS(floor->mPoints[3]) = INTS(d);
    floor->mPoints[0][3] = normal.x;
    floor->mPoints[1][3] = normal.y;
    floor->mPoints[2][3] = normal.z;
    floor->mFlags &= ~(kFloorIsBox | kFloorIsLevel);
    if (count == 4) {
        floor->mMin[0] = Least(Least(a[0], b[0]), Least(c[0], d[0]));
        floor->mMin[1] = Least(Least(a[1], b[1]), Least(c[1], d[1]));
        floor->mMin[2] = Least(Least(a[2], b[2]), Least(c[2], d[2]));
        floor->mMax[0] = Most(Most(a[0], b[0]), Most(c[0], d[0]));
        floor->mMax[1] = Most(Most(a[1], b[1]), Most(c[1], d[1]));
        floor->mMax[2] = Most(Most(a[2], b[2]), Most(c[2], d[2]));
        floor->mFlags |= CornersBox(a, b, c, d) | CornersLevel4(a, b, c, d);
        floor->mIsBox = floor->mFlags & kFloorIsBox;
        floor->mIsLevel = floor->mFlags & kFloorIsLevel;
    } else {
        floor->mMin[0] = Least(Least(a[0], b[0]), c[0]);
        floor->mMin[1] = Least(Least(a[1], b[1]), c[1]);
        floor->mMin[2] = Least(Least(a[2], b[2]), c[2]);
        floor->mMax[0] = Most(Most(a[0], b[0]), c[0]);
        floor->mMax[1] = Most(Most(a[1], b[1]), c[1]);
        floor->mMax[2] = Most(Most(a[2], b[2]), c[2]);
        floor->mFlags |= CornersLevel3(a, b, c);
        floor->mIsLevel = floor->mFlags & kFloorIsLevel;
    }
    floor->mLow = floor->mMin[1];
    floor->mHigh = floor->mMax[1];
    floor->mBefore.mRow[3].x = floor->mMatrix.mRow[3].x;
    floor->mBefore.mRow[3].y = floor->mMatrix.mRow[3].y;
    floor->mBefore.mRow[3].z = floor->mMatrix.mRow[3].z;
    place.x = x - floor->mStart[0][0];
    place.y = y - floor->mStart[0][1];
    place.z = z - floor->mStart[0][2];
    MatrixSetPlace(&place, &floor->mMatrix);
    RidersTell(floor, floor->mRiders, 1);
}

void FloorTurn(MovingFloor* floor, s32* middle, Angles* angles) {
    Vec4 points[4];
    Ints4 ends[4];
    Vec4 at;

    if (floor == NULL) {
        return;
    }
    IntsToFloats(middle, &at.x, 3);
    IntsToFloats(&floor->mStart[0][0], &points[0].x, 16);
    PSVEC4Subtract(&points[0], &at, &points[0]);
    PSVEC4Subtract(&points[1], &at, &points[1]);
    PSVEC4Subtract(&points[2], &at, &points[2]);
    PSVEC4Subtract(&points[3], &at, &points[3]);
    TransformMake(&at, angles);
    TransformPoints(points, points, 4);
    FloatsToInts(&points[0].x, &ends[0].x, 16);
    floor->mBefore = floor->mMatrix;
    MatrixGetPlace(&floor->mMatrix, &at);
    TransformGet2(&floor->mMatrix);
    MatrixSetPlace(&at, &floor->mMatrix);
    fn_7F10CA3C(floor, &ends[0].x, &ends[1].x, &ends[2].x, &ends[3].x);
}

void fn_7F10CF70(MovingFloor* floor, s32* middle, Matrix* matrix) {
    Matrix turn;
    Vec4 points[4];
    Ints4 ends[4];
    Vec4 at;

    if (floor == NULL) {
        return;
    }
    if (middle == NULL) {
        at.x = matrix->mRow[3].x;
        at.y = matrix->mRow[3].y;
        at.z = matrix->mRow[3].z;
    } else {
        IntsToFloats(middle, &at.x, 3);
    }
    IntsToFloats(&floor->mStart[0][0], &points[0].x, 16);
    PSVEC4Subtract(&points[0], &at, &points[0]);
    PSVEC4Subtract(&points[1], &at, &points[1]);
    PSVEC4Subtract(&points[2], &at, &points[2]);
    PSVEC4Subtract(&points[3], &at, &points[3]);
    turn = *matrix;
    MatrixSetPlace(&at, &turn);
    TransformSet(&turn);
    TransformPoints(points, points, 4);
    FloatsToInts(&points[0].x, &ends[0].x, 16);
    floor->mBefore = floor->mMatrix;
    MatrixGetPlace(&floor->mMatrix, &at);
    TransformGet2(&floor->mMatrix);
    MatrixSetPlace(&at, &floor->mMatrix);
    fn_7F10CA3C(floor, &ends[0].x, &ends[1].x, &ends[2].x, &ends[3].x);
}

void fn_7F10D198(MovingFloor* floor, s32* by) {
    Ints4 ends[4];

    if (floor == NULL) {
        return;
    }
    CornerAdd(&ends[0].x, &floor->mPoints[0][0], by);
    CornerAdd(&ends[1].x, &floor->mPoints[1][0], by);
    CornerAdd(&ends[2].x, &floor->mPoints[2][0], by);
    CornerAdd(&ends[3].x, &floor->mPoints[3][0], by);
    fn_7F10CA3C(floor, &ends[0].x, &ends[1].x, &ends[2].x, &ends[3].x);
}

void* fn_7F10D22C(s32 map, s32* a, s32* b, s32* c, s32* d, s32 count, s32 flags) {
    Maps* maps;
    MovingFloor* floor;
    Ground* ground;
    s32 number;

    maps = fn_7F039A44();
    number = fn_7F024358(map);
    ground = &maps->mGrounds[number];
    floor = GV_AllocMemory(sizeof(MovingFloor));
    if (floor == NULL) {
        return NULL;
    }
    floor->mFlags = flags | kMovingThing;
    memcpy(&floor->mCorners, kNewFloor, sizeof(kNewFloor));
    floor->mCorners = count;
    floor->mNumber = ground->mMoving->mFloorCount;
    floor->mMap = number;
    floor->mHasFour = count - 3;
    INTS(floor->mStart[0]) = INTS(a);
    INTS(floor->mStart[1]) = INTS(b);
    INTS(floor->mStart[2]) = INTS(c);
    INTS(floor->mStart[3]) = INTS(d);
    floor->mMatrix = kIdentity;
    floor->mBefore = kIdentity;
    floor->mRiders = NULL;
    floor->xc_ = 0;
    floor->mNext = ground->mMoving->mFloors;
    fn_7F10CA3C(floor, a, b, c, d);
    ground->mMoving->mFloors = floor;
    ground->mMoving->mFloorCount++;
    return floor;
}

void* FloorNewAt(s32 map, const f32* corners, s32 count, s32 flags) {
    Ints4 ends[4];

    FloatsToInts(corners, &ends[0].x, 16);
    return fn_7F10D22C(map, &ends[0].x, &ends[1].x, &ends[2].x, &ends[3].x, count, flags);
}

void fn_7F10D51C(void* thing) {
    GroundMoving* moving;
    MovingFloor* before;
    MovingFloor* at;
    s32 i;

    if (thing == NULL) {
        return;
    }
    RidersTell(thing, ((MovingFloor*)thing)->mRiders, 0x1001);
    moving = fn_7F039A44()->mGrounds[((MovingFloor*)thing)->mMap].mMoving;
    before = moving->mFloors;
    at = before;
    if (at == thing) {
        moving->mFloors = ((MovingFloor*)thing)->mNext;
        moving->mFloorCount--;
        MemoryFreeLater(thing);
    } else {
        while (at != NULL) {
            if (at == thing) {
                before->mNext = ((MovingFloor*)thing)->mNext;
                moving->mFloorCount--;
                MemoryFreeLater(thing);
                break;
            }
            before = at;
            at = at->mNext;
        }
    }
    at = moving->mFloors;
    for (i = moving->mFloorCount - 1; i >= 0; i--) {
        at->mNumber = i;
        at = at->mNext;
    }
}

s32 WallIsMoving(const ControlWall* wall) {
    if (wall->mIsFloor == 0 && (wall->mFlags & kMovingThing)) {
        return 1;
    }
    if (wall->mIsFloor == 1 && (wall->mFlags & kMovingThing)) {
        return 1;
    }
    return 0;
}

void RiderMovePoint(void* thing, const Vec4* from, Vec4* to) {
    Matrix back;
    Vec4 start;
    Vec4 place;
    Vec4 at;
    Matrix* before;
    Matrix* now;

    if (((MovingWall*)thing)->mSort != 2) {
        MovingFloor* floor = thing;

        before = &floor->mBefore;
        now = &floor->mMatrix;
        IntsToFloats(&floor->mStart[0][0], &start.x, 3);
    } else {
        MovingWall* wall = thing;

        before = &wall->mBefore;
        now = &wall->mMatrix;
        IntsToFloats(&wall->mStart[0][0], &start.x, 3);
    }
    MatrixGetPlace(before, &place);
    PSVEC4Subtract(from, &place, &at);
    PSVEC4Subtract(&at, &start, &at);
    MTX44Transpose(before, &back);
    TransformSet(&back);
    TransformDirections(&at, &at, 1);
    TransformSet(now);
    TransformDirections(&at, &at, 1);
    PSVEC4Add(&at, &start, &at);
    MatrixGetPlace(now, &place);
    PSVEC4Add(&at, &place, to);
}

void RiderMoveMatrix(void* thing, Matrix* from, Matrix* to) {
    Matrix before;
    Matrix now;
    Matrix turn;
    Matrix back;
    Vec4 place;
    Vec4 at;

    if (((MovingWall*)thing)->mSort != 2) {
        MovingFloor* floor = thing;

        before = floor->mBefore;
        now = floor->mMatrix;
    } else {
        MovingWall* wall = thing;

        before = wall->mBefore;
        now = wall->mMatrix;
    }
    MatrixSetPlace(&lbl_7F493220, &before);
    MatrixSetPlace(&lbl_7F493220, &now);
    turn = *from;
    MatrixSetPlace(&lbl_7F493220, &turn);
    MTX44Transpose(&before, &back);
    PSMTX44Concat(&turn, &back, &turn);
    PSMTX44Concat(&turn, &now, &turn);
    MatrixGetPlace(from, &place);
    RiderMovePoint(thing, &place, &at);
    *to = turn;
    MatrixSetPlace(&at, to);
}
