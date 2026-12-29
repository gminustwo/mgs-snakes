#include "Engine/Actor.h"
#include "Engine/Channel.h"
#include "Engine/Matrix.h"
#include "Engine/Memory.h"
#include "Engine/Message.h"
#include "Engine/Resource.h"
#include "Engine/Script.h"
#include "Engine/Transform.h"
#include "Engine/Vector.h"
#include "Game/Body.h"
#include "Game/Control.h"
#include "Game/Map.h"
#include "Game/PadVibration.h"
#include "Game/Raven.h"
#include "Game/SoundPlace.h"
#include "Game/Target.h"
#include "Game/Walls.h"

/* The containers in the hall where Raven is fought: nine stacks of two by two by two. Shots and explosions dent the lower ones step by
 * step, and at four places the upper one topples when the one below gives way. The upper ones' numbers are those of the ones below + 4.
 * A lower one has a second number, without the upper ones ("place", 0 to 35). That it is Raven's hall is a guess from the data that
 * follows ("RAVEN..."). */

enum {
    kContainers = 72,
    kPlaces = 36,                   /* the lower ones */
    kFalls = 4,                     /* places where one topples */
    kWallSets = 5,                  /* the last one isn't used */
    kLevels = 6,                    /* of damage: 0 to 5 */
    kLooseThings = 4
};

enum {                              /* Containers.mMode, the script's option 's' */
    kModeScenery = 0,               /* neither walls nor damage */
    kModeFight = 1,
    kModeAfter = 2,                 /* the damage comes from the script; what toppled lies there */
    kModeCleared = 3                /* the same, but what toppled is gone */
};

typedef struct Container {
    Target mTarget;                 /* 0x000 */
    Body mBodies[2];                /* 0x0C0  one is shown, the other is next */
    Vec4 mPosition;                 /* 0x118 */
    Angles mRotation;               /* 0x128 */
    Lighting mLighting;             /* 0x130  not used */
    s32 mBody;                      /* 0x1B0  which of the two */
    s32 mModel;                     /* 0x1B4  its name */
    u8 x1b8_[0x18];
    s32 mChanged;                   /* 0x1D0  bit 0 */
    s32 mHit;                       /* 0x1D4  1: a shot, 2: something stronger */
    u8 x1d8_[8];
} Container;
CHECK_SIZEOF(Container, 0x1E0);

typedef struct ContainerPiece {
    Body mBody;                     /* 0x00 */
    u8 x2c_[0x90];
} ContainerPiece;
CHECK_SIZEOF(ContainerPiece, 0xBC);

typedef struct ContainerExtra {
    Body mBody;                     /* 0x00 */
    u8 x2c_[0x80];
} ContainerExtra;
CHECK_SIZEOF(ContainerExtra, 0xAC);

/* What turns on a container that will topple, and bursts when that one has fallen. */
typedef struct LooseThing {
    Body mBody;                     /* 0x00 */
    Body mPart;                     /* 0x2C  hangs on it */
    Vec4* mPosition;                /* 0x58  the container's */
    Angles* mRotation;              /* 0x5C */
    Angles mTurn;                   /* 0x60  its own */
    Vec4 mOffset;                   /* 0x68 */
    Lighting mLighting;             /* 0x78 */
    s32 mState;                     /* 0xF8  0: stands, 1: the container moves, 2: it lies, 3: gone */
} LooseThing;
CHECK_SIZEOF(LooseThing, 0xFC);

/* Mind the order. */
typedef struct WallPoint {
    f32 x, z, y;                    /* 0x0 */
    f32 mHeight;                    /* 0xC  a floor's points have 255 times its normal there: x, z, y */
} WallPoint;

typedef struct ContainerWall {
    WallPoint mFrom, mTo;           /* 0x00 */
    u8 x20_[0x30];
} ContainerWall;
CHECK_SIZEOF(ContainerWall, 0x50);

typedef struct ContainerFloor {
    WallPoint mMin, mMax;           /* 0x00 */
    WallPoint mCorners[4];          /* 0x20 */
    u8 x60_[0x10];
} ContainerFloor;
CHECK_SIZEOF(ContainerFloor, 0x70);

typedef struct FallArea {
    s16 mMinX, mMinZ, mMaxX, mMaxZ;
} FallArea;

typedef struct Containers {
    struct Actor* mNext;            /* 0x0000  an Actor's first fields */
    u8 mActor[0x1C];
    s32 mName;                      /* 0x0020 */
    s32 mMap;                       /* 0x0024 */
    u8 x28_[8];
    Container mContainers[kContainers];             /* 0x0030 */
    ContainerPiece mPieces[kFalls * 2];             /* 0x8730 */
    s32 mPieceIsThere[kFalls * 2];                  /* 0x8D10 */
    ContainerExtra mExtras[4];                      /* 0x8D30  never made */
    LooseThing mLoose[kLooseThings];                /* 0x8FE0 */
    s32 mWallContainers[kWallSets][2];              /* 0x93D0  whose walls they are: the lower one, the upper one */
    ContainerWall mWallShapes[kWallSets][2][4];     /* 0x93F8 */
    void* mWalls[kWallSets][2][4];                  /* 0xA078 */
    void* mGapWalls[4];                             /* 0xA118  where Snake can't go once one has fallen */
    ContainerFloor mFloorShapes[kWallSets][2][2];   /* 0xA128  below, above */
    void* mFloors[kWallSets][2][2];                 /* 0xA9E8 */
    u8 xaa38_[0x10];
    Vec4 mUpright[2];                               /* 0xAA48  a container's box: low, high */
    Vec4 mLying[2];                                 /* 0xAA68 */
    s32 mHits[kPlaces];                             /* 0xAA88  since the last level */
    s32 mLevels[kPlaces];                           /* 0xAB18 */
    s32 mLevelsShown[kPlaces];                      /* 0xABA8 */
    s32 mHitsPerLevel;                              /* 0xAC38 */
    s32 mModels[6][kLevels][2];                     /* 0xAC3C  by kind, damage and mShown */
    s32 mKinds[kPlaces];                            /* 0xAD5C */
    s32 mFalls[kFalls];                             /* 0xADEC  the places where one topples */
    s32 mTimers[kFalls];                            /* 0xADFC */
    s32 mStates[kFalls];                            /* 0xAE0C  0: rocks, 1-3: slides and tips, 4, 5: comes to rest, 6: lies */
    s32 mIsFree[kFalls];                            /* 0xAE1C  0: somebody is in the way, it can't be hurt */
    Vec4 mMotions[kFalls];                          /* 0xAE2C  then the place where it ends */
    Angles mEnds[kFalls];                           /* 0xAE6C  the angles there */
    u8 xae8c_[4];
    FallArea mFallAreas[kFalls];                    /* 0xAE90 */
    ContainerWall mBarrierShapes[kFalls][2];        /* 0xAEB0 */
    void* mBarriers[kFalls][2];                     /* 0xB130  both sides of where it falls */
    s32 xb150_[kFalls];                             /* 0xB150 */
    u8 xb160_[0x10];
    s32 mLostWalls[kFalls];                         /* 0xB170  1: the lower one's walls are gone */
    s32 mMode;                                      /* 0xB180 */
    s32 mScripts[3];                                /* 0xB184  get the damage at the end; -1: none */
    s32 mLoadedLevels[40];                          /* 0xB190 */
    u8 xb230_[0x60];
    s32 mIsDown[kFalls];                            /* 0xB290 */
    s32 mShown[kContainers];                        /* 0xB2A0  which model of the two; from messages */
    s32 mShownBefore[kContainers];                  /* 0xB3C0 */
} Containers;
CHECK_OFFSETOF(Containers, mPieces, 0x8730);
CHECK_OFFSETOF(Containers, mLoose, 0x8FE0);
CHECK_OFFSETOF(Containers, mFloors, 0xA9E8);
CHECK_OFFSETOF(Containers, mModels, 0xAC3C);
CHECK_OFFSETOF(Containers, mFallAreas, 0xAE90);
CHECK_OFFSETOF(Containers, mMode, 0xB180);
CHECK_OFFSETOF(Containers, mIsDown, 0xB290);
CHECK_SIZEOF(Containers, 0xB4E0);

extern s32 lbl_80558E30;            /* not 0: they stand still */
extern s32 lbl_80558E44[kFalls];    /* their mIsFree */

/* something that bursts */
void* fn_7F1C62E0(s32 r3, s32 map, s32 r5, s32 r6, s32 r7, s32 model, Vec4* at, s32 r10, f32 height, s32 s8, s32 sc, s32 s10, Vec4* s14,
                  s32 s18);

#define MIN(a, b) ((a) < (b) ? (a) : (b))
#define MAX(a, b) ((a) > (b) ? (a) : (b))

/* The number of the container at a place. */
#define NUMBER(place) ((place) % 4 + (place) / 4 * 8)

static void ContainerBodyEnd(Body* body) {
    fn_7F042AAC(body);
}

static Object* ContainerObjectWith(s32 name, s32 r4, s32 flags) {
    Object* object = ObjectNew(ResourceGet(ResourceId(name, 'k')), flags, 0);

    TransformToObject(object);
    ObjectShow(object);
    return object;
}

static Object* ContainerObject(s32 name, s32 r4) {
    return ContainerObjectWith(name, r4, 0x11);
}

