#ifndef GAME_HANGING_H
#define GAME_HANGING_H

#include "Engine/Light.h"
#include "Engine/ScratchStack.h"
#include "Game/Body.h"

/* Things that hang on a body's parts: gear, a C4 charge, a book. There are four ways to move with the part, each with a struct of its own; the
   actors that have them are Game/GearPieces.c (one for each body) and Game/Hangings.c (one for all, which can also let them fall). All
   structs begin with the thing's lighting and what turns it on its part. */

enum {
    kHangSwings = 1,                /* swings on the point it hangs on */
    kHangBetween = 2,               /* turns so that it points to a place on another part */
    kHangLater = 3,                 /* follows the part some frames late */
    kHangLags = 4,                  /* on the part, but its far end comes some frames late */
    kHangFalls = 15,                /* it has come off */
    kHangLaterFree = 19             /* kHangLater, up and down as far as it likes */
};

typedef struct HangSwing {
    Lighting mLighting;             /* 0x000 */
    Matrix mTurn;                   /* 0x080 */
    Matrix xc0_;                    /* 0x0C0 */
    Vec4 mPlace;                    /* 0x100  on the part */
    Vec4 mAxis;                     /* 0x110  its longest one */
    Vec4 mWays;                     /* 0x120  the directions it can swing to: 0 or 1 (a guess) */
    s32 mWayCount;                  /* 0x130  how many; only 1 makes a difference */
    Matrix* mPartMatrix;            /* 0x134 */
    Body* mBody;                    /* 0x138 */
    s32 mPart;                      /* 0x13C */
    f32 x140_;                      /* 0x140  0.001 */
    f32 mKeeps;                     /* 0x144  so much of its speed stays */
    f32 mBounce;                    /* 0x148  off the body (a guess) */
    f32 mSin, mCos;                 /* 0x14C  of half the angle it can swing to */
    f32 mPushSize;                  /* 0x154  of the body's parts, for PartsPushSlow */
    Vec4 mLastPlace;                /* 0x158  where it hung */
    Vec4 mEnd;                      /* 0x168  where its far end is */
    Vec4 x178_;                     /* 0x178  how far the place went; nobody here reads it */
    Vec4 mSpeed;                    /* 0x188  of the far end, a frame */
    s32 mIsNew;                     /* 0x198  or its body jumped: what it knows of the frames before is of no use */
} HangSwing;
CHECK_SIZEOF(HangSwing, 0x19C);
CHECK_OFFSETOF(HangSwing, mBody, 0x138);

typedef struct HangBetween {
    Lighting mLighting;             /* 0x000 */
    Matrix mTurn;                   /* 0x080 */
    Vec4 mPlace;                    /* 0x0C0 */
    Vec4 mEnd;                      /* 0x0D0  what it points to, on mEndPart */
    Vec4 mAxis;                     /* 0x0E0 */
    Matrix* mPartMatrix;            /* 0x0F0 */
    Matrix* mEndMatrix;             /* 0x0F4 */
    Body* mBody;                    /* 0x0F8 */
    s32 mPart;                      /* 0x0FC */
    s32 mEndPart;                   /* 0x100 */
    Vec4 mLastTurn;                 /* 0x104  a quaternion; nobody reads it */
    s32 mIsNew;                     /* 0x114 */
} HangBetween;
CHECK_SIZEOF(HangBetween, 0x118);

typedef struct HangLater {
    Lighting mLighting;             /* 0x00 */
    Matrix mTurn;                   /* 0x80 */
    Vec4 mPlace;                    /* 0xC0 */
    Matrix* mPartMatrix;            /* 0xD0 */
    Body* mBody;                    /* 0xD4 */
    s32 mPart;                      /* 0xD8 */
    Matrix* mMatrices;              /* 0xDC  mDelay of them, in turn */
    f32* mHeights;                  /* 0xE0  and the heights, in the same block of memory */
    s32 mNow;                       /* 0xE4 */
    s32 mDelay;                     /* 0xE8  frames */
    s32 mIsNew;                     /* 0xEC */
} HangLater;
CHECK_SIZEOF(HangLater, 0xF0);

