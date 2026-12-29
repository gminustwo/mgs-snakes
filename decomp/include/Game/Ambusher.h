#ifndef GAME_AMBUSHER_H
#define GAME_AMBUSHER_H

#include "Engine/Actor.h"
#include "Engine/Light.h"
#include "Game/Genome.h"
#include "Game/Guard.h"
#include "Game/Radar.h"

/* One of the guards of Game/Ambush.h, made by a script's command. A copy of Game/Genome.h that was changed: he goes from one zone to the
   next as the squad's clock says, and shoots when Snake is near. */

enum { kSeenSpots = 30 };

typedef struct Ambusher {
    Actor mActor;                   /* 0x0000 */
    Control mControl;               /* 0x0030 */
    u8 x110_[0xB0];                 /* 0x0110 */
    Body mBody;                     /* 0x01C0 */
    u8 x1ec_[4];
    GuardActs mActs;                /* 0x01F0 */
    GuardWork mWork;                /* 0x1320 */
    u8 x1460_[0x1B8];
    Body mGun;                      /* 0x1618 */
    Lighting mLighting;             /* 0x1644 */
    GenomeDoes mDoing;              /* 0x16C4 */
    u8 x16e8_[0xC8];
    Target mKnife;                  /* 0x17B0  what he hits with, */
    u8 x1870_[0x20];
    TargetDamage mKnifeDamage;      /* 0x1890 */
    u8 x18b0_[0x10];
    RadarMark mMark;                /* 0x18C0 */
    s32 mPointCount;                /* 0x18E4  of his patrol, */
    Vec4 mPoints[32];               /* 0x18E8  w: where he looks there */
    s16 mThink;                     /* 0x1AE8  0: goes about, 1: something hit him, see AmbusherFall */
    s16 mThinkNow;                  /* 0x1AEA */
    s16 mThinkStep;                 /* 0x1AEC */
    s32 mThinkTime;                 /* 0x1AF0 */
    s32 x1af4_;                     /* 0x1AF4  counts down */
    s32 x1af8_;
    s32 x1afc_;                     /* 0x1AFC  1: he aims (a guess) */
    s32 x1b00_;
    s32 x1b04_;                     /* 0x1B04  flags; 1: he runs */
    u8 x1b08_[4];
    s32 x1b0c_;
    s16 x1b10_;                     /* 0x1B10  what he wants to say (a guess) */
    u8 x1b12_[4];
    s16 mAimYaw;                    /* 0x1B16  what he aims at */
    s32 x1b18_;
    s32 x1b1c_;
    s32 x1b20_;
    u8 x1b24_[4];
    s16 x1b28_, x1b2a_;
    u8 x1b2c_[8];
    s32 mIsShown;                   /* 0x1B34 */
    u8 x1b38_[4];
    s32 mDoes;                      /* 0x1B3C  flags; 1: he stands */
    GenomeSetup mSetup;             /* 0x1B40  x4_: the zones he goes to */
    s16 mShotSpread;                /* 0x1B4C  option 'z' */
    u8 x1b4e_[6];
    s16 mLookYaw;                   /* 0x1B54  his field of view: the direction, */
    s16 mLookWidth;                 /* 0x1B56  the angle, */
    s16 mLookLength;                /* 0x1B58  and how far */
    s16 x1b5a_;                     /* 0x1B5A  0, 1: he forgets Snake, 2: he notices him (a guess) */
    s32 mAlarm;                     /* 0x1B5C  0 to 255 */
    s8 x1b60_[8];                   /* 0x1B60 */
    Angles x1b68_;                  /* 0x1B68 */
    u8 x1b70_[4];
    Vec4 mStart;                    /* 0x1B74 */
    Vec4 mGoal;                     /* 0x1B84  where he goes: the point, */
    s32 mStartPlace;                /* 0x1B94 */
    s32 mStartMap;                  /* 0x1B98 */
    s32 mWayGoal;                   /* 0x1B9C  the goal's place that his way was looked for */
    s32 mGoalPlace;                 /* 0x1BA0  its place, */
    s32 mGoalMap;                   /* 0x1BA4  and its map */
    s32 mKeepsAway;                 /* 0x1BA8  a guess: how far from Snake; by who is the nearest */
    Angles x1bac_;                  /* 0x1BAC */
    s32 mPlace;                     /* 0x1BB4  where he is now */
    s32 mWayPlace;                  /* 0x1BB8  between his zone and the next one of his way */
    u8 x1bbc_[8];
    Vec4 mWayPoint;                 /* 0x1BC4  the middle of the next zone */
    Angles mSnakeAt;                /* 0x1BD4  Snake's place in whole millimeters */
    s32 mSnakeDistance;             /* 0x1BDC */
    Angles mAimAt;                  /* 0x1BE0  mSnakeAt as it was when he aimed */
    s32 mSnakeYaw;                  /* 0x1BE8  the direction to him */
    u8 x1bec_[4];
    s32 mSnakePitch;                /* 0x1BF0 */
    s32 mAimPitch;                  /* 0x1BF4 */
    u8 x1bf8_[4];
    s32 x1bfc_;
    u8 x1c00_[4];
    s16 x1c04_;
    u8 x1c06_[0xA];
    s16 mSeenNext;                  /* 0x1C10  the place in mSeen for the next one */
    u16 mSeen[kSeenSpots];          /* 0x1C12  numbers of the spots he has looked at */
    u8 x1c4e_[2];
} Ambusher;
CHECK_SIZEOF(Ambusher, 0x1C50);
CHECK_OFFSETOF(Ambusher, mGun, 0x1618);
CHECK_OFFSETOF(Ambusher, mKnifeDamage, 0x1890);
CHECK_OFFSETOF(Ambusher, mThink, 0x1AE8);
CHECK_OFFSETOF(Ambusher, mSetup, 0x1B40);
CHECK_OFFSETOF(Ambusher, mAlarm, 0x1B5C);
CHECK_OFFSETOF(Ambusher, mSnakeDistance, 0x1BDC);
CHECK_OFFSETOF(Ambusher, mSeen, 0x1C12);

/* AmbusherThink.c */
void AmbusherThink(Ambusher* self);                 /* 7F0DEA68 */

/* Ambusher.c */
void* NewAmbusher(s32 name, s32 map);               /* 7F0DF22C */

/* AmbusherActs.c */
extern Angles gAmbusherNoPoint;                     /* 7F4798A8  {30000, 30000, 30000} */
extern s32 gAmbusherLookLength;                     /* 7F4798B0  4000 */
void AmbusherAct(Ambusher* self);                   /* 7F0DF470  a frame: looks for Snake, thinks, does it */
s32 AmbusherNothingNew(GuardActs* acts);            /* 7F0DF59C  a GuardCheckFunc: nothing new is begun */
s32 AmbusherIsReady(GuardActs* acts);               /* 7F0DF5A4  a GuardCheckFunc: 1: the orders made him aim */
void AmbusherWalk(GuardActs* acts, s32 time);       /* 7F0DF6E8  a GuardFunc */
void fn_7F0DFD98(Ambusher* self, s32 r4);           /* 7F0DFD98  something bursts above him (a guess) */

#endif