static void ContainerBodyInit(Body* body, s32 name, s32 flags) {
    MemClear(body, sizeof(Body));
    body->mFlags = flags;
    body->mTextureSet = gCurrentMap;
    body->mObject = ContainerObject(name, 0);
}

#define WALL_POINT(to, low, high) \
    (to).x = (low).x;             \
    (to).z = (low).z;             \
    (to).y = (low).y;             \
    (to).mHeight = (high).y - (low).y

#define FLOOR_POINT(to, from) \
    (to).x = (from).x;        \
    (to).z = (from).z;        \
    (to).y = (from).y

#define FLOOR_BOUND(floor, to, PICK)                          \
    (to) = (floor)->mCorners[0];                              \
    (to).mHeight = 0.0f;                                      \
    (to).x = PICK((to).x, (floor)->mCorners[1].x);            \
    (to).x = PICK((to).x, (floor)->mCorners[2].x);            \
    (to).x = PICK((to).x, (floor)->mCorners[3].x);            \
    (to).z = PICK((to).z, (floor)->mCorners[1].z);            \
    (to).z = PICK((to).z, (floor)->mCorners[2].z);            \
    (to).z = PICK((to).z, (floor)->mCorners[3].z);            \
    (to).y = PICK((to).y, (floor)->mCorners[1].y);            \
    (to).y = PICK((to).y, (floor)->mCorners[2].y);            \
    (to).y = PICK((to).y, (floor)->mCorners[3].y)

/* The outermost corner of the eight in one direction, then its lowest and highest point. */
#define FIND_CORNER(low, high, first, isBetter)               \
    low = first;                                              \
    best = 0;                                                 \
    for (i = 0; i < 8; i++) {                                 \
        if (isBetter) {                                       \
            low = points[i];                                  \
            best = i;                                         \
        }                                                     \
    }                                                         \
    if (best >= 4) {                                          \
        best -= 4;                                            \
    }                                                         \
    high = low;                                               \
    low.y = MIN(points[best].y, points[best + 4].y);          \
    high.y = MAX(points[best].y, points[best + 4].y)

/* How far a floor's corner is from the one before it. */
#define STEP(floor, n, axis) ((floor)->mCorners[n].axis - (floor)->mCorners[(n) - 1].axis)

/* The floor's normal, 255 long; its parts go where the corners' heights would be. */
#define FLOOR_NORMAL(floor)                                                                           \
    nx = (STEP(floor, 1, y) * STEP(floor, 2, z) - STEP(floor, 1, z) * STEP(floor, 2, y)) / 65536.0f;  \
    ny = (STEP(floor, 1, z) * STEP(floor, 2, x) - STEP(floor, 1, x) * STEP(floor, 2, z)) / 65536.0f;  \
    nz = (STEP(floor, 1, x) * STEP(floor, 2, y) - STEP(floor, 1, y) * STEP(floor, 2, x)) / 65536.0f;  \
    length = nx * nx + ny * ny + nz * nz;                                                             \
    length = SqrtAbs(length);                                                                         \
    if (length == 0) {                                                                                \
        length = 1;                                                                                   \
    }                                                                                                 \
    (floor)->mCorners[0].mHeight = (s16)(s32)(255.0f * nx / length);                                       \
    (floor)->mCorners[1].mHeight = (s16)(s32)(255.0f * nz / length);                                       \
    (floor)->mCorners[2].mHeight = (s16)(s32)(255.0f * ny / length)

/* The four walls, the lower and the upper floor of a box that was turned. */
static void ContainerMakeShapes(ContainerWall* walls, ContainerFloor* floors, Matrix* matrix, Vec4* low, Vec4* high) {
    Vec4 points[8];
    Vec4 ends[2][4];                /* the lower and the upper corners */
    f32 ny, nz, nx;
    f32 y1, x1, z1, z0, y0, x0;
    s32 length;
    s32 i, best;

    x0 = low->x;
    y0 = low->y;
    z0 = low->z;
    z1 = high->z;
    x1 = high->x;
    y1 = high->y;
    points[0].x = x0;
    points[0].y = y0;
    points[0].z = z0;
    points[1].x = x0;
    points[1].y = y0;
    points[1].z = z1;
    points[2].x = x1;
    points[2].y = y0;
    points[2].z = z1;
    points[3].x = x1;
    points[3].y = y0;
    points[3].z = z0;
    points[4].x = x0;
    points[4].y = y1;
    points[4].z = z0;
    points[5].x = x0;
    points[5].y = y1;
    points[5].z = z1;
    points[6].x = x1;
    points[6].y = y1;
    points[6].z = z1;
    points[7].x = x1;
    points[7].y = y1;
    points[7].z = z0;
    TransformSet(matrix);
    TransformPoints(points, points, 8);
    FIND_CORNER(ends[0][0], ends[1][0], points[0],
                points[i].x < ends[0][0].x || (points[i].x == ends[0][0].x && points[i].z < ends[0][0].z));
    FIND_CORNER(ends[0][1], ends[1][1], points[0],
                points[i].z > ends[0][1].z || (points[i].z == ends[0][1].z && points[i].x < ends[0][1].x));
    FIND_CORNER(ends[0][2], ends[1][2], points[0],
                points[i].x > ends[0][2].x || (points[i].x == ends[0][2].x && points[i].z > ends[0][2].z));
    FIND_CORNER(ends[0][3], ends[1][3], points[0],
                points[i].z < ends[0][3].z || (points[i].z == ends[0][3].z && points[i].x > ends[0][3].x));

    WALL_POINT(walls[0].mFrom, ends[0][0], ends[1][0]);
    WALL_POINT(walls[0].mTo, ends[0][1], ends[1][1]);
    WALL_POINT(walls[1].mFrom, ends[0][1], ends[1][1]);
    WALL_POINT(walls[1].mTo, ends[0][2], ends[1][2]);
    WALL_POINT(walls[2].mFrom, ends[0][3], ends[1][3]);
    WALL_POINT(walls[2].mTo, ends[0][2], ends[1][2]);
    WALL_POINT(walls[3].mFrom, ends[0][0], ends[1][0]);
    WALL_POINT(walls[3].mTo, ends[0][3], ends[1][3]);

    FLOOR_POINT(floors[0].mCorners[0], ends[0][0]);
    FLOOR_POINT(floors[0].mCorners[1], ends[0][3]);
    FLOOR_POINT(floors[0].mCorners[2], ends[0][2]);
    FLOOR_POINT(floors[0].mCorners[3], ends[0][1]);
    floors[0].mCorners[3].mHeight = 0.0f;
    FLOOR_BOUND(&floors[0], floors[0].mMin, MIN);
    FLOOR_BOUND(&floors[0], floors[0].mMax, MAX);
    FLOOR_NORMAL(&floors[0]);

    FLOOR_POINT(floors[1].mCorners[0], ends[1][0]);
    FLOOR_POINT(floors[1].mCorners[1], ends[1][3]);
    FLOOR_POINT(floors[1].mCorners[2], ends[1][2]);
    FLOOR_POINT(floors[1].mCorners[3], ends[1][1]);
    floors[1].mCorners[3].mHeight = 0.0f;
    FLOOR_BOUND(&floors[1], floors[1].mMin, MIN);
    FLOOR_BOUND(&floors[1], floors[1].mMax, MAX);
    FLOOR_NORMAL(&floors[1]);
}

/* As whole numbers, in the usual order. */
static void WallPointToInts(Ints4* to, WallPoint* from) {
    to->x = from->x;
    to->y = from->y;
    to->z = from->z;
    to->w = from->mHeight;
}

static void ContainersMakeBarriers(Containers* self, s32 fall) {
    Ints4 from, to;
    s32 ground = MapsGrounds(self->mMap);

    WallPointToInts(&from, &self->mBarrierShapes[fall][0].mFrom);
    WallPointToInts(&to, &self->mBarrierShapes[fall][0].mTo);
    self->mBarriers[fall][0] = fn_7F10C1C8(ground, &from.x, &to.x, 0x800);
    WallPointToInts(&from, &self->mBarrierShapes[fall][1].mFrom);
    WallPointToInts(&to, &self->mBarrierShapes[fall][1].mTo);
    self->mBarriers[fall][1] = fn_7F10C1C8(ground, &from.x, &to.x, 0x800);
}

static void ContainersEndBarriers(Containers* self, s32 fall) {
    fn_7F10C3F0(self->mBarriers[fall][0]);
    fn_7F10C3F0(self->mBarriers[fall][1]);
    self->mBarriers[fall][0] = NULL;
    self->mBarriers[fall][1] = NULL;
    self->xb150_[fall] = 0;
}

#define MAKE_WALL(n, flags)                                                         \
    WallPointToInts(&a, &self->mWallShapes[set][which][n].mFrom);                   \
    WallPointToInts(&b, &self->mWallShapes[set][which][n].mTo);                     \
    self->mWalls[set][which][n] = fn_7F10C1C8(ground, &a.x, &b.x, flags)