typedef struct HangLag {
    Lighting mLighting;             /* 0x00 */
    Matrix mTurn;                   /* 0x80 */
    Vec4 mPlace;                    /* 0xC0 */
    Vec4 mAxis;                     /* 0xD0 */
    Matrix* mPartMatrix;            /* 0xE0 */
    Body* mBody;                    /* 0xE4 */
    s32 mPart;                      /* 0xE8 */
    Vec4* mEnds;                    /* 0xEC  where its far end was, mDelay of them in turn */
    s32 mNow;                       /* 0xF0 */
    s32 mDelay;                     /* 0xF4  frames */
    f32 mSin, mCos;                 /* 0xF8  of half the angle it can lag behind */
    s32 mIsNew;                     /* 0x100 */
} HangLag;
CHECK_SIZEOF(HangLag, 0x104);

typedef struct HangFall {
    s32 mFrames;                    /* 0x00  until it is gone */
    f32 mGround;                    /* 0x04  how high the ground is */
    Vec4 mStep;                     /* 0x08  w: 1 after it has hit the ground */
} HangFall;
CHECK_SIZEOF(HangFall, 0x18);

s32 HangSwingMeasure(Object* object, HangSwing* self);                      /* as HangBetweenMeasure */
void HangSwingReset(HangSwing* self);                                       /* forgets how it swung */
void HangSwingMove(Object* object, HangSwing* self);                        /* moves it */
void HangSwingSet(HangSwing* self, Object* object, const Vec4* axis, const Angles* turn, Body* body, s32 part, const Vec4* place, const s32* ways,
                  s32 angle, f32 pushSize);                                        /* fills it in; ways: for x, y, z whether it swings (a guess) */

s32 HangBetweenMeasure(Object* object, HangBetween* self);                  /* finds the axis */
void HangBetweenMove(Object* object, HangBetween* self);
void HangBetweenSet(HangBetween* self, Object* object, const Vec4* axis, const Angles* turn, Body* body, s32 part, const Vec4* place, s32 endPart,
                    const Vec4* end);

s32 HangLaterAlloc(HangLater* self);                                        /* 0: no memory */
void HangLaterReset(HangLater* self);
void HangLaterFree(HangLater* self);
void HangLaterMove(Object* object, HangLater* self);
void HangLaterMoveFree(Object* object, HangLater* self);
void HangLaterSet(HangLater* self, Object* object, const Angles* turn, Body* body, s32 part, const Vec4* place, s32 delay);

void HangLagMeasure(Object* object, HangLag* self);
s32 HangLagAlloc(HangLag* self);
void HangLagReset(HangLag* self);
void HangLagFree(HangLag* self);
void HangLagMove(Object* object, HangLag* self);
void HangLagSet(HangLag* self, Object* object, const Vec4* axis, const Angles* turn, Body* body, s32 part, const Vec4* place, s32 angle, s32 delay);

void HangFallStart(Object* object, HangFall* self, Vec4* from);       /* away from there */
s32 HangFallMove(Object* object, HangFall* self);                           /* 0: it is over */

/* Game/Hangings.c, one actor for all that hangs on somebody for a while. The number of a thing is -1 when there was no memory.
   (fn_7F2F6F10 and fn_7F2F6FA4, which let a body's things go, are in Game/Effects.h.) */
s32 fn_7F2F7418(s32 model, const Angles* turn, Body* body, s32 part, const Vec4* place, s32 delay);     /* a kHangLater; its number */
s32 fn_7F2F7610(s32 model, const Vec4* axis, const Angles* turn, Body* body, s32 part, const Vec4* place, s32 angle, s32 delay);   /* a kHangLags */
void fn_7F2F6B9C(s32 number);                                               /* takes it off */
void fn_7F2F7248(s32 number, s32 isWarm);
void fn_7F2F720C(Body* body, s32 effect, s32 frames, s32 spread);           /* fn_7F2F6FA4 for all kinds */

#endif
