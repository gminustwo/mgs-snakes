#ifndef GAME_C4_H
#define GAME_C4_H

#include "Engine/Actor.h"
#include "Game/Body.h"
#include "Game/LooseThing.h"
#include "Game/MovingWalls.h"
#include "Game/Target.h"

/* C4, the bomb that sticks where Snake puts it: to walls and floors, or to somebody. */

/* Somebody it can stick to. Only what is used here is known. */
typedef struct C4Holder {
    s32 x0_;
    Body* mBody;                    /* 0x4 */
    s32 x8_;
    s32 mFlags;                     /* 0xC  0x100000: has it stuck to him */
} C4Holder;

/* How it hangs on somebody; whoever makes it may give it one, which it frees. */
typedef struct C4Hold {
    Vec4 mOffset;                   /* 0x00 */
    Angles mTurn;                   /* 0x10 */
    s32 mModel;                     /* 0x18 */
    s32 mPart;                      /* 0x1C */
} C4Hold;
CHECK_SIZEOF(C4Hold, 0x20);

enum { kC4OnBody = 2, kC4OnThing = 3 };         /* C4.mKind; else on a wall or a floor */

enum {                              /* C4.mFlags. Guesses */
    kC4Prepared = 4,                /* made by the stage's script, not by Snake */
    kC4IsHit = 0x10,                /* it was damaged too much */
    kC4GoesOff = 0x20,
    kC4TargetOff = 0x40,            /* TargetEnd was called */
    kC4OnSignal = 0x200,            /* goes off when Snake presses the button */
    kC4Falls = 0x400,               /* what it stuck to is gone */
    kC4HasTime = 0x800,             /* mTime counts */
    kC4Asks = 0x1000,               /* calls the script's function 8057F92C at its end */
    kC4Safe = 0x2000,               /* shots don't harm it */
    kC4Replaced = 0x4000,
    kC4Quiet = 0x8000,              /* goes without an explosion */
    kC4HidesAbove = 0x10000              /* hidden from the views from above */
};

typedef struct C4 {
    Actor mActor;                   /* 0x000 */
    Body mBody;                     /* 0x030 */
    Matrix mMatrix;                 /* 0x05C */
    Lighting mLighting;             /* 0x09C */
    Vec4 mOffset;                   /* 0x11C  from its place to its target's */
    u8 x12c_[0x34];
    Target mTarget;                 /* 0x160 */
    Angles mTurn;                   /* 0x220 */
    void* mHolder;                  /* 0x228  the moving wall or floor, a C4Holder, or NULL */
    C4Hold* mHold;                  /* 0x22C */
    s32 mModel;                     /* 0x230 */
    s32 mKind;                      /* 0x234 */
    s32 mSide;                      /* 0x238  for its explosion */
    s32 mMap;                       /* 0x23C */
    s32 mFlags;                     /* 0x240 */
    s32 mFuse;                      /* 0x244  frames until it goes off, 0: it waits */
    s32 mDamage;                    /* 0x248  what it took so far */
    s32 mDoll;                      /* 0x24C  what shows it on a body (7F2F7418), -1: none */
    s32 mNumber;                    /* 0x250 */
    s32 x254_;                      /* 0x254 */
    u8 x258_[8];
    s32 mScript;                    /* 0x260  its function, or 0 */
    s32 mName;                      /* 0x264  for messages and the script */
    s32 mPart;                      /* 0x268  of the body it is on */
    s32 mTime;                      /* 0x26C  frames that are left, -1: no limit */
    f32 mSize;                      /* 0x270 */
    struct C4* mNext;               /* 0x274 */
    u8 x278_[0x20];
    LooseThing mLoose;              /* 0x298 */
    Rider mRider;                   /* 0x2AC */
    u8 x2bc_[4];
    Matrix* mThingAt;               /* 0x2C0  these three: kC4OnThing */
    Object* mThing;                 /* 0x2C4 */
    s32* mThingMap;                 /* 0x2C8 */
    u8 x2cc_[4];
    u8 mHits;                       /* 0x2D0  bit 0: it was hit */
    u8 x2d1_[3];
    s32 mDelay;                     /* 0x2D4  frames from the signal to its explosion */
    s32 mBlast;                     /* 0x2D8  goes to its explosion: 2: another one close to it is on the list */
    struct C4* mNextBlast;          /* 0x2DC */
} C4;
CHECK_SIZEOF(C4, 0x2E0);
CHECK_OFFSETOF(C4, mTarget, 0x160);
CHECK_OFFSETOF(C4, mNext, 0x274);
CHECK_OFFSETOF(C4, mRider, 0x2AC);

/* All there are: an actor's first fields and an empty C4 where the list begins. */
typedef struct C4List {
    u8 x00_[0x20];
    s32 mCount;                     /* 0x20 */
    s32 mNextNumber;                /* 0x24 */
    u8 x28_[8];
    C4 mHead;                       /* 0x30 */
} C4List;
CHECK_SIZEOF(C4List, 0x310);

extern C4List* lbl_8057F940;        /* NULL: none */
extern C4* lbl_8057F944;            /* those that go off together, by mNextBlast */
extern u8 lbl_80580946;             /* how many of them Snake has laid; 16 are the most */
extern s32 lbl_8057F92C;            /* the script's function for those with kC4Asks */
extern s32 lbl_8057F928;            /* the signal */

/* wall: a ControlWall, or a C4Holder with kC4OnBody */
void* NewC4Detonator(void);         /* waits for the button, and for messages to the name C4 */
void* NewC4(Matrix* at, s32 side, void* wall, s32 kind);

#endif
