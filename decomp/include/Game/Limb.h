#ifndef GAME_LIMB_H
#define GAME_LIMB_H

#include "Engine/Object.h"

/* A chain of an object's parts that is bent until its end reaches a place. The solver is its user's (Game/RexLegs.c). */

typedef struct LimbJoint {
    Vec4 mTurn;                     /* 0x00  a quaternion */
    Vec4 mMax;                      /* 0x10  its angles stay between these, in radians */
    Vec4 mMin;                      /* 0x20 */
    Vec4 mOffset;                   /* 0x30  from the joint before it */
    s32 mPart;                      /* 0x40  the object's */
    f32 mStiffness;                 /* 0x44  a guess: 1 turns all the way */
    u8 x48_[8];
} LimbJoint;
CHECK_SIZEOF(LimbJoint, 0x50);

typedef struct Limb {
    s32 x00_;
    s32 mCount;                     /* 0x04  joints, without the end */
    s32 mTries;                     /* 0x08 */
    Object* mObject;                /* 0x0C */
    Vec4 mGoal;                     /* 0x10 */
    Matrix mRoot;                   /* 0x20  what the first joint hangs on */
    LimbJoint mJoints[1];           /* 0x60  mCount + 1 */
} Limb;
CHECK_OFFSETOF(Limb, mJoints, 0x60);

/* A cubic curve from one place to another, t from 0 to 1; the last two are its directions at both ends. */
void fn_7F10F018(Vec4* to, Vec4* from, Vec4* end, Vec4* leaving, Vec4* arriving, f32 t);
void fn_7F10F10C(Vec4* to, Vec4* from, Vec4* end, Vec4* leaving, Vec4* arriving, f32 t, f32 scale);    /* directions times scale */

Limb* fn_7F10F260(s32 x00, s32 count, Object* object);              /* makes one, NULL: no memory */
void fn_7F10F328(Limb* limb);                                       /* frees it */
void fn_7F10F348(Limb* limb, s32 joint, s32 part);
void fn_7F10F39C(Limb* limb, s32 joint, f32 max, f32 min);          /* about x, */
void fn_7F10F3BC(Limb* limb, s32 joint, f32 max, f32 min);          /* y */
void fn_7F10F3DC(Limb* limb, s32 joint, f32 max, f32 min);          /* and z */

#endif