#define MAKE_FLOOR(n)                                                               \
    WallPointToInts(&a, &self->mFloorShapes[set][which][n].mCorners[0]);            \
    WallPointToInts(&b, &self->mFloorShapes[set][which][n].mCorners[1]);            \
    WallPointToInts(&c, &self->mFloorShapes[set][which][n].mCorners[2]);            \
    WallPointToInts(&d, &self->mFloorShapes[set][which][n].mCorners[3]);            \
    self->mFloors[set][which][n] = fn_7F10D22C(ground, &a.x, &b.x, &c.x, &d.x, 4, 0x2FC0)

/* A wall's first word is its flags. */
#define CLEAR_800(wall) (*(s32*)(wall) &= ~0x800)

static void ContainersMakeWalls(Containers* self, s32 set, s32 which) {
    Ints4 a, b, c, d;
    s32 ground = MapsGrounds(self->mMap);

    MAKE_WALL(0, 0x900);
    MAKE_WALL(1, 0x900);
    MAKE_WALL(2, 0x900);
    MAKE_WALL(3, 0x900);
    MAKE_FLOOR(0);
    MAKE_FLOOR(1);
}

/* The same without a flag. */
static void ContainersMakeOtherWalls(Containers* self, s32 set, s32 which) {
    Ints4 a, b, c, d;
    s32 ground = MapsGrounds(self->mMap);

    MAKE_WALL(0, 0x100);
    CLEAR_800(self->mWalls[set][which][0]);
    MAKE_WALL(1, 0x100);
    CLEAR_800(self->mWalls[set][which][1]);
    MAKE_WALL(2, 0x100);
    CLEAR_800(self->mWalls[set][which][2]);
    MAKE_WALL(3, 0x100);
    CLEAR_800(self->mWalls[set][which][3]);
    MAKE_FLOOR(0);
    MAKE_FLOOR(1);
}

static void ContainersEndWalls(Containers* self, s32 set, s32 which) {
    fn_7F10C3F0(self->mWalls[set][which][0]);
    fn_7F10C3F0(self->mWalls[set][which][1]);
    fn_7F10C3F0(self->mWalls[set][which][2]);
    fn_7F10C3F0(self->mWalls[set][which][3]);
    self->mWalls[set][which][0] = NULL;
    self->mWalls[set][which][1] = NULL;
    self->mWalls[set][which][2] = NULL;
    self->mWalls[set][which][3] = NULL;
    fn_7F10D51C(self->mFloors[set][which][0]);
    fn_7F10D51C(self->mFloors[set][which][1]);
    self->mFloors[set][which][0] = NULL;
    self->mFloors[set][which][1] = NULL;
}

/* The barriers on both sides of a gap, "open" 128ths of the way apart. */
static void ContainersPlaceBarriers(Containers* self, s32 fall, s32 open) {
    Vec4 middle = lbl_7F493220;
    s32 alongX = 0;
    s32 way;
    f32 half = 2500.0f;

    switch (fall) {
    case 0:
        alongX = 0;
        middle.x = -3500.0f;
        middle.z = -4250.0f;
        break;
    case 1:
        alongX = 1;
        middle.x = 7000.0f;
        middle.z = -1500.0f;
        break;
    case 2:
        alongX = 1;
        middle.x = -7000.0f;
        middle.z = 4500.0f;
        break;
    case 3:
        alongX = 0;
        middle.x = 3500.0f;
        middle.z = 7500.0f;
        break;
    }
    self->mBarrierShapes[fall][0].mFrom.y = 0.0f;
    self->mBarrierShapes[fall][0].mFrom.mHeight = 3500.0f;
    self->mBarrierShapes[fall][0].mTo.y = 0.0f;
    self->mBarrierShapes[fall][0].mTo.mHeight = 3500.0f;
    self->mBarrierShapes[fall][1].mFrom.y = 0.0f;
    self->mBarrierShapes[fall][1].mFrom.mHeight = 3500.0f;
    self->mBarrierShapes[fall][1].mTo.y = 0.0f;
    self->mBarrierShapes[fall][1].mTo.mHeight = 3500.0f;
    if (!alongX) {
        way = open * 1500 / 128;
        self->mBarrierShapes[fall][0].mFrom.x = middle.x - half;
        self->mBarrierShapes[fall][0].mFrom.z = middle.z - way;
        self->mBarrierShapes[fall][0].mTo.x = middle.x + half;
        self->mBarrierShapes[fall][0].mTo.z = middle.z - way;
        self->mBarrierShapes[fall][1].mFrom.x = middle.x - half;
        self->mBarrierShapes[fall][1].mFrom.z = middle.z + way;
        self->mBarrierShapes[fall][1].mTo.x = middle.x + half;
        self->mBarrierShapes[fall][1].mTo.z = middle.z + way;
    } else {
        way = open * 2000 / 128;
        self->mBarrierShapes[fall][0].mFrom.x = middle.x - way;
        self->mBarrierShapes[fall][0].mFrom.z = middle.z - half;
        self->mBarrierShapes[fall][0].mTo.x = middle.x - way;
        self->mBarrierShapes[fall][0].mTo.z = middle.z + half;
        self->mBarrierShapes[fall][1].mFrom.x = middle.x + way;
        self->mBarrierShapes[fall][1].mFrom.z = middle.z - half;
        self->mBarrierShapes[fall][1].mTo.x = middle.x + way;
        self->mBarrierShapes[fall][1].mTo.z = middle.z + half;
    }
}

/* how 1: upright, 2 and 3: lying on one of two sides */
static void ContainersShapeWalls(Containers* self, s32 set, s32 which, s32 how) {
    Matrix matrix;
    Vec4 high, low;
    Vec4 place = self->mContainers[self->mWallContainers[set][which]].mPosition;
    Angles angles = gNoAngles;

    switch (how) {
    case 1:
        low = self->mUpright[0];
        high = self->mUpright[1];
        angles.y = self->mContainers[self->mWallContainers[set][which]].mRotation.y;
        break;
    case 2:
        low = self->mLying[0];
        high = self->mLying[1];
        angles.y = self->mContainers[self->mWallContainers[set][which]].mRotation.z + 0x800;
        break;
    case 3:
        low = self->mLying[0];
        high = self->mLying[1];
        angles.y = self->mContainers[self->mWallContainers[set][which]].mRotation.z - 0x400;
        break;
    }
    TransformMake(&place, &angles);
    TransformGet(&matrix);
    ContainerMakeShapes(self->mWallShapes[set][which], self->mFloorShapes[set][which], &matrix, &low, &high);
}

/* The four of one stack; "which" of them changed isn't used. */
static void ContainersLimitLevels(Containers* self, s32 column, s32 row, s32 which) {
    if (self->mLevels[row * 12 + column * 4] > 5) {
        self->mLevels[row * 12 + column * 4] = 5;
    }
    if (self->mLevels[row * 12 + column * 4 + 1] > 5) {
        self->mLevels[row * 12 + column * 4 + 1] = 5;
    }
    if (self->mLevels[row * 12 + column * 4 + 2] > 5) {
        self->mLevels[row * 12 + column * 4 + 2] = 5;
    }
    if (self->mLevels[row * 12 + column * 4 + 3] > 5) {
        self->mLevels[row * 12 + column * 4 + 3] = 5;
    }
}

/* From the third place's way to that of another. */
static void FallTurnVector(Vec4* v, s32 fall) {
    switch (fall) {
    case 0:
        v->x = -v->x;
        v->z = -v->z;
        break;
    case 1:
        v->x = -v->x;
        break;
    case 2:
        break;
    case 3:
        v->z = -v->z;
        break;
    }
}

/* The upper one gets a jolt: turned and moved at once, and a motion for the frames to come. */
static void ContainersJolt(Containers* self, s32 fall, s32 number, s32 level, s32 turnZ, s32 turnX, s32 motionX, s32 motionY, s32 motionZ,
                           s32 x, s32 y, s32 z) {
    Vec4 v;

    if (fall % 2 == 0) {
        self->mContainers[number + 4].mRotation.z += turnZ;
    } else {
        self->mContainers[number + 4].mRotation.z -= turnZ;
    }
    self->mContainers[number + 4].mRotation.x += turnX;
    v.x = motionX;
    v.y = motionY;
    v.z = motionZ;
    FallTurnVector(&v, fall);
    if (level == 5) {
        switch (fall) {
        case 0:
            v.z = 0.0f;
            break;
        case 1:
            v.x = 0.0f;
            break;
        case 2:
            v.x = 0.0f;
            break;
        case 3:
            v.z = 0.0f;
            break;
        }
    }
    self->mMotions[fall] = v;
    v.x = x;
    v.y = y;
    v.z = z;
    FallTurnVector(&v, fall);
    self->mContainers[number + 4].mPosition.x += v.x;
    self->mContainers[number + 4].mPosition.y += v.y;
    self->mContainers[number + 4].mPosition.z += v.z;
}

/* Switched off: it does nothing with an actor. */
static void ContainersMakePieces(Containers* self, s32 fall, s32 number) {
    if (self == NULL) {
        Angles angles = self->mContainers[number].mRotation;
        Body* second;
        Body* first = &self->mPieces[fall * 2].mBody;

        TransformMake(&self->mContainers[number].mPosition, &angles);
        ContainerBodyInit(first, 0x467AD7, 0x11);
        self->mPieceIsThere[fall * 2] = 1;
        fn_7F0427FC(first);
        if (fall % 2 == 1) {
            angles.y += 0x800;
        }
        second = &self->mPieces[fall * 2 + 1].mBody;
        TransformMake(&self->mContainers[number].mPosition, &angles);
        ContainerBodyInit(second, 0x1D484, 0x11);
        self->mPieceIsThere[fall * 2 + 1] = 1;
        fn_7F0427FC(second);
    }
}

