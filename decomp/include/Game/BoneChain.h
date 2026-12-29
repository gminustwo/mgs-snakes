#ifndef GAME_BONECHAIN_H
#define GAME_BONECHAIN_H

#include "Engine/Object.h"
#include "Game/Body.h"

/* The bones of a model swing one below the other: a strip of cloth that hangs from a part of a figure (Game/ClothStrip.c, and Game/BoneChain.c
   and BoneChainReset.c for how it moves). Its points are places in the world, one for each part of the model. */

/* How one kind of strip moves. */
typedef struct ChainKind {
    f32 x00_;                       /* 0x00 */
    f32 mMass;                      /* 0x04 */
    f32 x08_;                       /* 0x08 */
    f32 x0c_;                       /* 0x0C */
    s32 x10_;                       /* 0x10 */
    f32 x14_;                       /* 0x14 */
    f32 x18_;                       /* 0x18 */
} ChainKind;
CHECK_SIZEOF(ChainKind, 0x1C);
extern const ChainKind lbl_7F467BE8[12];

typedef struct BoneChain {
    Matrix mMatrix;                 /* 0x00  where it begins, seen from the part */
    Matrix* mParent;                /* 0x40  that part's; NULL: it hangs in the world */
    Body* mBody;                    /* 0x44  whom it hangs on, or NULL */
    s32 mPart;                      /* 0x48 */
    Vec4 mRoot;                     /* 0x4C  the part's place in the last frame (a guess) */
    f32 x5c_;                       /* 0x5C  ChainKind's x00_: how much of the wind it takes */
    f32 mMass;                      /* 0x60 */
    f32 mInverseMass;               /* 0x64 */
    f32 x68_;                       /* 0x68  -x08_: how much its speed slows it down */
    f32 x6c_;                       /* 0x6C  -x0c_: the same against what it touches */
    s32 x70_;                       /* 0x70  x10_: how far it stays from the ground and walls */
    f32 mSize;                      /* 0x74  how much larger than its parts the body counts */
    s32 x78_;                       /* 0x78  it is kept out of the body and the ground; without a body off walls too */
    s32 mIsShown;                   /* 0x7C  even when the body isn't */
    s32 x80_;                       /* 0x80  the second bone is held like the first */
    Vec4* mPoints;                  /* 0x84  of each bone; one block of memory for all three */
    Vec4* mSpeeds;                  /* 0x88 */
    Vec4* mForces;                  /* 0x8C  what holds them where they hang by themselves, seen from the first (a guess) */
    u8 x90_[4];
    Model* mModel;                  /* 0x94  whose parts count for the body's, or NULL */
    f32 x98_;                       /* 0x98  x14_: how much of its first point's way all others go with it: across, */
    f32 x9c_;                       /* 0x9C  x18_: and up */
} BoneChain;
CHECK_SIZEOF(BoneChain, 0xA0);

s32 ScriptModelName(s32* name);                                 /* the script's option n; 0: there is none */
void BoneChainReset(Object* object, BoneChain* chain);         /* all bones hang as the model has them */
s32 BoneChainMake(Object* object, BoneChain* chain);          /* its memory; 0: there is none */
void BoneChainFree(Object* object, BoneChain* chain);         /* frees it */
void BoneChainMove(Object* object, u32 grounds, BoneChain* chain, Vec4* push);    /* its frame */

#endif
