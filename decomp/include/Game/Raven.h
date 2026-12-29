#ifndef GAME_RAVEN_H
#define GAME_RAVEN_H

#include "Engine/Actor.h"
#include "Engine/Transform.h"
#include "Game/AimTarget.h"
#include "Game/LifeBar.h"
#include "Game/Nikita.h"
#include "Game/StingerMissile.h"
#include "Game/Radar.h"

/* The fight with Vulcan Raven. He walks between the containers on a grid of 4 x 4 points with a machine gun as heavy as he is. The actor is in
 * Raven.c, what he does in RavenThink.c, his life bar and the gun's barrels in RavenFrame.c. */

enum { kRavenParts = 11, kRavenBones = 21, kRavenGrid = 4, kRavenRoute = 21 };

typedef struct RavenPoint {
    s16 x, z;
} RavenPoint;

typedef struct RavenStep {          /* a point of his round */
    s8 x, z;
} RavenStep;

typedef struct RavenHit {           /* what a part's target is called with */
    struct Raven* mRaven;           /* 0x0 */
    ObjectPart* mPart;              /* 0x4 */
    s32 mNumber;                    /* 0x8 */
} RavenHit;

typedef struct RavenPack {          /* the ammunition on his back */
    Body mBody;                     /* 0x000 */
    Lighting mLighting;             /* 0x02C */
    Target mTarget;                 /* 0x0B0 */
    TargetDamage mDamage;           /* 0x170 */
    Mtx mMatrix;                    /* 0x190  his back's, turned a little */
    Vec4 mPlace;                    /* 0x1C0 */
} RavenPack;
CHECK_OFFSETOF(RavenPack, mTarget, 0xB0);
CHECK_SIZEOF(RavenPack, 0x1D0);

enum {                              /* Raven.mState */
    kRavenWalks = 0,
    kRavenAims = 1,                 /* stands and shoots */
    kRavenHurt = 3
};

typedef enum RavenPhase {           /* Raven.mPhase: how he walks. A higher one comes when he has lost some of his life */
    kRavenPatrols = 0,
    kRavenToCorner = 1,             /* back to where his round begins */
    kRavenCircles = 2,
    kRavenRounds = 3                /* along mRoute, always shooting */
} RavenPhase;

enum {                              /* Raven.mWay */
    kRavenLessX = 0, kRavenMoreX = 1, kRavenLessZ = 2, kRavenMoreZ = 3
};

enum {                              /* Raven.mTurn: what he does at the next point */
    kRavenArrived = -1,
    kRavenGoesOn = 0,
    kRavenTurnsBack = 1,
    kRavenTurns2 = 2, kRavenTurns3 = 3      /* to the side; which one is which is not known */
};

enum {                              /* Raven.mGun */
    kRavenGunStops = 0, kRavenGunBegins = 1, kRavenGunShoots = 2, kRavenGunEnds = 3
};