/* One part in "count" of the way there. */
static void AnglesApproach(Angles* angles, Angles* to, s32 count) {
    angles->x = (to->x + angles->x * (count - 1)) / count;
    angles->y = (to->y + angles->y * (count - 1)) / count;
    angles->z = (to->z + angles->z * (count - 1)) / count;
}

static void PlaceApproach(Vec4* place, Vec4* to, s32 count) {
    place->x = (to->x + place->x * (count - 1)) / count;
    place->y = (to->y + place->y * (count - 1)) / count;
    place->z = (to->z + place->z * (count - 1)) / count;
}

static void ContainersSetEnd(Containers* self, s32 fall, s32 turnX, s32 turnY, s32 turnZ, s32 x, s32 y, s32 z) {
    self->mEnds[fall].x = turnX;
    self->mEnds[fall].y = turnY;
    self->mEnds[fall].z = turnZ;
    self->mMotions[fall].x = x;
    self->mMotions[fall].y = y;
    self->mMotions[fall].z = z;
}

/* The upper one's walls follow it. */
static void ContainersMoveWalls(Containers* self, s32 fall, s32 how) {
    if (fall != 4) {
        ContainersEndWalls(self, fall, 1);
        ContainersShapeWalls(self, fall, 1, how);
        if (self->mMode == kModeCleared) {
            ContainersMakeWalls(self, fall, 1);
        } else {
            ContainersMakeOtherWalls(self, fall, 1);
        }
    }
}

static void ContainersTip(Containers* self, s32 number, s32 fall, s32 turnX, s32 turnY, s32 turnZ, s32 x, s32 y, s32 z, s32 how) {
    self->mContainers[number].mRotation.x += turnX;
    self->mContainers[number].mRotation.y += turnY;
    self->mContainers[number].mRotation.z += turnZ;
    self->mContainers[number].mPosition.x += x;
    self->mContainers[number].mPosition.y += y;
    self->mContainers[number].mPosition.z += z;
    ContainersMoveWalls(self, fall, how);
}

static void ContainersCountDown(Containers* self, s32 fall) {
    self->mTimers[fall]--;
    if (self->mTimers[fall] == 0) {
        self->mStates[fall]++;
        self->mTimers[fall] = 32;
    }
}

static void ContainersCountDownOnce(Containers* self, s32 fall) {
    self->mTimers[fall]--;
    if (self->mTimers[fall] == 0) {
        self->mStates[fall]++;
    }
}

static void ContainersSlide(Containers* self, s32 number, s32 fall) {
    self->mContainers[number].mPosition.x += self->mMotions[fall].x * self->mTimers[fall] / 128.0f;
    self->mContainers[number].mPosition.y += self->mMotions[fall].y * self->mTimers[fall] / 128.0f;
    self->mContainers[number].mPosition.z += self->mMotions[fall].z * self->mTimers[fall] / 128.0f;
}

/* Nothing falls while somebody is in its way. */
static void ContainersWatch(Containers* self, Vec4* at, s32 reach) {
    s32 i;

    for (i = 0; i < kFalls; i++) {
        if (self->mStates[i] >= 1) {
            if (at->x > self->mFallAreas[i].mMinX - reach && at->x < self->mFallAreas[i].mMaxX + reach
                && at->z > self->mFallAreas[i].mMinZ - reach && at->z < self->mFallAreas[i].mMaxZ + reach) {
                self->mIsFree[i] = 0;
            }
        } else if (self->mTimers[i] != 0) {
            self->mIsFree[i] = 0;
        }
        lbl_80558E44[i] = self->mIsFree[i];
    }
}

static void ContainersMakeLoose(Containers* self, s32 which, s32 x, s32 y, s32 z, s32 partName) {
    Body* body = &self->mLoose[which].mBody;
    Body* part = &self->mLoose[which].mPart;
    Vec4* offset = &self->mLoose[which].mOffset;

    self->mLoose[which].mTurn = gNoAngles;
    offset->x = x;
    offset->y = y;
    offset->z = z;
    fn_7F04272C(body, 0x376D7D, 0x112);
    fn_7F042B20(body, &self->mLoose[which].mLighting);
    fn_7F04272C(part, partName, 0x112);
    fn_7F042B20(part, &self->mLoose[which].mLighting);
    part->mObject->mParent = &body->mObject->mMatrix;
}

static void ContainersInitLoose(Containers* self) {
    s32 i;

    ContainersMakeLoose(self, 0, -250, 1800, -250, 0x589111);
    ContainersMakeLoose(self, 2, -250, 1800, -250, 0x586251);
    for (i = 0; i < kLooseThings; i++) {
        s32 place = self->mFalls[i];

        self->mLoose[i].mPosition = &self->mContainers[NUMBER(place) + 4].mPosition;
        self->mLoose[i].mRotation = &self->mContainers[NUMBER(place) + 4].mRotation;
        self->mLoose[i].mState = 0;
    }
    self->mLoose[1].mState = 3;
    self->mLoose[3].mState = 3;
}

static void ContainersBurst(Containers* self, Vec4* at, Vec4* angles, s32 which) {
    switch (which) {
    case 0:
        fn_7F1C62E0(0x4E2FF6, self->mMap, 0, 0x376D7D, 0xC0267E, 0x589111, at, 2, 250.0f, 8, 4, 2, angles, 0);
        break;
    case 2:
        fn_7F1C62E0(0x4B965E, self->mMap, 0, 0x376D7D, 0xC0267E, 0x586251, at, 2, 250.0f, 9, 1, 2, angles, 0);
        break;
    case 1:
    default:
        fn_7F1C62E0(0x984B77, self->mMap, 0, 0x8BACC2, 0x62D09E, 0x5843D1, at, 1, 0.0f, 6, 4, 2, angles, 0);
        break;
    }
}

/* Two models look the other way round when they are damaged badly. */
#define IS_TURNED(place, level) (((place) == 0x15 || (place) == 0x22) && ((level) == 4 || (level) == 5))

static void ContainersSetModel(Containers* self, s32 number, s32 name);

static void ContainersUpdateModel(Containers* self, s32 number, s32 shown) {
    Container* container = &self->mContainers[number];
    Angles angles;
    s32 name;

    if (number & 4) {
        name = self->mModels[0][0][self->mShown[number]];
    } else {
        s32 place = number % 4 + number / 8 * 4;

        name = self->mModels[self->mKinds[place]][self->mLevels[place]][self->mShown[number]];
    }
    if (container->mModel != name) {
        angles = container->mRotation;
        self->mShownBefore[number] = self->mShown[number];
        if (number < kPlaces) {
            if (IS_TURNED(number, self->mLevels[number])) {
                angles.y += 0x800;
            }
        }
        TransformMake(&container->mPosition, &angles);
        ContainersSetModel(self, number, name);
    }
}

static void ContainersSetModel(Containers* self, s32 number, s32 name) {
    Body* body;
    Container* container = &self->mContainers[number];

    if (container->mModel != name) {
        container->mModel = name;
        ContainerBodyEnd(&container->mBodies[container->mBody]);
        container->mBody = 1 - container->mBody;
        body = &container->mBodies[container->mBody];
        ContainerBodyInit(body, name, 0x11);
        fn_7F0427FC(body);
    }
}

static Container* ContainerOf(Containers* self, s32 number) {
    return &self->mContainers[number];
}

static Container* ContainerAtPlace(Containers* self, s32 place) {
    return ContainerOf(self, NUMBER(place));
}

static void ContainersShow(Containers* self, s32 number, s32 shown) {
    self->mShown[number] = shown;
}

/* 1: somebody would be under the one above */
static s32 ContainersPlaceIsSafe(Containers* self, s32 place) {
    s32 isSafe = 0;

    switch (place) {
    case 3:
        isSafe = self->mIsFree[0] == 0;
        break;
    case 0x15:
        break;
    case 0x18:
        isSafe = self->mIsFree[2] == 0;
        break;
    case 0x22:
        break;
    }
    return isSafe;
}

static void ContainersCountHits(Containers* self) {
    Vec4 away;
    Container* container;
    s32 place = 0;
    s32 row, column, hit, y, x;

    for (row = 0; row < 3; row++) {
        for (column = 0; column < 3; column++) {
            hit = 0xFF;
            for (y = 0; y < 2; y++) {
                for (x = 0; x < 2; x++, place++) {
                    container = ContainerAtPlace(self, place);
                    if (ContainersPlaceIsSafe(self, place) == 0) {
                        if (self->mMode == kModeFight) {
                            if (container->mHit != 0) {
                                if (self->mMode == kModeFight) {
                                    VecSubtract(&container->mPosition, &gSnakePosition, &away);
                                }
                                if (container->mHit == 2) {
                                    if (self->mLevels[place] >= 5) {
                                        container->mHit = 0;
                                    } else {
                                        self->mHits[place] = self->mHitsPerLevel;
                                    }
                                } else {
                                    container->mHit = 0;
                                    self->mHits[place]++;
                                }
                                if (self->mHits[place] >= self->mHitsPerLevel) {
                                    self->mHits[place] = 0;
                                    hit = x + y * 2;
                                    self->mLevels[place]++;
                                }
                            }
                            container->mTarget.mHit &= ~1LL;
                        }
                        if (self->mMode == kModeAfter || self->mMode == kModeCleared) {
                            if (self->mLevels[place] < self->mLoadedLevels[place]) {
                                self->mHits[place]++;
                                if (self->mHits[place] >= self->mHitsPerLevel) {
                                    self->mHits[place] = 0;
                                    hit = x + y * 2;
                                    self->mLevels[place]++;
                                }
                            }
                        }
                    }
                }
            }
            if (hit != 0xFF) {
                container->mChanged |= 1;
                ContainersLimitLevels(self, column, row, hit);
            }
        }
    }
}

