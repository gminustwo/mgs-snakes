#ifndef GAME_BREAKOBJECT_H
#define GAME_BREAKOBJECT_H

#include "Engine/Actor.h"
#include "Engine/Instances.h"
#include "Engine/Light.h"
#include "Engine/Object.h"
#include "Game/BoxSweep.h"
#include "Game/LightsScaled.h"
#include "Game/Spots.h"
#include "Game/Target.h"

/* Things that can be shot to pieces ("NewPutBreakObject"), many of one model: bottles on a shelf and the like. A thing that is hit takes
   the shape of a second model whose parts fly off on their own, a third model gives small bits that fly with them. The things may stand
   on a base, a model that stays. Four files share this one (Game/BreakObject.c, BreakObjectHit.c, BreakObjectInit.c,
   BreakObjectReset.c). */

struct BreakObject;
struct BreakThing;

/* a frame of a thing; 1: it goes on, 0: it is at rest */
typedef s32 (*BreakThingFunc)(struct BreakObject* self, struct BreakThing* thing);

/* what a piece or a bit does (mState) */
#define kBreakRests 0
#define kBreakFlies 1
#define kBreakSettles 2             /* it lies on the ground and turns flat */

/* A part of a broken thing. */
typedef struct BreakPiece {
    Vec4 mPlace;                    /* 0x00 */
    Vec4 mStep;                     /* 0x10  a frame */
    Angles mAngles;                 /* 0x20 */
    Angles mTurn;                   /* 0x28  a frame */
    s32 mState;                     /* 0x30 */
    ObjectPart* mPart;              /* 0x34 */
    u8 x38_[4];
    s32 mIsLoud;                    /* 0x3C  it hasn't made its sound yet */
} BreakPiece;
CHECK_SIZEOF(BreakPiece, 0x40);

typedef struct BreakThing {
    Vec4 mPlace;                    /* 0x000 */
    Vec4 mStep;                     /* 0x010 */
    Angles mAngles;                 /* 0x020 */
    Angles mTurn;                   /* 0x028 */
    BreakThingFunc mMove;           /* 0x030  or NULL */
    Object* mObject;                /* 0x034 */
    s32 mPieceCount;                /* 0x038  0: it is whole */
    union {
        BreakPiece* mPieces;        /* 0x03C */
        Vec4* mFollows;             /*        one of the two that go with a figure's feet: where it is to be */
    };
    Target mTarget;                 /* 0x040 */
    TargetDamage mDamage;           /* 0x100 */
    struct BreakObject* mOwner;     /* 0x120 */
    u8 x124_[0xC];
} BreakThing;
CHECK_SIZEOF(BreakThing, 0x130);

/* A small bit of the third model. */
typedef struct BreakBit {
    Vec4 mPlace;                    /* 0x00 */
    Vec4 mStep;                     /* 0x10 */
    s16 mPitch, mYaw;               /* 0x20 */
    s16 mPitchTurn, mYawTurn;       /* 0x24 */
    s32 mState;                     /* 0x28 */
    Instance* mInstance;            /* 0x2C */
} BreakBit;
CHECK_SIZEOF(BreakBit, 0x30);

/* What the things stand on. */
typedef struct BreakBase {
    Object* mObject;                /* 0x000 */
    Angles mAngles;                 /* 0x004 */
    u8 x00c_[8];
    Vec4 mPlace;                    /* 0x014 */
    s16 x024_[5];                   /* 0x024  one for each part */
    s16 x02e_[5];                   /* 0x02E */
    s32 x038_;                      /* 0x038 */
    CollideBox* mBox;               /* 0x03C */
    s32 x040_;                      /* 0x040 */
    Lighting mLighting;             /* 0x044 */
    u8 x0c4_[0xC];
    Target mTarget;                 /* 0x0D0 */
    TargetDamage mDamage;           /* 0x190 */
} BreakBase;
CHECK_SIZEOF(BreakBase, 0x1B0);

enum {                              /* BreakObject.mFlags, the script's option 'f' */
    kBreakThingsMeet = 1,           /* things push each other */
    kBreakRealSize = 2,             /* boxes are made from the parts' points, as they are turned */
    kBreakThingsStay = 8,
    kBreakLieFlatX = 0x10,          /* pieces come to rest at a quarter turn about x */
    kBreakLieFlatZ = 0x40,          /* or about z */
    kBreakLieFlat = 0x70,
    kBreakNoObject = 0x80,          /* the base isn't drawn */
    kBreakNoWall = 0x100,           /* the base is in nobody's way */
    kBreakFallSounds = 0x200,       /* mFallSound is the first of four */
    kBreakSounds = 0x400,           /* mBreakSound too */
    kBreakBurst = 0x800,            /* pieces fly the same way whatever their size */
    kBreakBulletsOnly = 0x1000,     /* blasts don't break them (a guess) */
    kBreakOnBase = 0x10000000       /* there is a base */
};

