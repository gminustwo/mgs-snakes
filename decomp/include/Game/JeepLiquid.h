#ifndef GAME_JEEPLIQUID_H
#define GAME_JEEPLIQUID_H

#include "Engine/Actor.h"
#include "Game/AimTarget.h"
#include "Game/Body.h"
#include "Game/Control.h"
#include "Game/Target.h"

/* Liquid in his jeep: Game/JeepLiquid.c. fn_7F09C088 and what it calls decide mOrders. */

struct JeepLiquid;
typedef void (*LiquidFunc)(struct JeepLiquid* self, s32 time);

enum {                              /* JeepLiquid.mOrders */
    kLiquidAims = 1,
    kLiquidAimsRight = 2,           /* left and right are guesses */
    kLiquidAimsLeft = 4,
    kLiquidShoots = 8,
    kLiquidReloads = 0x10,          /* or takes cover: he can't be hit then */
    kLiquidFalls = 0x2000000,
    kLiquidDucks = 0x4000000
};

typedef struct JeepLiquid {
    ActorListEnd mActor;            /* 0x000  an actor's first fields */
    Control* mJeep;                 /* 0x020 */
    Matrix* mJeepMatrix;            /* 0x024 */
    u8 x28_[8];
    Control mControl;               /* 0x030 */
    u8 x110_[0xB0];
    Body mBody;                     /* 0x1C0 */
    void* mHair;                    /* 0x1EC */
    void* mCoat;                    /* 0x1F0  a guess: it moves like hair */
    u8 x1f4_[0x168];
    Angles mTurns[17];              /* 0x35C  0: his back's, 8: his head's */
    Angles mBackTo;                 /* 0x3E4  where they go */
    Angles mHeadTo;                 /* 0x3EC */
    u8 x3f4_[8];
    Angles mLean;                   /* 0x3FC  x goes to his head's */
    Lighting mLight;                /* 0x404 */
    Body mGun;                      /* 0x484 */
    Target mTarget;                 /* 0x4B0 */
    TargetDamage mDamage;           /* 0x570 */
    AimTarget mAim;                 /* 0x590 */
    LiquidFunc mUpdate;             /* 0x5B0 */
    s32 x5b4_;
    s32 mTime;                      /* 0x5B8  of mUpdate */
    s32 x5bc_;
    s32 mMotion;                    /* 0x5C0 */
    s32 mOrders;                    /* 0x5C4  kLiquidAims ... */
    s32 x5c8_;                      /* 0x5C8 */
    s32 x5cc_;
    s32 x5d0_[3];                   /* 0x5D0  see Game/LiquidDecide.c: 0: it decides, else nobody; which plan; its step */
    s32 mDecideTime;                /* 0x5DC  of that step */
    u8 x5e0_[4];
    s32 x5e4_;                      /* 0x5E4  counts the frames (7F09C088) */
    u8 x5e8_[8];
    s32 mSnakeYaw;                  /* 0x5F0  where Snake is, */
    s32 mSnakeDistance;             /* 0x5F4  and how far away */
    s32 x5f8_;
    s32 mIsHurried;                 /* 0x5FC  ends what he does sooner (a guess) */
    s32 mSafeTime;                  /* 0x600  frames in which nothing hits him */
    s32* mJeepFlags;                /* 0x604  of his jeep; 1: he was hit */
    Vec4 mWay;                      /* 0x608  for fn_7F1E50F0 */
    u8 x618_[8];
} JeepLiquid;
CHECK_SIZEOF(JeepLiquid, 0x620);
CHECK_OFFSETOF(JeepLiquid, mBackTo, 0x3E4);
CHECK_OFFSETOF(JeepLiquid, mTarget, 0x4B0);
CHECK_OFFSETOF(JeepLiquid, mUpdate, 0x5B0);
CHECK_OFFSETOF(JeepLiquid, mSnakeYaw, 0x5F0);

#endif