static void ContainersCheckShown(Containers* self) {
    s32 i;

    for (i = 0; i < kContainers; i++) {
        if (self->mShownBefore[i] != self->mShown[i]) {
            self->mShownBefore[i] = self->mShown[i];
            self->mContainers[i].mChanged |= 1;
        }
    }
}

/* A sound's place: near Snake, on the way to the container. */
#define SOUND_PLACE(to, away, container)            \
    (to).x = gSnakePosition.x + (away).x / 8.0f;    \
    (to).y = (container).mPosition.y;               \
    (to).z = gSnakePosition.z + (away).z / 8.0f

static void ContainersShowDamage(Containers* self) {
    Vec4 where, away;
    s32 place, number, i;

    for (place = 0; place < kPlaces; place++) {
        if (self->mLevels[place] != self->mLevelsShown[place]) {
            number = NUMBER(place);
            VecSubtract(&self->mContainers[number].mPosition, &gSnakePosition, &away);
            SOUND_PLACE(where, away, self->mContainers[number]);
            self->mLevelsShown[place] = self->mLevels[place];
            if (self->mMode == kModeFight) {
                SoundPlayAt(0x70A, &where, 1);
            }
            if (IS_TURNED(place, self->mLevels[place])) {
                self->mContainers[number].mRotation.y += 0x800;
                TransformMake(&self->mContainers[number].mPosition, &self->mContainers[number].mRotation);
                self->mContainers[number].mRotation.y -= 0x800;
            } else {
                TransformMake(&self->mContainers[number].mPosition, &self->mContainers[number].mRotation);
            }
            ContainersSetModel(self, number, self->mModels[self->mKinds[place]][self->mLevels[place]][self->mShown[place]]);
            self->mContainers[number].mChanged = 0;
            for (i = 0; i < kFalls; i++) {
                if (place == self->mFalls[i] && self->mIsDown[i] == 0) {
                    if (self->mLevels[place] == 4) {
                        Container* above;
                        Body* body;

                        self->mTimers[i] = 32;
                        ContainersJolt(self, i, number, self->mLevels[place], -0x50, 0x70, -48, -24, -48, -48, -212, -48);
                        ContainersMakePieces(self, i, number);
                        above = &self->mContainers[number + 4];
                        ContainerBodyEnd(&above->mBodies[above->mBody]);
                        above->mBody = 1 - above->mBody;
                        body = &above->mBodies[above->mBody];
                        TransformMake(&self->mContainers[number + 4].mPosition, &self->mContainers[number + 4].mRotation);
                        ContainerBodyInit(body, 0xAB6D5A, 0x11);
                    }
                    if (self->mLevels[place] == 5) {
                        self->mTimers[i] = 32;
                        ContainersJolt(self, i, number, self->mLevels[place], -0x70, 0x20, -80, -52, -80, -80, -240, -80);
                        if (i == 2) {
                            self->mMotions[i].x = -self->mMotions[i].x;
                        }
                    }
                }
            }
        }
    }
    for (i = 0; i < kContainers; i++) {
        if (self->mContainers[i].mChanged != 0) {
            self->mContainers[i].mChanged = 0;
            ContainersUpdateModel(self, i, self->mShown[i]);
        }
    }
}

/* 0, which model, containers' numbers... */
static void ContainersMessages(Containers* self) {
    Message* message;
    s32 count, shown, i;

    count = MessagesFor(self->mName, &message);
    if (count > 0) {
        while (count > 0) {
            switch (message->mWords[0]) {
            case 0:
                shown = message->mWords[1];
                for (i = 2; i < message->mWordCount; i++) {
                    ContainersShow(self, message->mWords[i], shown);
                }
                break;
            }
            message++;
            count--;
        }
    }
}

#define SET_INTS(v, a, b, c, d) \
    v.x = a;                    \
    v.y = b;                    \
    v.z = c;                    \
    v.w = d

/* The gaps behind two of the fallen ones are closed. */
static void ContainersCloseGap(Containers* self, s32 fall) {
    Ints4 from, to;
    s32 ground = MapsGrounds(self->mMap);

    if (fall == 0 && self->mGapWalls[0] == NULL) {
        SET_INTS(from, -5125, 0, -4570, 1750);
        SET_INTS(to, -1900, 0, -4570, 1750);
        self->mGapWalls[0] = fn_7F10C1C8(ground, &from.x, &to.x, 0xF3FFE0);
        SET_INTS(from, -5125, 0, -3925, 1750);
        SET_INTS(to, -1900, 0, -3925, 1750);
        self->mGapWalls[1] = fn_7F10C1C8(ground, &from.x, &to.x, 0xF3FFE0);
    } else if (fall == 2 && self->mGapWalls[2] == NULL) {
        SET_INTS(from, -7100, 0, 2900, 1750);
        SET_INTS(to, -7100, 0, 6025, 1750);
        self->mGapWalls[2] = fn_7F10C1C8(ground, &from.x, &to.x, 0xF3FFE0);
        SET_INTS(from, -7700, 0, 2900, 1750);
        SET_INTS(to, -7700, 0, 6025, 1750);
        self->mGapWalls[3] = fn_7F10C1C8(ground, &from.x, &to.x, 0xF3FFE0);
    }
}

static u8 sFallVibration1[] = {1, 8, 5, 16, 4, 20, 2, 24, 0, 0};
static u8 sFallVibration2[] = {1, 8, 5, 16, 4, 20, 2, 24, 0, 0};

#define SET_PLACE(n, px, py, pz, ax, ay, az)        \
    self->mContainers[n].mPosition.x = px;          \
    self->mContainers[n].mPosition.y = py;          \
    self->mContainers[n].mPosition.z = pz;          \
    self->mContainers[n].mRotation.x = ax;          \
    self->mContainers[n].mRotation.y = ay;          \
    self->mContainers[n].mRotation.z = az

#define CREAK()                                                 \
    if (self->mMode == kModeFight && RandomUnsigned(2) == 0) {  \
        SoundPlayAt(0x70C, &where, 1);                          \
    }

