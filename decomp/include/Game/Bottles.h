#ifndef GAME_BOTTLES_H
#define GAME_BOTTLES_H

#include "Engine/Actor.h"
#include "Engine/Instances.h"
#include "Engine/Matrix.h"
#include "Engine/Object.h"
#include "Game/BoxSweep.h"
#include "Game/Spots.h"
#include "Game/Target.h"

/* Bottles that stand somewhere and can be shot ("NewPutBottleObject"). One that is hit gets its other model, a pile of slices with a target
 * each: some of them go, others fall, bounce and roll. Written in several files: BottleHit.c, BottleBounce.c, BottleSetup.c,
 * BottleMessages.c and those before them. */

struct Bottles;
struct Bottle;
struct BottleSlice;
typedef s32 (*BottleFunc)(struct Bottles* self, struct Bottle* bottle);             /* 0: it rests */
typedef void (*BottleSliceFunc)(struct Bottles* self, struct BottleSlice* slice);

/* A splinter, drawn by both of the actor's Instances. */
typedef struct BottleSplinter {
    Instance* mInstance;            /* 0x00 */
    s32 mMoves;                     /* 0x04  0: it lies still */
    s16 mTurnX, mTurnY;             /* 0x08 */
    s16 mSpinX, mSpinY;             /* 0x0C */
    Vec4 mPosition;                 /* 0x10 */
    Vec4 mSpeed;                    /* 0x20 */
} BottleSplinter;
CHECK_SIZEOF(BottleSplinter, 0x30);

/* A slice of a broken bottle. The model's parts are its slices, and then their other sides. */
typedef struct BottleSlice {
    Angles mRotation;               /* 0x00 */
    Angles mSpin;                   /* 0x08 */
    Vec4 mPosition;                 /* 0x10 */
    Vec4 mSpeed;                    /* 0x20 */
    ObjectPart* mPart;              /* 0x30 */
    ObjectPart* mInside;            /* 0x34 */
    struct Bottle* mBottle;         /* 0x38 */
    Target* mTarget;                /* 0x3C */
    BottleSliceFunc mAct;           /* 0x40  or NULL */
} BottleSlice;
CHECK_SIZEOF(BottleSlice, 0x44);

typedef struct Bottle {
    Angles mRotation;               /* 0x00 */
    Angles mSpin;                   /* 0x08 */
    Vec4 mPosition;                 /* 0x10 */
    Vec4 mSpeed;                    /* 0x20 */
    u8 x30_[0x10];
    s32 mColor;                     /* 0x40  its splinters': 0xRRGGBB */
    Object* mObject;                /* 0x44 */
    Model* mWhole;                  /* 0x48 */
    Model* mBroken;                 /* 0x4C */
    BottleSlice* mSlices;           /* 0x50  half as many as mBroken has parts */
    BottleFunc mAct;                /* 0x54 */
    Lighting mLighting;             /* 0x58 */
    struct Bottles* mOwner;         /* 0xD8 */
    Target* mTargets;               /* 0xDC  its own, then the slices'; also their memory */
    TargetDamage* mDamages;         /* 0xE0 */
    s32 xe4_[8];
} Bottle;
CHECK_SIZEOF(Bottle, 0x104);
CHECK_OFFSETOF(Bottle, mLighting, 0x58);

enum {                              /* BottleBarrier.mKind */
    kBarrierBox = -1,
    kBarrierRamp = -2,              /* a box as well, for the corners of a thing (a guess) */
    kBarrierPlane = -3,
    kBarriersEnd = -255
};

/* What the bottles stand on and bump into, one after the other. The first size alone (0x10 bytes) for a level of any other kind. */
typedef struct BottleBarrier {
    Vec4 mMiddle;                   /* 0x00  w: its kind; not a negative one: half the depth of a shelf (a guess) */
    Vec4 mSize;                     /* 0x10  from the middle; w, of kBarrierRamp: which axis counts */
} BottleBarrier;
CHECK_SIZEOF(BottleBarrier, 0x20);

enum { kBottleSplinters = 20, kBottlesBit = 0x80000000 };

