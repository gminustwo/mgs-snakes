#ifndef GAME_JEEPSNAKE_H
#define GAME_JEEPSNAKE_H

#include "Engine/Actor.h"
#include "Game/JeepChase.h"
#include "Game/Target.h"

/* Snake in the jeep of the chase, behind its gun. Game/JeepSnake.c makes and ends him, Game/JeepSnakeGun.c is what he does. */

struct JeepSnake;
typedef void (*JeepSnakeFunc)(struct JeepSnake* self, s32 time);

typedef struct JeepSnake {
    Actor mActor;                   /* 0x000 */
    Control* mJeep;                 /* 0x030 */
    Matrix* mJeepMatrix;            /* 0x034 */
    u8 x38_[8];
    Control mControl;               /* 0x040 */
    u8 x120_[0xB0];
    Body mBody;                     /* 0x1D0 */
    u8 x1fc_[0x198];
    Lighting mLights[2];            /* 0x394  his and the gun's */
    Angles mStepAt;                 /* 0x494  how far the motion has moved him, whole millimeters */
    Body mGun;                      /* 0x49C */
    Angles mTurn;                   /* 0x4C8  y: the gun's direction in the world */
    Angles mAim;                    /* 0x4D0  and seen from the jeep */
    u8 x4d8_[8];
    Matrix mGunMatrix;              /* 0x4E0 */
    s32 mShotWait;                  /* 0x520  frames until the next one */
    s32 mYawTo;                     /* 0x524  where mAim goes */
    s32 mPitchTo;                   /* 0x528 */
    u8 x52c_[4];
    Target mTarget;                 /* 0x530 */
    TargetDamage mDamage;           /* 0x5F0 */
    u8 x610_[4];
    JeepSnakeFunc mAct;             /* 0x614 */
    s32 x618_;
    s32 mActTime;                   /* 0x61C */
    s32 x620_;
    s32 mMotion;                    /* 0x624 */
    s32 mCommand;                   /* 0x628  bits, for this frame */
    u8 x62c_[0xC];
    s32 mLife;                      /* 0x638  at the start */
    s32 mIsHurt;                    /* 0x63C  he can't do anything */
    s32 mSafeTime;                  /* 0x640  frames in which nothing hits him */
    s32 mIsHidden;                  /* 0x644 */
    s32 x648_;
    s32 mIsDead;                    /* 0x64C */
    u8 x650_[4];
    Vec4 mJeepPlace;                /* 0x654  in the last frame */
    Matrix mMatrix;                 /* 0x664  a copy of the object's */
    s32 mHitAt;                     /* 0x6A4  gFrames */
    s32 mTrigger;                   /* 0x6A8  not 0: it is held */
    s32 mHeat;                      /* 0x6AC  up to 120: how long he has been shooting while the jeep moves */
} JeepSnake;
CHECK_SIZEOF(JeepSnake, 0x6B0);
CHECK_OFFSETOF(JeepSnake, mBody, 0x1D0);
CHECK_OFFSETOF(JeepSnake, mGun, 0x49C);
CHECK_OFFSETOF(JeepSnake, mGunMatrix, 0x4E0);
CHECK_OFFSETOF(JeepSnake, mTarget, 0x530);
CHECK_OFFSETOF(JeepSnake, mAct, 0x614);
CHECK_OFFSETOF(JeepSnake, mLife, 0x638);
CHECK_OFFSETOF(JeepSnake, mMatrix, 0x664);

/* Game/JeepSnakeGun.c. More of it is in Game/JeepChase.h. */
s32 fn_7F0B8128(Body* gun, Angles* turn, Angles* aim);        /* helps with aiming up and down; 1: at somebody */
void JeepSnakeHide(s32 hides);                  /* 7F0B8A08 */
s32 JeepSnakeIsThere(void);                     /* 7F0B8A6C */
Vec4* JeepSnakeScale(void);                     /* 7F0B8A7C */
Matrix* JeepSnakeMatrix(void);                  /* 7F0B8A8C */
Angles* JeepRoadStep(void);                     /* 7F0B8A9C  gJeepChase.mStepBefore */
s32 fn_7F0B8AAC(void);                          /* 1: he is hurt and dead */
s32 JeepSnakeCanBeHit(void);                    /* 7F0B934C */

#endif