static void ContainersUpdate(Containers* self) {
    Matrix matrix, matrix2;
    Vec4 where, at;
    Body* body;
    s32 step, half, twice, k, i, n, next;
    LooseThing* loose;
    Container* upper;
    s32 number;

    if (lbl_80558E30 != 0) {
        return;
    }
    MapSetCurrent(self->mMap);
    ContainersMessages(self);
    if (self->mMode == kModeFight) {
        loose = self->mLoose;
        for (k = 0; k < kLooseThings; k++, loose++) {
            switch (loose->mState) {
            case 3:
                break;
            case 0:
                loose->mTurn.x = 0;
                loose->mTurn.y -= 0x5A;
                loose->mTurn.z = 0;
                TransformMake(loose->mPosition, loose->mRotation);
                TransformPoints(&loose->mOffset, &at, 1);
                TransformMake(&at, &loose->mTurn);
                fn_7F0427FC(&loose->mBody);
                fn_7F0427FC(&loose->mPart);
                LightsAt(&at, &loose->mLighting, &loose->mBody.mObject->mLights);
                break;
            case 1:
                loose->mTurn.x = 0;
                loose->mTurn.y -= 0x5A;
                loose->mTurn.z = 0;
                TransformMake(&lbl_7F493220, loose->mRotation);
                TransformGet(&matrix);
                TransformMake(loose->mPosition, loose->mRotation);
                TransformPoints(&loose->mOffset, &at, 1);
                TransformMake(&at, &loose->mTurn);
                TransformGet(&matrix2);
                PSMTX44Concat(&matrix, &matrix2, &matrix);
                fn_7F0427FC(&loose->mBody);
                fn_7F0427FC(&loose->mPart);
                LightsAt(&at, &loose->mLighting, &loose->mBody.mObject->mLights);
                break;
            case 2:
                TransformMake(&lbl_7F493220, loose->mRotation);
                TransformGet(&matrix);
                TransformMake(loose->mPosition, loose->mRotation);
                loose->mOffset.y += 300.0f;
                TransformPoints(&loose->mOffset, &at, 1);
                if (k == 2) {
                    at.x = -5600.0f;
                    at.y = 1034.0f;
                    at.z = 3500.0f;
                }
                if (k == 0) {
                    at.x = -2616.0f;
                    at.y = 1034.0f;
                    at.z = -5701.0f;
                }
                loose->mBody.mObject->mFlags |= 0x3000;
                loose->mPart.mObject->mFlags |= 0x3000;
                ContainersBurst(self, &at, &lbl_7F493220, k);
                loose->mState = 3;
                break;
            }
        }
    }
    if (gRavenIsBeaten == 1) {
        ActorEnd(self);
    }
    if (self->mMode == kModeFight) {
        for (n = 0; n < kFalls; n++) {
            self->mIsFree[n] = 1;
        }
        ContainersWatch(self, &gRavenPlace, 10000);
        ContainersWatch(self, &gSnakePosition, 5000);
    }
    ContainersCheckShown(self);
    ContainersCountHits(self);
    ContainersShowDamage(self);
    for (i = 0; i < kFalls; i++) {
        if (self->mTimers[i] != 0 && self->mIsDown[i] == 0) {
            number = NUMBER(self->mFalls[i]);
            next = number + 4;
            upper = &self->mContainers[next];
            VecSubtract(&self->mContainers[number].mPosition, &gSnakePosition, &at);
            SOUND_PLACE(where, at, self->mContainers[number]);
            switch (self->mStates[i]) {
            case 0:
                if (self->mMode == kModeAfter) {
                    switch (i) {
                    case 0:
                        SET_PLACE(7, -4000.0f, 749.0f, -3500.0f, 0x3FF, 0x3FF, -0x1FF);
                        ContainersMoveWalls(self, i, 2);
                        ContainersEndWalls(self, i, 0);
                        self->mLostWalls[i] = 1;
                        break;
                    case 1:
                        SET_PLACE(45, 8000.0f, 749.0f, -750.0f, 0x3FF, 0x800, -0x1FF);
                        ContainersMoveWalls(self, i, 3);
                        ContainersEndWalls(self, i, 0);
                        self->mLostWalls[i] = 1;
                        break;
                    case 2:
                        SET_PLACE(52, -7999.0f, 749.0f, 4999.0f, 0x3FF, 0x400, -0x1FF);
                        ContainersMoveWalls(self, i, 2);
                        ContainersEndWalls(self, i, 0);
                        self->mLostWalls[i] = 1;
                        break;
                    case 3:
                        SET_PLACE(70, 4000.0f, 749.0f, 8000.0f, 0x3FF, -0x3FF, 0x1FF);
                        ContainersMoveWalls(self, i, 2);
                        ContainersEndWalls(self, i, 0);
                        self->mLostWalls[i] = 1;
                        break;
                    }
                    self->mIsDown[i] = 1;
                    ContainersCloseGap(self, i);
                } else if (self->mMode == kModeCleared) {
                    switch (i) {
                    case 0:
                        SET_PLACE(7, -10000.0f, -10000.0f, -10000.0f, 0, 0, 0);
                        ContainersMoveWalls(self, i, 2);
                        self->mContainers[next].mBodies[self->mContainers[next].mBody].mObject->mFlags |= 0x3000;
                        ContainersEndWalls(self, i, 0);
                        self->mLostWalls[i] = 1;
                        break;
                    case 1:
                        SET_PLACE(45, 10000.0f, -10000.0f, -10000.0f, 0, 0, 0);
                        ContainersMoveWalls(self, i, 3);
                        self->mContainers[next].mBodies[self->mContainers[next].mBody].mObject->mFlags |= 0x3000;
                        ContainersEndWalls(self, i, 0);
                        self->mLostWalls[i] = 1;
                        break;
                    case 2:
                        SET_PLACE(52, -10000.0f, -10000.0f, 10000.0f, 0, 0, 0);
                        ContainersMoveWalls(self, i, 2);
                        self->mContainers[next].mBodies[self->mContainers[next].mBody].mObject->mFlags |= 0x3000;
                        ContainersEndWalls(self, i, 0);
                        self->mLostWalls[i] = 1;
                        break;
                    case 3:
                        SET_PLACE(70, 10000.0f, -10000.0f, 10000.0f, 0, 0, 0);
                        ContainersMoveWalls(self, i, 2);
                        self->mContainers[next].mBodies[self->mContainers[next].mBody].mObject->mFlags |= 0x3000;
                        ContainersEndWalls(self, i, 0);
                        self->mLostWalls[i] = 1;
                        break;
                    }
                    self->mIsDown[i] = 1;
                } else {
                    if (self->mMode == kModeFight) {
                        self->mLoose[i].mState = 1;
                    }
                    CREAK();
                    ContainersSlide(self, next, i);
                    ContainersCountDownOnce(self, i);
                }
                break;
            case 1:
                CREAK();
                if (self->mTimers[i] == 32) {
                    ContainersPlaceBarriers(self, i, 0);
                    ContainersMakeBarriers(self, i);
                } else {
                    ContainersEndBarriers(self, i);
                    ContainersPlaceBarriers(self, i, (32 - self->mTimers[i]) * 4);
                    ContainersMakeBarriers(self, i);
                }
                if (i == 0 || i == 1) {
                    upper->mRotation.y += 0x10;
                } else {
                    upper->mRotation.y -= 0x10;
                }
                ContainersSlide(self, next, i);
                ContainersCountDown(self, i);
                ContainersMoveWalls(self, i, 1);
                break;
            case 2:
                ContainersCountDown(self, i);
                ContainersMoveWalls(self, i, 1);
                break;
            case 3:
                step = 32 - self->mTimers[i];
                CREAK();
                half = step / 2;
                twice = step * 2;
                switch (i) {
                case 0:
                    ContainersTip(self, next, i, step, step, -half, step, -half, -half, 2);
                    break;
                case 1:
                    ContainersTip(self, next, i, step, step, half, -half, -half, -twice, 3);
                    break;
                case 2:
                    ContainersTip(self, next, i, twice, -half, -half, step, -half, -twice, 3);
                    break;
                case 3:
                    ContainersTip(self, next, i, step, -step, half, -step, -half, half, 2);
                    break;
                }
                ContainersSlide(self, next, i);
                self->mTimers[i]--;
                if (self->mTimers[i] == 0) {
                    self->mStates[i]++;
                    self->mTimers[i] = 8;
                    switch (i) {
                    case 0:
                        ContainersSetEnd(self, i, 0x380, 0x400, -0x200, -4000, 750, -3500);
                        break;
                    case 1:
                        ContainersSetEnd(self, i, 0x380, 0x800, -0x200, 8000, 750, -750);
                        break;
                    case 2:
                        ContainersSetEnd(self, i, 0x380, 0x400, -0x200, -8000, 750, 5000);
                        break;
                    case 3:
                        ContainersSetEnd(self, i, 0x380, -0x400, 0x200, 4000, 750, 8000);
                        break;
                    }
                    if (self->mMode == kModeFight) {
                        SoundPlayAt(0x70C, &where, 1);
                    }
                }
                break;
            case 4:
                CREAK();
                self->mTimers[i]--;
                PlaceApproach(&self->mContainers[next].mPosition, &self->mMotions[i], 2);
                AnglesApproach(&self->mContainers[next].mRotation, &self->mEnds[i], 2);
                switch (i) {
                case 0:
                    ContainersMoveWalls(self, i, 2);
                    break;
                case 1:
                    ContainersMoveWalls(self, i, 3);
                    break;
                case 2:
                    ContainersMoveWalls(self, i, 2);
                    break;
                case 3:
                    ContainersMoveWalls(self, i, 2);
                    break;
                }
                if (self->mTimers[i] == 0) {
                    self->mStates[i]++;
                    self->mTimers[i] = 8;
                    self->mEnds[i].x = 0x400;
                    if (self->mMode == kModeFight) {
                        SoundPlayAt(0x70B, &where, 1);
                    }
                    NewPadVibration(sFallVibration1, 1);
                    NewPadVibration(sFallVibration2, 2);
                }
                break;
            case 5:
                ContainersCloseGap(self, i);
                self->mTimers[i]--;
                PlaceApproach(&self->mContainers[next].mPosition, &self->mMotions[i], 2);
                AnglesApproach(&self->mContainers[next].mRotation, &self->mEnds[i], 2);
                if (self->mTimers[i] == 0) {
                    ContainersEndWalls(self, i, 0);
                    self->mLostWalls[i] = 1;
                    ContainersEndBarriers(self, i);
                    if (self->mMode == kModeFight) {
                        SoundPlayAt(0x70B, &where, 1);
                    }
                    self->mStates[i]++;
                    self->mTimers[i] = 32;
                    if (self->mMode == kModeFight) {
                        self->mLoose[i].mState = 2;
                    }
                }
                break;
            }
            body = &self->mContainers[next].mBodies[self->mContainers[next].mBody];
            TransformMake(&self->mContainers[next].mPosition, &self->mContainers[next].mRotation);
            fn_7F0427FC(body);
            lbl_80558E34[i] = self->mStates[i];
        }
    }
}

static void ContainerHurt(Container* container, Target* attack, Target* target, s32 hit) {
    if (container->mHit < hit) {
        container->mHit = hit;
    }
}

/* the target's function */
static void ContainerHit(Target* attack, Target* target, void* data) {
    Container* container = data;
    s32 hit = 0;

    if (attack->mSide & 2) {
        if (attack->mKind & 0x40) {
            hit = 2;
        } else if (attack->mKind & 0x80) {
            hit = 2;
        } else if (attack->mKind & 0x200) {
            hit = 2;
        }
    } else if (attack->mSide & 1) {
        if (attack->mKind & 0x10) {
            hit = 1;
        }
    }
    if (hit > 0) {
        ContainerHurt(container, attack, target, hit);
    }
}

