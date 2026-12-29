#ifndef GAME_TOWERGUARD_H
#define GAME_TOWERGUARD_H

#include "Engine/Actor.h"
#include "Engine/Light.h"
#include "Game/Genome.h"
#include "Game/Guard.h"
#include "Game/Radar.h"

/* One of the four guards of Game/Tower.h, made by a script's command. Another copy of Game/Genome.h, near to Game/Ambusher.h: by the
 * state of the chase he comes out near Snake, waits at a zone of his own, or is hidden. That they are the soldiers who hunt Snake up the
 * stairs of the tower is a guess from the maps and their heights. */

typedef struct TowerDoes {
    s32 x0_;
    s16 x4_;
    u8 x6_[0x12];
    s16 mMotion;                    /* 0x18  its number */
    u8 x1a_[6];
} TowerDoes;
CHECK_SIZEOF(TowerDoes, 0x20);

typedef struct TowerGuard {
    Actor mActor;                   /* 0x0000 */
    Control mControl;               /* 0x0030 */
    u8 x110_[0xB0];                 /* 0x0110 */
    GuardActs mActs;                /* 0x01C0 */
    GuardWork mWork;                /* 0x12F0 */
    Body mBody;                     /* 0x1430 */
    u8 x145c_[0x214];
    Body mGun;                      /* 0x1670 */
    Lighting mLighting;             /* 0x169C */
    TowerDoes mDoing;               /* 0x171C */
    u8 x173c_[0x184];
    Target mKnife;                  /* 0x18C0  what he hits with, */
    RadarMark mMark;                /* 0x1980 */
    u8 x19a4_[0x2C];
    TargetDamage mKnifeDamage;      /* 0x19D0  and what that does */
    s32 mSpeed;                     /* 0x19F0  a guess: 0x1000 is the usual one; option 's' adds to it */
    s32 mIsShown;                   /* 0x19F4 */
    s32 mPointCount;                /* 0x19F8  of his patrol, */
    Vec4 mPoints[32];               /* 0x19FC  w: where he looks there */
    s32 x1bfc_;
    u8 x1c00_[0x20];
    s16 mThink;                     /* 0x1C20  0: goes about, 1: something hit him */
    s16 mThinkNow;                  /* 0x1C22 */
    s16 mThinkStep;                 /* 0x1C24 */
    u32 mThinkTime;                 /* 0x1C28 */
    s32 x1c2c_;
    s32 x1c30_;
    s32 x1c34_;                     /* 0x1C34  a point's number */
    s32 x1c38_;                     /* 0x1C38  flags; 1: he runs */
    u8 x1c3c_[4];
    s32 x1c40_;
    s16 x1c44_;                     /* 0x1C44  what he wants to say (a guess) */
    u8 x1c46_[4];
    s16 mAimYaw;                    /* 0x1C4A  what he aims at */
    u8 x1c4c_[4];
    s32 x1c50_;
    s32 x1c54_;
    s32 x1c58_;
    u8 x1c5c_[0x10];
    s32 x1c6c_;                     /* 0x1C6C  counts down */
    s32 mDoes;                      /* 0x1C70  flags */
    u8 x1c74_[4];
    s8 mNumber;                     /* 0x1C78  in the squad */
    s8 x1c79_;                      /* 0x1C79  option 'b' */
    s8 x1c7a_;                      /* 0x1C7A  option 'a': 'A' */
    s8 mPatrol;                     /* 0x1C7B  option 'r': the map's */
    s8 x1c7c_;                      /* 0x1C7C  the same, */
    s8 x1c7d_;                      /* 0x1C7D  and mPost's */
    s8 x1c7e_;
    u8 x1c7f_;                      /* 0x1C7F  option 'g' */
    s16 mLifeFull;                  /* 0x1C80  option 'l' */
    s16 mFaintFull;                 /* 0x1C82  option 'f' */
    s16 mShotSpread;                /* 0x1C84  option 'z' */
    s16 mPost;                      /* 0x1C86  option 'n': map << 8 | the zone he fights in, 0xFF: none */
    u8 x1c88_[4];
    s16 mLookYaw;                   /* 0x1C8C  his field of view: the direction, */
    s16 mLookWidth;                 /* 0x1C8E  the angle, */
    s16 mLookLength;                /* 0x1C90  and how far */
    s16 mSees;                      /* 0x1C92  0, 1: he forgets Snake, 2: he notices him (a guess) */
    s16 x1c94_;                     /* 0x1C94  the same (a guess: to be shown) */
    s32 mAlarm;                     /* 0x1C98  0 to 255 */
    s8 x1c9c_[8];                   /* 0x1C9C */
    Vec4 x1ca4_;                    /* 0x1CA4 */
    u8 x1cb4_[4];
    s32 mWaits[8];                  /* 0x1CB8  option 't' from the second on; frames (a guess) */
    s16 mYaws[4];                   /* 0x1CD8  option 'i' */
    s32 x1ce0_;
    Vec4 mStart;                    /* 0x1CE4 */
    Vec4 mGoal;                     /* 0x1CF4  where he goes: the point, */
    s32 mStartPlace;                /* 0x1D04 */
    s32 mStartMap;                  /* 0x1D08 */
    s32 mWayGoal;                   /* 0x1D0C  the goal's place that his way was looked for */
    s32 mGoalPlace;                 /* 0x1D10  its place, */
    s32 mGoalMap;                   /* 0x1D14  and its map */
    s32 mKeepsAway;                 /* 0x1D18  how far from Snake he begins to shoot */
    s32 x1d1c_;                     /* 0x1D1C  his number */
    Vec4 x1d20_;                    /* 0x1D20  where he throws */
    s32 mPlace;                     /* 0x1D30  where he is now */
    s32 mWayPlace;                  /* 0x1D34  between his zone and the next one of his way */
    u8 x1d38_[8];
    Vec4 mWayPoint;                 /* 0x1D40  the middle of the next zone */
    Vec4 mSnakeAt;                  /* 0x1D50 */
    s32 mSnakeDistance;             /* 0x1D60  0x7FFFFFFF: something is between them */
    Vec4 mAimAt;                    /* 0x1D64  mSnakeAt as it was when he aimed */
    s32 mSnakeYaw;                  /* 0x1D74  the direction to him */
    s32 mPlaceBefore;               /* 0x1D78  mPlace of the last frame */
    s32 mSnakePitch;                /* 0x1D7C */
    s32 mAimPitch;                  /* 0x1D80 */
    u8 x1d84_[4];
    s32 x1d88_;
    s32 mState;                     /* 0x1D8C  gTowerState as it was when he decided */
    s16 x1d90_;
    s32 x1d94_;                     /* 0x1D94  1: he aims (a guess) */
    u8 x1d98_[8];
} TowerGuard;
CHECK_SIZEOF(TowerGuard, 0x1DA0);
CHECK_OFFSETOF(TowerGuard, mWork, 0x12F0);
CHECK_OFFSETOF(TowerGuard, mBody, 0x1430);
CHECK_OFFSETOF(TowerGuard, mGun, 0x1670);
CHECK_OFFSETOF(TowerGuard, mKnife, 0x18C0);
CHECK_OFFSETOF(TowerGuard, mKnifeDamage, 0x19D0);
CHECK_OFFSETOF(TowerGuard, mThink, 0x1C20);
CHECK_OFFSETOF(TowerGuard, mNumber, 0x1C78);
CHECK_OFFSETOF(TowerGuard, mAlarm, 0x1C98);
CHECK_OFFSETOF(TowerGuard, mStart, 0x1CE4);
CHECK_OFFSETOF(TowerGuard, mSnakeAt, 0x1D50);
CHECK_OFFSETOF(TowerGuard, mState, 0x1D8C);

/* TowerGuardThink.c */
void TowerGuardThink(TowerGuard* self);             /* 7F0F4A20 */

/* TowerGuard.c */
void* NewTowerGuard(s32 name, s32 map);             /* 7F0F5484 */

/* TowerGuardActs.c */
extern Vec4 gTowerNowhere;                          /* 7F47A3F0  {30000, 30000, 30000} */
extern s32 gTowerLookLength;                        /* 7F47A400  4000 */
void TowerGuardAct(TowerGuard* self);               /* 7F0F5864  a frame: looks for Snake, thinks, does it */
s32 TowerGuardIsReady(GuardActs* acts);             /* 7F0F5A4C  a GuardCheckFunc: 1: the orders made him aim */
void TowerGuardReturn(TowerGuard* self, s32 isGone);        /* 7F0F62F0  somebody new in his place, once the squad says so */

#endif
