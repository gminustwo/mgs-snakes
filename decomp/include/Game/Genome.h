#ifndef GAME_GENOME_H
#define GAME_GENOME_H

#include "Engine/Actor.h"
#include "Engine/Light.h"
#include "Game/Guard.h"
#include "Game/Radar.h"

/* One of a squad of guards that a script's command makes (7F09EE2C); the squad's own actor is in Game/Squad.h. */

typedef struct GenomeDoes {
    s32 x0_;
    u8 x4_[8];
    s16 xc_[4];                     /* 0x0C  a place */
    u8 x14_[4];
    s16 mMotion;                    /* 0x18  which of its motions, see GenomeSetMotion */
    u8 x1a_[2];
    s16 x1c_;                       /* 0x1C  450 */
    u8 x1e_[6];
} GenomeDoes;
CHECK_SIZEOF(GenomeDoes, 0x24);

typedef struct GenomeSetup {
    s8 mNumber;                     /* 0x0  in the squad */
    s8 x1_;                         /* 0x1  'A' */
    s8 x2_;                         /* 0x2  option 'a': 'A' */
    s8 mPatrol;                     /* 0x3  which of mPatrols */
    u8 x4_[4];                      /* 0x4  option 'n', 0xFF: none; the zone he fights in, by mPatrol */
    s8 mPatrols[4];                 /* 0x8  numbers of the map's, the first is option 'r' */
} GenomeSetup;
CHECK_SIZEOF(GenomeSetup, 0xC);

typedef struct Genome {
    Actor mActor;                   /* 0x0000 */
    Control mControl;               /* 0x0030 */
    u8 x110_[0xB0];                 /* 0x0110  what of the map notices it (a guess) */
    Body mBody;                     /* 0x01C0 */
    u8 x1ec_[4];
    GuardActs mActs;                /* 0x01F0 */
    GuardWork mWork;                /* 0x1320 */
    u8 x1460_[0x1B8];
    Body mGun;                      /* 0x1618 */
    Lighting mLighting;             /* 0x1644 */
    GenomeDoes mDoing;              /* 0x16C4 */
    u8 x16e8_[0x14];
    s32 mName;                      /* 0x16FC */
    u8 x1700_[0xC0];
    Target mKnife;                  /* 0x17C0  what it hits with, */
    u8 x1880_[0x20];
    TargetDamage mKnifeDamage;      /* 0x18A0 */
    RadarMark mMark;                /* 0x18C0 */
    s32 mPointCount;                /* 0x18E4  of its patrol, */
    Vec4 mPoints[32];               /* 0x18E8  w: where it looks there */
    s16 mThink;                     /* 0x1AE8  0: it wants something itself, 1: it was hit and reacts */
    s16 mThinkNow;                  /* 0x1AEA  see GenomeThink.c, */
    s16 mThinkStep;                 /* 0x1AEC  the same, */
    s32 mThinkTime;                 /* 0x1AF0  and its frames */
    s32 x1af4_;                     /* 0x1AF4  counts down */
    s32 x1af8_;
    s32 x1afc_;                     /* 0x1AFC  1: it aims (a guess) */
    s32 x1b00_;
    s32 x1b04_;                     /* 0x1B04  flags; 1: it runs */
    u8 x1b08_[4];
    s32 x1b0c_;
    s16 x1b10_;                     /* 0x1B10  what it wants to say (a guess), see SquadTalk */
    u8 x1b12_[4];
    s16 mAimYaw;                    /* 0x1B16  what it aims at */
    s32 x1b18_;
    s32 x1b1c_;
    s32 x1b20_;
    u8 x1b24_[4];
    s16 x1b28_, x1b2a_;
    u8 x1b2c_[8];
    s32 mIsShown;                   /* 0x1B34 */
    u8 x1b38_[4];
    s32 mDoes;                      /* 0x1B3C  flags; 1: it stands */
    GenomeSetup mSetup;             /* 0x1B40 */
    s16 mShotSpread;                /* 0x1B4C  option 'z' */
    s16 x1b4e_;                     /* 0x1B4E  option 'w' */
    u8 x1b50_[4];
    s16 mLookYaw;                   /* 0x1B54  its field of view: the direction, */
    s16 mLookWidth;                 /* 0x1B56  the angle, */
    s16 mLookLength;                /* 0x1B58  and how far */
    s16 x1b5a_;                     /* 0x1B5A  0, 1: it forgets Snake, 2: it notices him (a guess) */
    s32 mAlarm;                     /* 0x1B5C  0 to 255 */
    s8 x1b60_[8];                   /* 0x1B60 */
    Angles x1b68_;                  /* 0x1B68 */
    u8 x1b70_[4];
    Vec4 mStart;                    /* 0x1B74 */
    Vec4 x1b84_;                    /* 0x1B84  where it goes (a guess) */
    s32 mStartPlace;                /* 0x1B94 */
    s32 mStartMap;                  /* 0x1B98 */
    s32 x1b9c_;                     /* 0x1B9C  a place */
    s32 x1ba0_;
    s32 x1ba4_;                     /* 0x1BA4  a map */
    s32 x1ba8_;                     /* 0x1BA8 */
    u8 x1bac_[8];
    s32 x1bb4_;
    s32 x1bb8_;                     /* 0x1BB8  a place */
    u8 x1bbc_[8];
    Vec4 x1bc4_;                    /* 0x1BC4 */
    Angles mSnakeAt;                /* 0x1BD4  Snake's place in whole millimeters, */
    Angles mAimAt;                  /* 0x1BDC  as it was when it aimed */
    s32 mSnakeDistance;             /* 0x1BE4 */
    s32 x1be8_;
    s32 mSnakeYaw;                  /* 0x1BEC  the direction to him */
    s32 x1bf0_;
    s32 mSnakePitch;                /* 0x1BF4 */
    s32 mAimPitch;                  /* 0x1BF8 */
    s32 x1bfc_;
    s32 x1c00_;
    s32 x1c04_;                     /* 0x1C04  gSquadState as it was when he decided */
    s16 x1c08_;
    u8 x1c0a_[0xA];
    void* mBreath;                  /* 0x1C14  an actor (a guess), see fn_7F2C5C9C */
    u8 x1c18_[8];
} Genome;
CHECK_SIZEOF(Genome, 0x1C20);
CHECK_OFFSETOF(Genome, mWork, 0x1320);
CHECK_OFFSETOF(Genome, mName, 0x16FC);
CHECK_OFFSETOF(Genome, mKnifeDamage, 0x18A0);
CHECK_OFFSETOF(Genome, mThink, 0x1AE8);
CHECK_OFFSETOF(Genome, mSetup, 0x1B40);
CHECK_OFFSETOF(Genome, mAlarm, 0x1B5C);
CHECK_OFFSETOF(Genome, mBreath, 0x1C14);

void* NewGenome(s32 name, s32 map);                 /* 7F09EE2C */

/* GenomeThink.c */
void fn_7F09E590(Genome* self);                     /* what he wants, for GenomeAct */

/* GenomeActs.c */
extern s32 gGenomeLookLength;                       /* 7F475F58  4000 */
void GenomeAct(Genome* self);                       /* 7F09F1D0  a frame: looks for Snake, thinks, does it */
void fn_7F09FC94(Genome* self, s32 kind);           /* 0, 2: what he leaves behind */
s32 fn_7F09F2E4(GuardActs* acts);                   /* a GuardCheckFunc: 1, he does nothing by himself */
s32 GenomeIsReady(GuardActs* acts);                 /* 7F09F2EC  a GuardCheckFunc: 1: the orders made him aim */

#endif
