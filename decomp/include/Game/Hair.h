#ifndef GAME_HAIR_H
#define GAME_HAIR_H

#include "Engine/Object.h"
#include "Game/Body.h"
#include "Game/Target.h"

/* Hair and the like: a model whose bones swing, hung on up to 16 parts of a figure. The functions that work with it are 7F2F91DC-7F2FBCD4
   and 7F305A40-7F305EE4; the struct is read from them, most names are guesses. HairNew itself is in Game/Effects.h.
   Its points are the model's bones, one more at the end of each chain and one at the very end. */

enum { kHairRoots = 16, kHairPushParts = 32 };

typedef struct HairPart {
    Object* mObject;                /* 0x000 */
    Lighting mLighting;             /* 0x004 */
    Vec4 mBodyAt;                   /* 0x084  where the body was in the last frame */
    Matrix mMatrix;                 /* 0x094  where the hair begins, seen from the part */
    Matrix* mParents[kHairRoots];   /* 0x0D4  the parts' matrices; NULL: that root hangs on another bone */
    Body* mBody;                    /* 0x114  whom it hangs on, or NULL */
    s32 mParts[kHairRoots];         /* 0x118  on which parts, -1: none */
    s32 mRootCount;                 /* 0x158  the first bones, those that don't swing */
    s32 mPartCount;                 /* 0x15C  the bones */
    s32 mPointCount;                /* 0x160 */
    Vec4* mPoints;                  /* 0x164  one block of memory for this and the next ones: where each point is, */
    Vec4* mSpeeds;                  /* 0x168 */
    Vec4* mBack;                    /* 0x16C  what pulls it back to its shape */
    Vec4* mTurns;                   /* 0x170  quaternions */
    Matrix* mMatrices;              /* 0x174 */
    Vec4* mOffsets;                 /* 0x178  from the point it hangs on */
    s32* mParentOf;                 /* 0x17C  the number of that point */
    s32* mRootOf;                   /* 0x180  and of the root */
    f32 mMass;                      /* 0x184 */
    f32 x188_;                      /* 0x188  how much of the wind it takes */
    f32 mInverseMass;               /* 0x18C */
    f32 x190_;                      /* 0x190  how much its speed brakes it, below 0 */
    f32 x194_;                      /* 0x194  what an obstacle leaves of its speed, below 0 */
    s32 mDistance;                  /* 0x198  how far it stays from walls and the ground */
    f32 x19c_;                      /* 0x19C  how stiff it is */
    f32 mSize;                      /* 0x1A0  how much larger than its parts the body counts */
    f32 mAlong, mAlongY;            /* 0x1A4  how much of the body's way it goes along */
    s32 mPushCount;                 /* 0x1AC  how many parts of the body push it, -1: all, 0: none */
    u8 mPushParts[kHairPushParts];  /* 0x1B0 */
    s32 mIsAlone;                   /* 0x1D0  1: it is seen even when the body isn't */
    s32 mIsShown;                   /* 0x1D4 */
    s32 x1d8_;                      /* 0x1D8 */
    Model* mModel;                  /* 0x1DC  whose parts count for the body's, or NULL */
    u32 mHideFlags;                 /* 0x1E0  the object's flags when it isn't seen */
    s32 mRuns;                      /* 0x1E4  0: it hangs still, 2: it begins anew */
    f32 mPush;                      /* 0x1E8  how much stronger than usual gravity is, upwards, */
    s32 mPushFrames;                /* 0x1EC  how long, -1: always, */
    s32 mFadeFrames;                /* 0x1F0  and until it is gone after that */
    Target* mTargets;               /* 0x1F4  one for each point, only without a body */
} HairPart;
CHECK_SIZEOF(HairPart, 0x1F8);
CHECK_OFFSETOF(HairPart, mTargets, 0x1F4);

/* The bones follow the model's header. */
typedef struct HairBone {
    s32 mName;                      /* 0x00 */
    s32 mParent;                    /* 0x04 */
    Vec mAt;                        /* 0x08  seen from its parent */
    Vec mPlace;                     /* 0x14  and in the model (a guess) */
    u8 x20_[0x20];
} HairBone;
CHECK_SIZEOF(HairBone, 0x40);

void fn_7F305A40(HairPart* hair);                                               /* it hangs still as the model has it */
void fn_7F305EE4(struct Target* attack, struct Target* target, void* speed);    /* something touches one of its points */

/* For a model of its own: which setting, which part of the body, its box of parts that push it. */
void* fn_7F2FD26C(s32 name, s32 model, s32 setting, Body* body, s32 part, const Vec4* at, const Angles* turn, s32 pushCount, s32 isAlone,
                  s32 x1d8, s32 pushModel, f32 size);
void* HairScript(s32 name);         /* 7F2FCD3C  the same from a stage's script */

#endif