typedef struct Raven {
    Actor mActor;                   /* 0x0000 */
    s32 mMap;                       /* 0x0030 */
    u8 x34_[0xC];
    Control mControl;               /* 0x0040 */
    u8 x120_[0xB0];
    Body mBody;                     /* 0x01D0 */
    Lighting mLighting;             /* 0x01FC */
    Body mBelt;                     /* 0x027C  the cartridges between the pack and the gun */
    Body mGunBody;                  /* 0x02A8 */
    Lighting mGunLighting;          /* 0x02D4 */
    u8 x354_[0xB8];
    Vec4 mAim;                      /* 0x040C  where he takes Snake to be */
    u8 x41c_[0xA8];
    Angles mTurns[kRavenBones];     /* 0x04C4  for BodyTurnBone */
    Object* mShadow;                /* 0x056C */
    Target mTarget;                 /* 0x0570 */
    AimTarget mAimTarget;           /* 0x0630 */
    TargetDamage mDamage;           /* 0x0650 */
    Target mPartTargets[kRavenParts];       /* 0x0670 */
    RavenHit mHits[kRavenParts];    /* 0x0EB0 */
    void* mWalls[4];                /* 0x0F34  around him, for Snake to run into */
    u8 xf44_[0x1C];
    RavenPack mPack;                /* 0x0F60 */
    u8 x1130_[0x150];
    s32 mFall;                      /* 0x1280  how fast he falls */
    s32 mMotion;                    /* 0x1284 */
    u8 x1288_[0x10];
    s32 mState;                     /* 0x1298 */
    s32 mAction;                    /* 0x129C  which step of a motion: RavenAct */
    s32 mDistance;                  /* 0x12A0  to mAim */
    s32 mLookTime;                  /* 0x12A4 */
    s32 mActionTime;                /* 0x12A8  frames left */
    s32 mStateTime;                 /* 0x12AC  frames left */
    s32 x12b0_;                     /* 0x12B0  points reached in this phase */
    s32 mRouteStep;                 /* 0x12B4 */
    s32 mTime;                      /* 0x12B8 */
    s32 mMaxLife;                   /* 0x12BC  the script's "h" */
    s32 mMaxStamina;                /* 0x12C0  "f" */
    u8 x12c4_[4];
    s32 mTurnStep;                  /* 0x12C8  0: walks, 1 to 3: beginning, middle, end of a turn */
    s32 mSpin;                      /* 0x12CC  of the gun's barrels */
    s32 mSoundTime;                 /* 0x12D0  30: a sound was made, down to 0 */
    s32 mIsHurt;                    /* 0x12D4 */
    s32 mSpinSince;                 /* 0x12D8 */
    s32 x12dc_;                     /* 0x12DC  frames since he shot last */
    u32 mGunSound;                  /* 0x12E0 */
    u32 mVoice;                     /* 0x12E4 */
    u8 mGunVolume;                  /* 0x12E8 */
    Vec4 mPlace;                    /* 0x12EC  mControl's at the frame's beginning */
    Angles mRotation;               /* 0x12FC */
    s16 mCorners[4][4];             /* 0x1304 */
    u8 x1324_[0xC];
    RavenPoint mGrid[kRavenGrid][kRavenGrid];       /* 0x1330  [x][z] */
    RavenPoint mAt;                 /* 0x1370  the point of the grid he comes from */
    u8 x1374_[0xC];
    RavenPoint mTo;                 /* 0x1380  and goes to */
    s32 mWay;                       /* 0x1384 */
    s32 mYaws[4];                   /* 0x1388  the angle of each way */
    u8 x1398_[8];
    RavenPoint mGoal;               /* 0x13A0  where he has arrived */
    s32 mTurn;                      /* 0x13A4 */
    s32 mTurnTime;                  /* 0x13A8  frames left */
    u8 x13ac_[4];
    s32 mSide;                      /* 0x13B0  1 or -1 */
    s32 mNextWay;                   /* 0x13B4 */
    s32 mMargin;                    /* 0x13B8  he arrives that long before the point */
    RavenPhase mPhase;              /* 0x13BC */
    RavenPhase mPhaseBefore;        /* 0x13C0 */
    s32 mWalkState, mWalkAction;    /* 0x13C4  to go on with */
    s32 mHurtState, mHurtAction;    /* 0x13CC */
    s32 x13d4_;                     /* 0x13D4  1: at a point, 2: and sees Snake */
    s32 mSees;                      /* 0x13D8 */
    s32 mSawBefore;                 /* 0x13DC */
    s32 mHeardTurn;                 /* 0x13E0 */
    u8 x13e4_[0xC];
    RavenPoint mNear;               /* 0x13F0  the point of the grid he is at */
    Angles mAimAngles;              /* 0x13F4 */
    Vec4 mStoodAt;                  /* 0x13FC */
    s32 mStoodYaw;                  /* 0x140C */
    u8 x1410_[0x1C];
    s32 mKind;                      /* 0x142C  the script's "s", 2: stands still and isn't even there */
    u8 x1430_[4];
    RavenStep mRoute[kRavenRoute];  /* 0x1434 */
    u8 x145e_[0x16];
    s32 mDeath;                     /* 0x1474  0: he fights, 1 to 3: he is beaten */
    u8 x1478_[8];
    s32 x1480_;                     /* 0x1480  1: he doesn't stop to turn (a guess) */
    s32 mSeesNikita;                /* 0x1484  a hit on gNikitaPlace is to come */
    s32 mNikitaAimed;               /* 0x1488 */
    s32 mNikitaTime;                /* 0x148C */
    s32 mSeesMissile;               /* 0x1490  the same with gStingerPlace */
    s32 mMissileAimed;              /* 0x1494 */
    s32 mMissileTime;               /* 0x1498 */
    u8 x149c_[0x8C];
    s32 mScript;                    /* 0x1528  "n": called at his end */
    s32 x152c_;                     /* 0x152C  "i" */
    s32 mEndTime;                   /* 0x1530 */
    s32 x1534_;                     /* 0x1534  counters: he doesn't speak every time */
    s32 mSpeakAfter;                /* 0x1538 */
    s32 x153c_;                     /* 0x153C */
    s32 x1540_;                     /* 0x1540 */
    s32 mSpokeAt;                   /* 0x1544 */
    s32 mIsAiming;                  /* 0x1548 */
    u8 x154c_[4];
    LifeBar mBar;                   /* 0x1550 */
    s32 mLife;                      /* 0x15B8 */
    u8 x15bc_[8];
    s32 mStamina;                   /* 0x15C4 */
    s32 mBarStep;                   /* 0x15C8 */
    Vec4 mSoundPlace;               /* 0x15CC  between him and Snake */
    s32 mGunTime;                   /* 0x15DC */
    s32 mGun;                       /* 0x15E0 */
    s32 mStepTime;                  /* 0x15E4  for the sound of his steps */
    s32 mHurtTime;                  /* 0x15E8  frames left, -1: none */
    u8 x15ec_[4];
    struct {
        u8 x0_[0x20];
        Ints4 mFrom, mTo;           /* 0x20  left and right in front of him */
    } x15f0_;                       /* 0x15F0 */
    u8 x1630_[0xC4];
    s32 mIsAlert;                   /* 0x16F4 */
    s32 mFarTime;                   /* 0x16F8  frames that Snake was far away */
    s32 mSeeLength;                 /* 0x16FC  the radar's field of view: length */
    s32 mSeeWidth;                  /* 0x1700 */
    s32 mAge;                       /* 0x1704  up to 300 */
    s32 x1708_;                     /* 0x1708 */
    s32 mSeeColor;                  /* 0x170C */
    Vec4 mBoneTurns[22];            /* 0x1710 */
    Vec4 mGunTurns[2];              /* 0x1870  [1].y: the barrels */
    s32 mPitch;                     /* 0x1890  to mAim */
    RadarMark mMark;                /* 0x1894 */
    s32 mAims;                      /* 0x18B8  mAimPitch and mAimTurn are to be made */
    s32 mAimYaw;                    /* 0x18BC  of his hips, never set here */
    s32 mAimPitch;                  /* 0x18C0 */
    s32 mAimTurn;                   /* 0x18C4  of his chest */
    s32 mHitTime;                   /* 0x18C8 */
    s32 mHidden;                    /* 0x18CC  "b": no fade at the end (a guess) */
} Raven;
CHECK_OFFSETOF(Raven, mBody, 0x1D0);
CHECK_OFFSETOF(Raven, mTurns, 0x4C4);
CHECK_OFFSETOF(Raven, mTarget, 0x570);
CHECK_OFFSETOF(Raven, mHits, 0xEB0);
CHECK_OFFSETOF(Raven, mPack, 0xF60);
CHECK_OFFSETOF(Raven, mState, 0x1298);
CHECK_OFFSETOF(Raven, mPlace, 0x12EC);
CHECK_OFFSETOF(Raven, mGrid, 0x1330);
CHECK_OFFSETOF(Raven, mWay, 0x1384);
CHECK_OFFSETOF(Raven, mPhase, 0x13BC);
CHECK_OFFSETOF(Raven, mNear, 0x13F0);
CHECK_OFFSETOF(Raven, mRoute, 0x1434);
CHECK_OFFSETOF(Raven, mDeath, 0x1474);
CHECK_OFFSETOF(Raven, mScript, 0x1528);
CHECK_OFFSETOF(Raven, mBar, 0x1550);
CHECK_OFFSETOF(Raven, mIsAlert, 0x16F4);
CHECK_OFFSETOF(Raven, mMark, 0x1894);
CHECK_SIZEOF(Raven, 0x18D0);

