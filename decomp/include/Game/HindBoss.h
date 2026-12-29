#ifndef GAME_HINDBOSS_H
#define GAME_HINDBOSS_H

#include "Engine/Actor.h"
#include "Game/Body.h"
#include "Game/Camera.h"
#include "Game/Control.h"
#include "Game/LifeBar.h"
#include "Game/Radar.h"
#include "Game/Target.h"

/* The fight with Liquid in his helicopter, the Hind ("HIND" on its life bar). Several source files work on this one struct. */

/* HindBoss.mEnding: twice the camera follows the Stinger missile that hits it; the second time it goes down. */
enum {
    kHindFights = 0,
    kHindIsHurt = 1,                /* less than a third of its life is left (a guess: see HindBossFly) */
    kHindIsBeaten = 2,              /* none is left */
    kHindIsGone = 3
};

/* a x + b y + c z + d = 0 */
typedef struct HindPlane {
    s32 a, b, c, d;
} HindPlane;

typedef struct HindBoss {
    ActorListEnd mActor;            /* 0x0000  as much as an actor that has no owner needs */
    Control mControl;               /* 0x0020 */
    u8 x100_[0xB0];
    Body mBody;                     /* 0x01B0 */
    Body mPartBodies[2];            /* 0x01DC  two more that hang on it, not shown while the missile is */
    Lighting mLights[3];            /* 0x0234 */
    u8 x3b4_[0xC];
    Target mTargets[3];             /* 0x03C0 */
    TargetDamage mDamage;           /* 0x0600 */
    u8 mIsFirst;                    /* 0x0620  until its first update */
    u8 x621_[3];
    s32 mIsNear;                    /* 0x0624  1: it came close to a certain place, and the sound of that was played */
    s32 mRotorTurns[2];             /* 0x0628  a minute (a guess); from the script, as the rest up to 0x6BF */
    s32 x630_, x634_;               /* 0x0630  a speed in 1/16 mm a frame, what it grows by (a guess) */
    s32 x638_;                      /* 0x0638  an angle */
    s32 mLifeMost;                  /* 0x063C */
    s32 mLife;                      /* 0x0640 */
    s32 mHitPause;                  /* 0x0644  frames after a hit in which nothing hurts it */
    s32 x648_, x64c_;               /* 0x0648  as x630_, x634_ */
    s32 x650_;                      /* 0x0650  at least 1 */
    s32 mGunPause;                  /* 0x0654  the gun begins to shoot every so many frames */
    s32 x658_, x65c_;               /* 0x0658  angles */
    s32 x660_[4];                   /* 0x0660 */
    s32 x670_;                      /* 0x0670  a distance */
    s32 x674_;                      /* 0x0674  a speed */
    s32 x678_, x67c_;               /* 0x0678 */
    s32 x680_;                      /* 0x0680  frames */
    s32 x684_, x688_;               /* 0x0684  angles */
    s32 x68c_, x690_;               /* 0x068C */
    s32 x694_;                      /* 0x0694  a distance */
    s32 x698_;                      /* 0x0698  a speed */
    Vec4* x69c_;                    /* 0x069C  Snake's place or NULL */
    Vec4 x6a0_;                     /* 0x06A0  a place, w: something of its own */
    s16 x6b0_[3];                   /* 0x06B0  angles */
    s16 x6b6_;                      /* 0x06B6 */
    s32 x6b8_;                      /* 0x06B8 */
    s32 x6bc_;                      /* 0x06BC  a distance */
    s32 mRotorSpeed;                /* 0x06C0  taken from the two angles below in every frame */
    s32 mTailRotorSpeed;            /* 0x06C4 */
    Vec4 mPlace;                    /* 0x06C8  where it flies */
    u8 x6d8_[0x10];
    Vec4 x6e8_;                     /* 0x06E8  a place straight ahead of where it begins */
    u8 x6f8_[0x14];
    s32 x70c_;                      /* 0x070C */
    s32 x710_;                      /* 0x0710 */
    u8 x714_[4];
    s32 mRoom;                      /* 0x0718  how far from the middle on x and z the missile's camera may be (a guess) */
    HindPlane mPlanes[4];           /* 0x071C  the sides of that box: -x, x, -z, z */
    s32 mScriptEnd;                 /* 0x075C  a function of the script, below 0: none */
    Target mBlast;                  /* 0x0760  goes along with mHitPlace */
    TargetDamage mBlastDamage;      /* 0x0820 */
    s32 mMode;                      /* 0x0840  which of the functions flies it */
    s32 mStep;                      /* 0x0844  a step in that one */
    s32 mModeBefore;                /* 0x0848  what mode 4 goes back to */
    s32 mStepBefore;                /* 0x084C */
    s32 x850_;                      /* 0x0850  1 in the steps in which it shoots (a guess) */
    s32 x854_;                      /* 0x0854 */
    s32 mIsOutside;                 /* 0x0858  of the box: it is drawn on its side, smaller */
    s32 mAge;                       /* 0x085C  frames */
    s32 mTime;                      /* 0x0860  frames left of the step */
    s32 mCount;                     /* 0x0864  how often the step comes again */
    s32 mTime2;                     /* 0x0868  another countdown */
    s32 x86c_;                      /* 0x086C */
    s32 mAngle;                     /* 0x0870  where it is around the roof, 4096 is a circle */
    s32 mTurnsOn;                   /* 0x0874  1: mAngle grows, 0: it shrinks */
    Vec4 mGoal;                     /* 0x0878  mPlace goes there, */
    Vec4 mGoalEnd;                  /* 0x0888  and mGoal goes there */
    Vec4 mAround;                   /* 0x0898  mGoalEnd is chosen near this one */
    Vec4 mLook;                     /* 0x08A8  what it turns to: Snake, most of the time */
    Vec4 mMiddle;                   /* 0x08B8  guess: of its body; explosions are around it */
    Vec4 x8c8_;                     /* 0x08C8 */
    s32 mWasHit;                    /* 0x08D8  1: begins mode 4 */
    s32 mHitShare;                  /* 0x08DC  a missile's part of mLifeShare */
    s32 mLifeShare;                 /* 0x08E0  1024: all of its life */
    s32 mEnding;                    /* 0x08E4  kHind... */
    Angles mAimStep;                /* 0x08E8  how much its aim is off, for each frame of mTime, */
    Angles mAimOff;                 /* 0x08F0  and at the end */
    f32 mScale;                     /* 0x08F8 */
    f32 mMissileScale;              /* 0x08FC */
    s32 mMissileShown;              /* 0x0900  which of the models are shown while the missile flies */
    s32 mMissileView;               /* 0x0904  how the camera shows it: 0: not, 11, 12 */
    Body mMissile;                  /* 0x0908 */
    Vec4 mMissileFrom;              /* 0x0934  where the missile is; mMissilePlace: where it is shown */
    Vec4 mMissileBefore;            /* 0x0944  mMissilePlace a frame ago */
    u8 x954_[0x10];
    Vec4 mHitPlace;                 /* 0x0964  sinks after the hit */
    Angles mMissileTurn;            /* 0x0974 */
    Vec4 mMissileEnd;               /* 0x097C  what it flies to */
    Lighting mMissileLight;         /* 0x098C */
    Vec4 mMissilePlace;             /* 0x0A0C */
    Vec4 mMissileBefore2;           /* 0x0A1C  two frames ago */
    u8 xa2c_[4];
    LifeBar mLifeBar;               /* 0x0A30 */
    s32 xa98_;                      /* 0x0A98 */
    s32 mTexts[22];                 /* 0x0A9C  what Liquid says; there may be more */
    u8 xaf4_[0x6C];
    s32 mSaid;                      /* 0x0B60  counts what he said before it shot its missiles, */
    s32 mSaidHit;                   /* 0x0B64  and when it was hit */
    s32 mDistance;                  /* 0x0B68  from the listener */
    s32 mPassing;                   /* 0x0B6C  the sound of flying past: 1: may be played, 2: was, 5: until it goes away */
    s32 xb70_;                      /* 0x0B70 */
    s32 xb74_;                      /* 0x0B74  1: plays the sound 0x814 */
    s32 mPassedAt;                  /* 0x0B78  gFrames */
    s32 xb7c_;                      /* 0x0B7C */
    void* xb80_;                    /* 0x0B80  an actor */
    void* xb84_;                    /* 0x0B84  another one */
    s32 xb88_, xb8c_;               /* 0x0B88  the script's options c and s, -1: none */
    s32 mItem;                      /* 0x0B90  what Snake had in his hands before the missile was shown */
    s32 mWeapon;                    /* 0x0B94 */
    s32 mHurtTime;                  /* 0x0B98  frames until kHindIsHurt, -1: over */
    s32 mReels;                     /* 0x0B9C  1: out of control, it burns */
    u8 xba0_[0x4C];
    s32 mIsSilent;                  /* 0x0BEC  1: Liquid doesn't speak */
    s32 mName;                      /* 0x0BF0 */
    s32 xbf4_;                      /* 0x0BF4  1: a message has ended it */
    s32 mIsLow;                     /* 0x0BF8  1: it flies lower, because the camera is low */
    s32 mIsAbove;                   /* 0x0BFC  1: above 0, -1: not known yet */
    s32 xc00_;                      /* 0x0C00 */
    s32 mShake;                     /* 0x0C04  a motor of the pad: 255 down to 0, again and again */
    s32 mPlayIsOver;                /* 0x0C08 */
    s32 xc0c_;                      /* 0x0C0C  counts its first four frames */
    s32 mBurstsLeft;                /* 0x0C10  with x6b8_ 2: until the next one changes */
    s32 mHoldsFire;                 /* 0x0C14 */
    s32 xc18_;                      /* 0x0C18  a countdown after a hit */
    s32 xc1c_;                      /* 0x0C1C */
    Angles mFromListener;           /* 0x0C20  the way to it, a 32nd (not angles) */
    u8 xc28_[8];
    s32 mEndsItself;                /* 0x0C30  1: ActorEnd was called at the end of the fight */
    Vec4 mEye;                      /* 0x0C34  the camera's */
    u32 mSmokeNext;                 /* 0x0C44  the next of these: */
    s8 mSmokeTime[15];              /* 0x0C48 */
    u8 mSmokeState[15];             /* 0x0C57  3: this one ends */
    Matrix mSmokeMatrix[15];        /* 0x0C68 */
    Vec4 mTurnsInRadians[49];       /* 0x1028 */
    union {
        Angles mTurns[49];          /* 0x1338  of its bones, on top of the motion */
        struct {
            u8 x1338_[8];
            Angles mRotorTurn;      /* 0x1340 */
            Angles mTailRotorTurn;  /* 0x1348 */
        };
    };
    Vec4 mMissileTurns[2];          /* 0x14C0  the same for the other three */
    Vec4 mPartTurns[2][2];          /* 0x14E0 */
    RadarMark mMark;                /* 0x1520 */
    Camera* mCamera;                /* 0x1544  films the missile */
    Camera* mCamera2;               /* 0x1548 */
    s32 mViewBefore;                /* 0x154C  mMissileView a frame ago */
    u32 mEngineSound;               /* 0x1550  sounds that go on, 0: none. This one is quieter the more it is hurt */
    u32 mGunSound;                  /* 0x1554 */
    u32 mRotorSound;                /* 0x1558 */
    Vec mGunWay;                    /* 0x155C  the way its shots go, 1 long */
    u8 x1568_[4];
    s32 mVoice;                     /* 0x156C */
    s32 mStream;                    /* 0x1570 */
    s32 x1574_;                     /* 0x1574  frames left of something */
    s32 x1578_;                     /* 0x1578 */
    s32 mBulletDamage;              /* 0x157C  what bullets did, up to mHitShare */
    s32 x1580_;                     /* 0x1580  a countdown */
    s32 mGunOff;                    /* 0x1584  how far its shots still are from mLook */
    u8 x1588_[8];
} HindBoss;
CHECK_OFFSETOF(HindBoss, mBody, 0x1B0);
CHECK_OFFSETOF(HindBoss, mTargets, 0x3C0);
CHECK_OFFSETOF(HindBoss, mLifeMost, 0x63C);
CHECK_OFFSETOF(HindBoss, x6b8_, 0x6B8);
CHECK_OFFSETOF(HindBoss, mPlace, 0x6C8);
CHECK_OFFSETOF(HindBoss, mRoom, 0x718);
CHECK_OFFSETOF(HindBoss, mBlast, 0x760);
CHECK_OFFSETOF(HindBoss, mMode, 0x840);
CHECK_OFFSETOF(HindBoss, mLook, 0x8A8);
CHECK_OFFSETOF(HindBoss, mWasHit, 0x8D8);
CHECK_OFFSETOF(HindBoss, mMissile, 0x908);
CHECK_OFFSETOF(HindBoss, mMissileEnd, 0x97C);
CHECK_OFFSETOF(HindBoss, mMissilePlace, 0xA0C);
CHECK_OFFSETOF(HindBoss, mTexts, 0xA9C);
CHECK_OFFSETOF(HindBoss, mSaid, 0xB60);
CHECK_OFFSETOF(HindBoss, mItem, 0xB90);
CHECK_OFFSETOF(HindBoss, mIsSilent, 0xBEC);
CHECK_OFFSETOF(HindBoss, mPlayIsOver, 0xC08);
CHECK_OFFSETOF(HindBoss, mFromListener, 0xC20);
CHECK_OFFSETOF(HindBoss, mSmokeNext, 0xC44);
CHECK_OFFSETOF(HindBoss, mSmokeMatrix, 0xC68);
CHECK_OFFSETOF(HindBoss, mRotorTurn, 0x1340);
CHECK_OFFSETOF(HindBoss, mCamera, 0x1544);
CHECK_OFFSETOF(HindBoss, mVoice, 0x156C);
CHECK_OFFSETOF(HindBoss, mTurns, 0x1338);
CHECK_OFFSETOF(HindBoss, mMark, 0x1520);
CHECK_SIZEOF(HindBoss, 0x1590);