static s32 ContainersInitTargets(Containers* self) {
    Vec4 size;
    Vec4 at;
    s32 x;
    s32 z;
    s32 column;
    s32 row;
    s32 y;
    s32 number;
    s32 place;
    Container* container;

    size.x = 1010.0f;
    number = 0;
    place = 0;
    size.y = 885.0f;
    size.z = 760.0f;
    for (row = 0; row < 3; row++) {
        for (column = 0; column < 3; column++) {
            for (y = 0; y < 2; y++) {
                for (z = 0; z < 2; z++) {
                    for (x = 0; x < 2; x++, number++) {
                        if (y == 0) {
                            if (self->mMode == kModeFight) {
                                container = ContainerAtPlace(self, place);
                                TargetInit(&container->mTarget, 0x2001011, self->mMap, 3, &size, &lbl_7F493220);
                                TargetSetFunc(&container->mTarget, ContainerHit, container);
                                TargetSetName(&container->mTarget, 0x1BBBC6);
                                TargetSetKind(&container->mTarget, 0x2C0);
                                TargetAdd(&container->mTarget);
                                at = self->mContainers[number].mPosition;
                                at.y = 875.0f + at.y;
                                TargetSetPlace(&container->mTarget, &at, gCurrentMap);
                            }
                            self->mHits[place] = 0;
                            self->mLevels[place] = 0;
                            self->mLevelsShown[place] = 0;
                            if (x == z) {
                                self->mKinds[place] = 2;
                            } else {
                                self->mKinds[place] = 3;
                            }
                            place++;
                        }
                    }
                }
            }
        }
    }
    self->mFalls[0] = 3;
    self->mFalls[1] = 0x15;
    self->mFalls[2] = 0x18;
    self->mFalls[3] = 0x22;
    for (z = 0; z < kFalls; z++) {
        self->mTimers[z] = 0;
        self->mStates[z] = 0;
        self->mIsFree[z] = 1;
    }
    self->mKinds[self->mFalls[0]] = 0;
    self->mKinds[self->mFalls[1]] = 1;
    self->mKinds[self->mFalls[2]] = 0;
    self->mKinds[self->mFalls[3]] = 1;
    self->mKinds[28] = 4;
    self->mKinds[29] = 5;
    self->mKinds[30] = 5;
    self->mKinds[31] = 4;
    return 1;
}

static s32 ContainersInitWalls(Containers* self) {
    s32 set, which;

    MapSetCurrent(self->mMap);
    self->mWallContainers[0][0] = 3;
    self->mWallContainers[0][1] = 7;
    self->mWallContainers[1][0] = 41;
    self->mWallContainers[1][1] = 45;
    self->mWallContainers[2][0] = 48;
    self->mWallContainers[2][1] = 52;
    self->mWallContainers[3][0] = 66;
    self->mWallContainers[3][1] = 70;
    self->mWallContainers[4][0] = 37;
    self->mWallContainers[4][1] = 39;
    for (set = 0; set < kWallSets; set++) {
        for (which = 0; which < 2; which++) {
            if (set != 4) {
                ContainersShapeWalls(self, set, which, 1);
                ContainersMakeWalls(self, set, which);
            }
        }
    }
    return 1;
}

static void ContainersInitExtra(Containers* self, s32 which, s32 number, s32 name) {
}

static void ContainersInitOne(Containers* self, s32 number, s32 name) {
    Container* container = &self->mContainers[number];
    Body* body;

    container->mBody = 0;
    container->mModel = name;
    body = &container->mBodies[container->mBody];
    TransformMake(&container->mPosition, &container->mRotation);
    ContainerBodyInit(body, name, 0x11);
    fn_7F0427FC(body);
}

static void ContainersInitAll(Containers* self, s32 mode) {
    s32 baseX;
    s32 extra;
    s32 number;
    s32 baseZ;
    s32 x;
    s32 z;
    s32 column;
    s32 row;
    s32 y;

    number = 0;
    for (row = 0; row < 3; row++) {
        baseZ = row * 6000 - 4500;
        for (column = 0; column < 3; column++) {
            baseX = column * 7000 - 7000;
            for (y = 0; y < 2; y++) {
                for (z = 0; z < 2; z++) {
                    for (x = 0; x < 2; x++) {
                        Container* container = &self->mContainers[number];

                        container->mPosition.x = x * 2000 - 1000 + baseX;
                        container->mPosition.y = y * 1750;
                        container->mPosition.z = z * 1500 - 750 + baseZ;
                        container->mRotation.x = 0;
                        if (!(x & 1)) {
                            container->mRotation.y = 0x800;
                        } else {
                            container->mRotation.y = 0;
                        }
                        container->mRotation.z = 0;
                        number++;
                    }
                }
            }
        }
    }
    number = 0;
    extra = 0;
    for (row = 0; row < 3; row++) {
        for (column = 0; column < 3; column++) {
            if (column == 1 && row == 1) {
                ContainersInitOne(self, number, 0xAB6D5A);
                ContainersInitOne(self, number + 1, 0xAB715A);
                switch (mode) {
                case kModeFight:
                case kModeAfter:
                case kModeCleared:
                    ContainersInitOne(self, number + 2, 0xAB715A);
                    break;
                }
                ContainersInitOne(self, number + 3, 0xAB6D5A);
                ContainersInitOne(self, number + 4, 0xAB6D5A);
                ContainersInitOne(self, number + 5, 0xAB715A);
                ContainersInitOne(self, number + 7, 0xAB6D5A);
                number += 8;
            } else if (column == 1 && row == 2) {
                ContainersInitOne(self, number, 0xAB6D5A);
                ContainersInitExtra(self, extra, number, 0x1D484);
                ContainersInitOne(self, number + 1, 0xAB715A);
                ContainersInitExtra(self, extra + 1, number + 1, 0x1D484);
                ContainersInitOne(self, number + 2, 0xAB715A);
                ContainersInitExtra(self, extra + 2, number + 2, 0x1D484);
                ContainersInitOne(self, number + 3, 0xAB6D5A);
                ContainersInitExtra(self, extra + 3, number + 3, 0x1D484);
                extra += 4;
                number += 8;
            } else {
                ContainersInitOne(self, number, 0xAB6D5A);
                ContainersInitOne(self, number + 1, 0xAB715A);
                ContainersInitOne(self, number + 2, 0xAB715A);
                ContainersInitOne(self, number + 3, 0xAB6D5A);
                ContainersInitOne(self, number + 4, 0xAB6D5A);
                ContainersInitOne(self, number + 5, 0xAB715A);
                ContainersInitOne(self, number + 6, 0xAB715A);
                ContainersInitOne(self, number + 7, 0xAB6D5A);
                number += 8;
            }
        }
    }
}

static void ContainersEndAll(Containers* self) {
    s32 i;
    s32 n;
    Container* container;

    for (i = 0; i < kContainers; i++) {
        container = &self->mContainers[i];
        if (container->mBodies[0].mObject != NULL) {
            ContainerBodyEnd(&container->mBodies[0]);
        }
        if (container->mBodies[1].mObject != NULL) {
            ContainerBodyEnd(&container->mBodies[1]);
        }
    }
    for (i = 0; i < kFalls * 2; i++) {
        if (self->mPieceIsThere[i] == 1) {
            ContainerBodyEnd(&self->mPieces[i].mBody);
            self->mPieceIsThere[i] = 0;
        }
    }
    for (i = 0; i < 4; i++) {
        ContainerBodyEnd(&self->mExtras[i].mBody);
    }
    if (self->mMode != kModeScenery) {
        for (i = 0; i < kWallSets; i++) {
            for (n = 0; n < 2; n++) {
                if (i != 4 && n == 0 && self->mLostWalls[i] == 0) {
                    ContainersEndWalls(self, i, n);
                }
            }
        }
        for (i = 0; i < kFalls; i++) {
            if (self->xb150_[i] == 1) {
                ContainersEndBarriers(self, i);
            }
        }
    }
    if (self->mMode == kModeFight) {
        for (i = 0; i < kPlaces; i++) {
            TargetEnd(&self->mContainers[i].mTarget);
        }
        ContainerBodyEnd(&self->mLoose[0].mBody);
        ContainerBodyEnd(&self->mLoose[1].mBody);
        ContainerBodyEnd(&self->mLoose[2].mBody);
        ContainerBodyEnd(&self->mLoose[3].mBody);
        ContainerBodyEnd(&self->mLoose[0].mPart);
        ContainerBodyEnd(&self->mLoose[2].mPart);
    }
}

#define SET_BOX(box, x0, y0, z0, x1, y1, z1) \
    box[0].x = x0;                           \
    box[0].y = y0;                           \
    box[0].z = z0;                           \
    box[1].x = x1;                           \
    box[1].y = y1;                           \
    box[1].z = z1

#define SET_AREA(n, x0, z0, x1, z1)      \
    self->mFallAreas[n].mMinX = x0;      \
    self->mFallAreas[n].mMinZ = z0;      \
    self->mFallAreas[n].mMaxX = x1;      \
    self->mFallAreas[n].mMaxZ = z1