/* Counts of what stands between two points of the grid; he doesn't go there (a guess: the containers that fell down). Another file's. */
extern s32 lbl_80558E34[4];

extern s32 lbl_8057F96C;            /* 1: it is hit, */
extern s32 lbl_8057FB78;            /* 1: and the other */

s32 fn_7F0688B8(void);              /* gFrames */
void fn_7F0688B4(void* from, void* to);         /* these three are empty */
void fn_7F0688AC(Matrix* matrix);

/* Raven.c */
void* NewRaven(s32 name, s32 map);                          /* 7F06365C */
s32 RavenSetGun(Raven* self, s32 gun);                      /* 7F063790  returns what it was */
s32 RavenSay(s32 unused, s32 volume, s32 sound);            /* 7F063F28  returns the sound's number */

/* RavenFrame.c */
void RavenStart(Raven* self);                               /* 7F0621D0 */
void RavenFrame(Raven* self);                               /* 7F0621F0 */

/* RavenThink.c */
void RavenThink(Raven* self);                               /* 7F067A98 */
void RavenInitThinking(Raven* self);                        /* 7F067E3C */
void RavenHitFunc(Target* attack, Target* target, void* data);          /* 7F0685E0 */
void RavenPackHitFunc(Target* attack, Target* target, void* data);      /* 7F068650 */
void RavenPartHitFunc(Target* attack, Target* target, void* data);      /* 7F06869C */

extern s32 gRavenIsBeaten;                                              /* 80558E58  3 once he is gone */
extern Vec4 gRavenPlace;                                                /* 80558E5C  where he is, for Game/Containers.c */

#endif