/* mCount and mNextBit carry this flag: nothing moves, no need to look */
#define kBreakAllRest 0x08000000

enum { kBreakBits = 10 };

typedef struct BreakObject {
    ActorListEnd mActor;            /* 0x000  an Actor's first fields */
    s32 mName;                      /* 0x020 */
    s32 mMap;                       /* 0x024 */
    s32 mFlags;                     /* 0x028 */
    s32 mScript;                    /* 0x02C  runs when one breaks; 0: none */
    f32 mPush;                      /* 0x030  how fast pieces fly: a factor, */
    f32 mPushUp;                    /* 0x034  and upwards, before it */
    f32 x038_;                      /* 0x038 */
    Vec4 mSize;                     /* 0x03C  half a whole thing's */
    BreakThing* mThings;            /* 0x04C */
    s32 mCount;                     /* 0x050  | kBreakAllRest */
    Model* mBrokenModel;            /* 0x054 */
    s32 mBreakSound;                /* 0x058 */
    s32 mFallSound;                 /* 0x05C */
    BreakThing* mSpareThings;       /* 0x060  the next two for BreakFollowFeet */
    s32 mSpares;                    /* 0x064  how many pairs are left */
    BreakBase* mBase;               /* 0x068 */
    s32 mSpill;                     /* 0x06C  what else comes out: 2, 3, 4: ketchup, 5 and others: smoke; -1: nothing */
    s32 mGrounds;                   /* 0x070 */
    CollideBox* mBoxes;             /* 0x074  what pieces bounce off */
    Instances* mInstances[2];       /* 0x078  the bits; or NULL */
    BreakBit mBits[kBreakBits];     /* 0x080 */
    s32 mNextBit;                   /* 0x260  | kBreakAllRest */
    s32 mTime;                      /* 0x264  frames in which pieces still move */
    Spot mSpot;                     /* 0x268  for whoever looks for the things */
    Lighting mLighting;             /* 0x288 */
} BreakObject;
CHECK_OFFSETOF(BreakObject, mBits, 0x80);
CHECK_OFFSETOF(BreakObject, mSpot, 0x268);
CHECK_SIZEOF(BreakObject, 0x308);

/* Game/BreakObject.c */
extern s32 gBreakSoundWait;                                                 /* 80581608  frames until a piece may sound again */
extern s32 gBreakObjects;                                                   /* 8058160C  how many there are */
void BreakThingFree(BreakThing* thing);                                     /* 7F32F518 */
f32 PartBounds(ObjectPart* part, Vec4* size, Vec4* middle, Model* model);   /* 7F32F82C  the box around it, half its size; returns -its lowest y */
void BreakBitsStart(BreakObject* self, s32 count, Vec4* at, Vec4* push, f32 spread, f32 up);        /* 7F32FB98 */
void BreakBitsMove(BreakObject* self, BreakBit* bits, s32 count);           /* 7F330138 */
s32 BreakThingBroken(BreakObject* self, BreakThing* thing);                 /* 7F3308C4  the BreakThingFunc of one in pieces */
s32 BreakThingFalls(BreakObject* self, BreakThing* thing);                  /* 7F33099C  of a whole one */
void* NewBreakObject(s32 name, s32 map);                                    /* 7F32F784 */

/* Game/BreakObjectHit.c */
s32 BreakThingFollows(BreakObject* self, BreakThing* thing);                /* 7F330C04 */
s32 BreakThingRests(BreakObject* self, BreakThing* thing);                  /* 7F330C74 */
void BreakThingsMove(BreakObject* self);                                    /* 7F330C7C */
void BreakThingHit(Target* attack, Target* target, void* data);             /* 7F330D1C */

/* Game/BreakObjectInit.c */
void BreakObjectInitSpot(BreakObject* self);                                /* 7F3315BC */
void BreakObjectInitBroken(BreakObject* self);                              /* 7F331620  with the option 'B' they are broken from the start */
s32 BreakObjectInitBoxes(BreakObject* self, s32 map);                       /* 7F331828  -1: no boxes */
s32 BreakThingSetModel(BreakThing* thing, Model* model, s32 flags, BreakThingFunc move);            /* 7F331F54 */
s32 BreakObjectInitThings(BreakObject* self, s32 map);                      /* 7F3323FC */

/* Game/BreakObjectReset.c */
void BreakAll(BreakObject* self);                                           /* 7F332CDC  all lie in pieces on the ground */
void BreakObjectMessages(BreakObject* self);                                /* 7F332F78 */

#endif
