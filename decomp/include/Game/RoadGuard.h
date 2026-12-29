#ifndef GAME_ROADGUARD_H
#define GAME_ROADGUARD_H

#include "Engine/Actor.h"
#include "Game/AimTarget.h"
#include "Game/Body.h"
#include "Game/Control.h"
#include "Game/FigureTargets.h"
#include "Game/JeepChase.h"
#include "Game/Radar.h"

/* A guard on the road of the jeep chase (Game/JeepChase.h): he moves with the road towards the jeep, runs from point to point, shoots at Snake,
 * and is shot or run over.
 *   Game/RoadGuard.c       the actor
 *   Game/RoadGuardThink.c  what he wants: mOrders, mGoalYaw
 *   Game/RoadGuardRun.c    what he does */

struct RoadGuard;
typedef void (*RoadGuardFunc)(struct RoadGuard* self, s32 time);

enum { kRoadGuardPoints = 4, kNameLastGuard = 0xEFB9DD };       /* the second: the hash of one that is special: he stays until Snake looks at him (a guess) */

enum {                              /* RoadGuard.mOrders */
    kGuardAims = 1,
    kGuardShoots = 2,
    kGuardRuns = 4,
    kGuardIsAlarmed = 0x100
};

enum { kGuardIsShot = 0, kGuardIsRunOver = 1, kGuardIsDown = 2 };       /* RoadGuard.mHow he falls; the last one is never set here */

typedef struct RoadGuard {
    Actor mActor;                   /* 0x000 */
    Control mControl;               /* 0x030 */
    u8 x110_[0xB0];
    Body mBody;                     /* 0x1C0 */
    u8 x1ec_[0x148];
    Angles x334_;                   /* 0x334  these three seem to turn his bones, but nothing reads them here (a guess) */
    u8 x33c_[0x18];
    Angles x354_;                   /* 0x354 */
    Angles x35c_;                   /* 0x35C */
    u8 x364_[0x44];
    Lighting mLight;                /* 0x3A8 */
    Body mGun;                      /* 0x428  a guess */
    u8 x454_[4];
    Model* mModel;                  /* 0x458 */
    u8 x45c_[4];
    Target mTargets[kFigureTargets];        /* 0x460 */
    TargetDamage mDamage;           /* 0xE20 */
    u8 xe40_[0x20];
    Vec4 xe60_;                     /* 0xE60  for the targets */
    RadarMark mMark;                /* 0xE70 */
    AimTarget mAim;                 /* 0xE94 */
    s32 mFall;                      /* 0xEB4  how fast */
    u8 xeb8_[8];
    s32 mIsThrown;                  /* 0xEC0  mThrow is his way, not his motion's */
    Angles mThrow;                  /* 0xEC4 */
    Angles mPlace;                  /* 0xECC  where he began; this and what follows moves with the road */
    Angles mGoal;                   /* 0xED4 */
    s32 mPointCount;                /* 0xEDC  "n" */
    Vec4 mPoints[kRoadGuardPoints]; /* 0xEE0  "a" */
    RoadGuardFunc mUpdate;          /* 0xF20 */
    s32 xf24_;
    s32 mTime;                      /* 0xF28  of mUpdate */
    s32 xf2c_;
    s32 mMotion;                    /* 0xF30 */
    s32 mHow;                       /* 0xF34  kGuardIsShot ... */
    s32 mFallTime;                  /* 0xF38  how long that lasts (a guess) */
    s32 mOrders;                    /* 0xF3C */
    s32 mGoalYaw;                   /* 0xF40 */
    s32 xf44_;                      /* 0xF44  not 0: doesn't think */
    s32 mHasSeen;                   /* 0xF48  Snake */
    s32 mState;                     /* 0xF4C */
    s32 mStateTime;                 /* 0xF50 */
    s32 mFrames;                    /* 0xF54 */
    u8 xf58_[8];
    s32 mSnakeYaw;                  /* 0xF60 */
    s32 mSnakeDistance;             /* 0xF64 */
    u8 xf68_[0x28];
    s32 mLife;                      /* 0xF90 */
    s32 mStamina;                   /* 0xF94 */
    s32 mSpread;                    /* 0xF98  of his shots */
    void* mHeadActor;               /* 0xF9C  fn_7F22DD68 */
    s32 xfa0_;                      /* 0xFA0  for fn_7F3828F4 */
    s32 mFalls;                     /* 0xFA4  0: he is kept from falling through the ground (a guess) */
    s32 mSide;                      /* 0xFA8  where the jeep throws him: 1, -1 */
    s32 mName;                      /* 0xFAC */
    s32 mSeenTime;                  /* 0xFB0  how long Snake has looked at him (a guess) */
    u8 xfb4_[0xC];
} RoadGuard;
CHECK_SIZEOF(RoadGuard, 0xFC0);
CHECK_OFFSETOF(RoadGuard, mLight, 0x3A8);
CHECK_OFFSETOF(RoadGuard, mTargets, 0x460);
CHECK_OFFSETOF(RoadGuard, mMark, 0xE70);
CHECK_OFFSETOF(RoadGuard, mIsThrown, 0xEC0);
CHECK_OFFSETOF(RoadGuard, mUpdate, 0xF20);
CHECK_OFFSETOF(RoadGuard, mSnakeYaw, 0xF60);
CHECK_OFFSETOF(RoadGuard, mLife, 0xF90);
CHECK_OFFSETOF(RoadGuard, mSeenTime, 0xFB0);

void* NewRoadGuard(s32 name, s32 map);          /* 7F0E481C  RoadGuard.c */
void RoadGuardThink(RoadGuard* self);           /* 7F0E401C  RoadGuardThink.c */
void RoadGuardFrame(RoadGuard* self);           /* 7F0E4940  RoadGuardRun.c */

#endif