#define SET_MODELS(kind, shown, a, b, c, d, e, f) \
    self->mModels[kind][0][shown] = a;            \
    self->mModels[kind][1][shown] = b;            \
    self->mModels[kind][2][shown] = c;            \
    self->mModels[kind][3][shown] = d;            \
    self->mModels[kind][4][shown] = e;            \
    self->mModels[kind][5][shown] = f

static s32 ContainersInitRest(Containers* self) {
    s32 i;

    for (i = 0; i < kFalls * 2; i++) {
        self->mPieceIsThere[i] = 0;
    }
    for (i = 0; i < kFalls; i++) {
        self->xb150_[i] = 0;
        lbl_80558E34[i] = 0;
        self->mStates[i] = 0;
    }
    for (i = 0; i < kContainers; i++) {
        self->mShown[i] = 0;
        self->mShownBefore[i] = self->mShown[i];
    }
    SET_BOX(self->mUpright, -1000.0f, 0.0f, -750.0f, 1000.0f, 1750.0f, 750.0f);
    SET_BOX(self->mLying, -1000.0f, -750.0f, 0.0f, 1000.0f, 750.0f, 1750.0f);
    SET_AREA(0, -5000, -5500, -2000, -3000);
    SET_AREA(1, 5000, -3000, 9000, 500);
    SET_AREA(2, -9000, 3000, -5000, 6000);
    SET_AREA(3, 2000, 6000, 5000, 9000);
    SET_MODELS(0, 0, 0xAB6D5A, 0xAB6D5B, 0xAB6D5C, 0xAB6D5D, 0x466AF8, 0x466AF9);
    SET_MODELS(0, 1, 0xDBFFFB, 0xEBFFFB, 0xFBFFFB, 0xBFFFC, 0xB5AFD5, 0xC5AFD5);
    SET_MODELS(1, 0, 0xAB715A, 0xAB715B, 0xAB715C, 0xAB715D, 0xAB715D, 0xAB715D);
    SET_MODELS(1, 1, 0xDC003B, 0xEC003B, 0xFC003B, 0xC003C, 0xC003C, 0xC003C);
    SET_MODELS(2, 0, 0xAB6D5A, 0xAB6D5B, 0xAB6D5C, 0xAB6D5D, 0xAB6D5D, 0xAB6D5D);
    SET_MODELS(2, 1, 0xDBFFFB, 0xEBFFFB, 0xFBFFFB, 0xBFFFC, 0xBFFFC, 0xBFFFC);
    SET_MODELS(3, 0, 0xAB715A, 0xAB715B, 0xAB715C, 0xAB715D, 0xAB715D, 0xAB715D);
    SET_MODELS(3, 1, 0xDC003B, 0xEC003B, 0xFC003B, 0xC003C, 0xC003C, 0xC003C);
    SET_MODELS(4, 0, 0xAB6D5A, 0xAB6D5B, 0xAB6D5C, 0xAB6D5D, 0xAB6D5D, 0xAB6D5D);
    SET_MODELS(4, 1, 0xDBFFFB, 0xEBFFFB, 0xFBFFFB, 0xBFFFC, 0xBFFFC, 0xBFFFC);
    SET_MODELS(5, 0, 0xAB715A, 0xAB715B, 0xAB715C, 0xAB715D, 0xAB715D, 0xAB715D);
    SET_MODELS(5, 1, 0xDC003B, 0xEC003B, 0xFC003B, 0xC003C, 0xC003C, 0xC003C);
    ContainersInitAll(self, self->mMode);
    if (self->mMode != kModeScenery) {
        if (ContainersInitWalls(self) < 0) {
            return -1;
        }
        if (ContainersInitTargets(self) < 0) {
            return -1;
        }
    }
    return 1;
}

/* Two levels in each number, for the script. The loop goes four too far, and its counter is used on for lbl_80558E34, where 0 was
 * meant: mistakes of the game. */
static void ContainersReport(Containers* self) {
    ScriptArgs arguments;
    s32 values[22];
    s32* at = values;
    s32 i;

    for (i = 0; i < 20; i++) {
        *at++ = ((self->mLevels[i * 2] & 0xFF) << 8) | (self->mLevels[i * 2 + 1] & 0xFF);
    }
    *at = ((lbl_80558E34[i] & 0xFF) << 8) | (lbl_80558E34[i + 1] & 0xFF);
    *at = ((lbl_80558E34[i + 2] & 0xFF) << 8) | (lbl_80558E34[i + 3] & 0xFF);
    if (self->mScripts[0] >= 0) {
        arguments.mCount = 8;
        arguments.mValues = &values[0];
        ScriptCall(self->mScripts[0], &arguments);
    }
    if (self->mScripts[1] >= 0) {
        arguments.mCount = 8;
        arguments.mValues = &values[8];
        ScriptCall(self->mScripts[1], &arguments);
    }
    if (self->mScripts[2] >= 0) {
        arguments.mCount = 4;
        arguments.mValues = &values[16];
        ScriptCall(self->mScripts[2], &arguments);
    }
}

static void ContainersEnd(Containers* self) {
    s32 k;
    s32 n;
    s32 j;
    s32 i;
    s32 m;

    ContainersEndAll(self);
    if (self->mMode == kModeFight) {
        ContainersReport(self);
    }
    for (i = 0; i < kWallSets; i++) {
        for (j = 0; j < 2; j++) {
            for (k = 0; k < 4; k++) {
                if (self->mWalls[i][j][k] != NULL) {
                    fn_7F10C3F0(self->mWalls[i][j][k]);
                }
            }
        }
    }
    for (j = 0; j < 4; j++) {
        if (self->mGapWalls[j] != NULL) {
            fn_7F10C3F0(self->mGapWalls[j]);
        }
    }
    for (j = 0; j < kWallSets; j++) {
        for (n = 0; n < 2; n++) {
            for (m = 0; m < 2; m++) {
                if (self->mFloors[j][n][m] != NULL) {
                    fn_7F10D51C(self->mFloors[j][n][m]);
                }
            }
        }
    }
    for (i = 0; i < kFalls; i++) {
        for (k = 0; k < 2; k++) {
            if (self->mBarriers[i][k] != NULL) {
                fn_7F10C3F0(self->mBarriers[i][k]);
            }
        }
    }
}

static void ScriptReadShorts(char* at, s16* to, s32 count) {
    s32 i;

    for (i = 0; i < count; i++) {
        at = ScriptMore();
        if (at == NULL) {
            break;
        }
        *to = ScriptValue(at);
        to++;
    }
}

static s32 ContainersInit(Containers* self, s32 name, s32 map) {
    s16 loaded[20];
    char* at;
    s32 i;

    at = ScriptFind('s');
    if (at != NULL) {
        self->mMode = ScriptValue(at);
    } else {
        self->mMode = kModeFight;
    }
    for (i = 0; i < 4; i++) {
        self->mGapWalls[i] = NULL;
    }
    at = ScriptFind('c');
    if (at != NULL) {
        self->mHitsPerLevel = ScriptValue(at);
        if (self->mHitsPerLevel <= 0) {
            self->mHitsPerLevel = 1;
        }
    } else {
        self->mHitsPerLevel = 1;
    }
    self->mName = name;
    self->mMap = map;
    MapSetCurrent(self->mMap);
    if (ContainersInitRest(self) < 0) {
        return -1;
    }
    if (self->mMode == kModeFight) {
        at = ScriptFind('f');
        if (at != NULL) {
            self->mScripts[0] = ScriptValue(at);
        } else {
            self->mScripts[0] = -1;
        }
        at = ScriptFind('g');
        if (at != NULL) {
            self->mScripts[1] = ScriptValue(at);
        } else {
            self->mScripts[1] = -1;
        }
        at = ScriptFind('h');
        if (at != NULL) {
            self->mScripts[2] = ScriptValue(at);
        } else {
            self->mScripts[2] = -1;
        }
        ContainersInitLoose(self);
    }
    if (self->mMode == kModeAfter || self->mMode == kModeCleared) {
        at = ScriptFind('l');
        if (at != NULL) {
            ScriptReadShorts(at, &loaded[0], 8);
        }
        at = ScriptFind('m');
        if (at != NULL) {
            ScriptReadShorts(at, &loaded[8], 8);
        }
        at = ScriptFind('n');
        if (at != NULL) {
            ScriptReadShorts(at, &loaded[16], 4);
        }
        for (i = 0; i < 20; i++) {
            self->mLoadedLevels[i * 2] = (loaded[i] >> 8) & 0xFF;
            self->mLoadedLevels[i * 2 + 1] = loaded[i] & 0xFF;
        }
    }
    self->mIsDown[0] = 0;
    self->mIsDown[1] = 1;
    self->mIsDown[2] = 0;
    self->mIsDown[3] = 1;
    self->mLostWalls[0] = 0;
    self->mLostWalls[1] = 0;
    self->mLostWalls[2] = 0;
    self->mLostWalls[3] = 0;
    return 0;
}

void* NewContainers(s32 name, s32 map) {
    Containers* self = ActorNew(5, 0x2000, sizeof(Containers), 0);

    if (self != NULL) {
        ActorSetFuncs(self, (ActorFunc)ContainersUpdate, (ActorFunc)ContainersEnd);
        if (ContainersInit(self, name, map) < 0) {
            ActorEnd(self);
            return NULL;
        }
    }
    return self;
}