typedef struct Bottles {
    ActorListEnd mActor;            /* 0x000  an Actor's first fields */
    Instances* mSplinterInsides;    /* 0x020 */
    Instances* mSplinterInstances;  /* 0x024 */
    BottleSplinter mSplinters[kBottleSplinters];    /* 0x028 */
    s32 mNextSplinter;              /* 0x3E8  kBottlesBit: some of them move */
    Bottle* mBottles;               /* 0x3EC */
    s32 mCount;                     /* 0x3F0  kBottlesBit: none of them moves */
    s32 mBrokenCount;               /* 0x3F4  hits, really */
    s32 x3f8_;
    s32 mName;                      /* 0x3FC */
    s32 mMap;                       /* 0x400 */
    s32 mHalfScript;                /* 0x404  runs when three of four are hit (a guess), */
    s32 mQuarterScript;             /* 0x408  when a quarter is */
    CollideBox* mBoxes;             /* 0x40C  what the splinters fall on */
    s32 mBoxesNumber;               /* 0x410  the option 'h' */
    BottleBarrier* mBarriers;       /* 0x414 */
    s32 mGrounds;                   /* 0x418 */
    Spot mSpot;                     /* 0x41C  where guards look after it broke (a guess) */
} Bottles;
CHECK_OFFSETOF(Bottles, mNextSplinter, 0x3E8);
CHECK_OFFSETOF(Bottles, mSpot, 0x41C);
CHECK_SIZEOF(Bottles, 0x43C);

/* What the files of the bottles have in common. */
static const f32 kNone = 0.0f;
static const f32 kPi = 3.1415927f;
static const f32 kHalfTurn = 2048.0f;

enum { kPartHidden = 0x3000 };

/* an angle from -2048 up to 2047, in radians */
#define RADIANS(angle) (kPi * (((angle) & 0xFFF) - ((((angle) & 0xFFF) >> 11) << 12)) / kHalfTurn)
#define SLICE_HIDE(slice)                       \
    (slice)->mTarget->mFlags |= kTargetOff;     \
    (slice)->mPart->mFlags |= kPartHidden;      \
    (slice)->mInside->mFlags |= kPartHidden

INLINE void MatrixTurnXZY(Matrix* to, Matrix* from, const Angles* by) {
    s16 angle = by->x;

    MatrixTurnX(from, to, RADIANS(angle));
    angle = by->z;
    MatrixTurnZ(to, to, RADIANS(angle));
    angle = by->y;
    MatrixTurnY(to, to, RADIANS(angle));
}

/* Game/Bottles.c */
void* NewPutBottles(s32 name, s32 map);                 /* 7F320D4C  "NewPutBottleObject" */
void BottleEnd(Bottle* bottle);                         /* 7F320AD0 */
void BottlesThrowSplinters(Bottles* self, const Vec4* at, const Vec4* way, s32 count, s32 color, f32 strength);      /* 7F321098  way: or NULL */
void SlicePlace(BottleSlice* slice, s32 map);           /* 7F321704  draws it where it is now */
s32 BottleRests(Bottles* self, Bottle* bottle);         /* 7F3219C8 */
s32 BottleMoveSlices(Bottles* self, Bottle* bottle);    /* 7F3219D0 */
void SliceFollows(Bottles* self, BottleSlice* slice);   /* 7F321E70  it does what the one before it does */
void SliceFalls(Bottles* self, BottleSlice* slice);     /* 7F3222DC */
void SliceSlides(Bottles* self, BottleSlice* slice);    /* 7F322638  wobbling */

/* Game/BottleHit.c */
void BottleUseMap(Bottles* self, Bottle* bottle);       /* 7F3227F0  what is made next goes to their map, unless the color has 0x1000000 */
void BottleTargetHit(Target* attack, Target* target, void* data);          /* 7F322F40  data: the slice */

/* Game/BottleBounce.c. target: the thing's, for its corners. What it ran into, as bits; 4: the ground or something to stand on */
s32 BottleBounce(Bottles* self, Vec4* place, Vec4* speed, const Vec4* bounce, Target* target, f32 radius);         /* 7F323AE4 */

/* Game/BottleSetup.c. 0, or -1 when something is missing */
void BottlesMakeSpot(Bottles* self);                    /* 7F323BCC */
s32 BottlesMakeSplinters(Bottles* self, s32 map);       /* 7F323C38 */
void BottlesFindModels(void);                           /* 7F324190  its table of models */
s32 BottleUseModel(Bottle* bottle, s32 map, Model* model, s32 flags);      /* 7F324244  0x20: the slices as well */
s32 BottlesReadBarriers(Bottles* self, s32 map);        /* 7F3245E0  the options 's' and 'h' */
s32 BottlesMake(Bottles* self, s32 map);                /* 7F324970 */

/* Game/BottleMessages.c */
void BottlesReadBreak(Bottles* self);                   /* 7F324BA4  the option 'B' */
void BottlesReadMessages(Bottles* self);                /* 7F324DBC  every frame */

#endif