extern s32 gHindSounds[];           /* 7F475120  the sound that goes with each of mTexts */
extern f32 gHindLight;              /* 7F475198  its lights are made that much stronger: 2, 4 while the missile is shown */

extern const Vec4 kHindSize;                                    /* 7F45E078  of its targets */

void* NewHindBoss(s32 name, s32 map);                           /* 7F077940 */
void HindBossUpdate(HindBoss* self);                            /* 7F079050 */
void HindBossEnd(HindBoss* self);                               /* 7F07A014 */
s32 HindBossShoot(HindBoss* self);                              /* 7F07A198 */
void fn_7F08F990(HindBoss* self);                               /* its frame with x6b8_ 2 */

s32 AngleNormal(s32 angle);                                   /* 7F077334  -2048 up to 2048 */
void HindSoundFrom(s32 distance, Angles* way, s32 sound);       /* 7F089264  way: s16s x, y, z */
void HindBossSpeak(HindBoss* self, s32 text);                   /* 7F0895E4  unless he speaks already */
void HindBossSpeakToo(HindBoss* self, s32 text);                /* 7F08E3B4  the same, and not while mIsSilent */
void HindBossFly(HindBoss* self);                               /* 7F08D65C  its flight in this frame */
void HindMatrixStretch(Matrix* matrix, Vec4* by);               /* 7F078C9C  the same by a vector, 4096 is 1 */
void fn_7F078D5C(Matrix* matrix, f32 scale);                    /* scales the first three rows */

void fn_7F24E030(s32 isBelow);              /* only sets a number */

#endif
