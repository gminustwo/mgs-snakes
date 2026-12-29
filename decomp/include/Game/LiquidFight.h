#ifndef GAME_LIQUIDFIGHT_H
#define GAME_LIQUIDFIGHT_H

#include "Engine/Actor.h"
#include "Game/AimTarget.h"
#include "Game/Body.h"
#include "Game/Control.h"
#include "Game/LifeBar.h"
#include "Game/Meryl.h"
#include "Game/Target.h"

/* The fist fight with Liquid (the name on his life bar) on top of Metal Gear Rex. What he does is a function that is called every frame with
 * the frames it has run for: LiquidMoves.c has those that a decision leads to and those for his falls. Another file decides (mCommand) and
 * makes the actor, one more has what happens when he is hit. */

struct Liquid;
struct Camera;
typedef void (*LiquidFunc)(struct Liquid* self, s32 time);
typedef void (*LiquidEffect)(struct Liquid* self);

enum { kLiquidEffects = 8, kLiquidWalls = 8 };

enum {                              /* Liquid.mDrop */
    kLiquidStands = 0,
    kLiquidHangs = 1,               /* on the edge, and climbs back */
    kLiquidFalls = 2,               /* 2 and 3: down from the edge, slowly (a guess) */
    kLiquidSinks = 3
};

enum {                              /* Liquid.mCameraMode; 0 at first: the camera stands still */
    kLiquidCamFollows = 6,          /* it goes along with Snake, from the same side */
    kLiquidCamLiquid = 7,           /* on Liquid */
    kLiquidCamEdge = 8,             /* Snake hangs on the edge, or falls */
    kLiquidCamReturns = 9,          /* from there to 6 */
    kLiquidCamRound = 10            /* three views of Liquid, one after the other */
};

typedef struct Liquid {
    Actor mActor;                   /* 0x000 */
    Control mControl;               /* 0x030 */
    u8 x110_[0xB0];                 /* 0x110  goes with the control */
    Body mBody;                     /* 0x1C0 */
    u8 x1ec_[0x1DC];
    Angles mTurn;                   /* 0x3C8  of the bone 12, towards Snake */
    u8 x3d0_[0x40];
    Lighting mLighting;             /* 0x410 */
    Target mTarget;                 /* 0x490 */
    Target mSecondTarget;           /* 0x550  at his feet */
    Target mAttack;                 /* 0x610  his blows */
    Target mHitBy;                  /* 0x6D0  a copy of the attack that hit him last */
    TargetDamage mDamage;           /* 0x790 */
    TargetDamage mAttackDamage;     /* 0x7B0 */
    s32 mFall;                      /* 0x7D0  mControl.mStep.y */
    f32 mEdgeHeight;                /* 0x7D4  of the edge he hangs on */
    u32 mEdge;                      /* 0x7D8  0 to 7, which one */
    u8 x7dc_[0x24];
    TargetTouch mTouch;             /* 0x800  whoever holds or throws him: x0_ is the other's Control */
    LiquidFunc mAct;                /* 0x810  what he does */
    LiquidFunc mAct2;               /* 0x814  or NULL */
    s32 mTime;                      /* 0x818  frames of mAct */
    s32 mTime2;                     /* 0x81C */
    s32 mMotion;                    /* 0x820 */
    s32 mIsDone;                    /* 0x824  1 for one frame: mAct has come to its end */
    s32 x828_;                      /* 0x828  the same: 1 while he is thrown (a guess) */
    s32 mSafeTime;                  /* 0x82C  frames in which nothing touches him */
    u8 x830_[0x20];
    s32 mCommand;                   /* 0x850  what he has decided to do, see LiquidObey */
    s32 mWay;                       /* 0x854  the angle he goes, -1: none */
    s32 x858_;                      /* 0x858  0 */
    s32 mPhase;                     /* 0x85C  0: it begins, then 3, 2, 4 (see LiquidThink.c) */
    s32 mState;                     /* 0x860  1 to 6: which of the phase's functions decides, */
    s32 mStep;                      /* 0x864  and which one that calls */
    s32 mStepTime;                  /* 0x868  counted by the step */
    s32 mNearTime;                  /* 0x86C  frames that Snake was near */
    Vec4 mGoal;                     /* 0x870  where he walks to */
    s32 x880_;                      /* 0x880  counts down from three minutes */
    s32 mFrames;                    /* 0x884  since the last step, counted in every frame */
    s32 mTries;                     /* 0x888  counts what he has tried (a guess) */
    s32 x88c_;
    s32 mLife;                      /* 0x890 */
    u8 x894_[4];
    Vec4* mPath;                    /* 0x898  two places, one after the other, */
    s32 mPathAt;                    /* 0x89C  and which one is next */
    s32 mCameraMode;                /* 0x8A0  kLiquidCam... */
    s32 mStrikesBack;               /* 0x8A4  1: he attacks as soon as he can (a guess) */
    s32 mCorner;                    /* 0x8A8  0 to 3, where he waits */
    s32 mDrop;                      /* 0x8AC  kLiquidHangs... */
    s32 mLeftGround;                /* 0x8B0  1 for one frame: he went over the edge */
    s32 mSnakeYaw;                  /* 0x8B4  the angle to Snake */
    s32 mSnakeDistance;             /* 0x8B8  less 100 mm */
    u8 x8bc_[4];
    u64 mHitKind;                   /* 0x8C0  mKind of what hit him */
    s32 mOverTime;                  /* 0x8C8  frames since the time was up, 0: it isn't */
    s32 x8cc_;                      /* 0x8CC  the script's option m */
    LiquidEffect mEffects[kLiquidEffects];      /* 0x8D0  called every frame, see LiquidEffects.c */
    s32 x8f0_;                      /* 0x8F0  the option e */
    s32 mSnakeDiedScript;           /* 0x8F4  the option b, -1: none */
    s32 x8f8_;                      /* 0x8F8  the option s */
    s32 mVoices[19];                /* 0x8FC  what he says */
    s32 mTexts[19];                 /* 0x948  the option v: the subtitles */
    u8 x994_[4];
    s32 mPunchLoss;                 /* 0x998  these three: the option y, what he loses by Snake's blows */
    s32 mKickLoss;                  /* 0x99C  a guess */
    s32 mThrowLoss;                 /* 0x9A0 */
    s32 mForces[5];                 /* 0x9A4  the option z: the damage his blows do */
    u8 x9b8_[8];
    LifeBar mLifeBar;               /* 0x9C0 */
    struct Camera* mCamera;         /* 0xA28  CameraNew's */
    s32 mHasHit;                    /* 0xA2C  1: a blow of his met something */
    TagPocket mTag;                  /* 0xA30  his dog tag. mTag.mIsShown not 0: he has lost it */
    u8 xa5c_[0x10];
    s32 mTimeLeft;                  /* 0xA6C  the option t; until the end */
    s32 xa70_;                      /* 0xA70  bits; 1, 2, 4: see LiquidActor.c; 8: Snake's button is held back */
    Vec4 mCameraPlace;              /* 0xA74  what the camera films while Snake hangs or falls, */
    Angles mCameraAngles;           /* 0xA84  from where, */
    s32 mCameraDistance;            /* 0xA8C  and how far away */
    s32 mBlows;                     /* 0xA90  that hit him one after the other */
    s32 mBlowTime;                  /* 0xA94  frames since the last one, 0: none */
    s32 mWasBeaten;                 /* 0xA98  1: by three in a row */
    void* mTagChain;                /* 0xA9C  an actor (HairNew) */
    void* mHair;                    /* 0xAA0  the same */
    s32* mWalls[kLiquidWalls];      /* 0xAA4  around the place; their first word's bit 8: off */
    u8 xac4_[0xC];
} Liquid;
CHECK_OFFSETOF(Liquid, mTurn, 0x3C8);
CHECK_OFFSETOF(Liquid, mTarget, 0x490);
CHECK_OFFSETOF(Liquid, mAttack, 0x610);
CHECK_OFFSETOF(Liquid, mTouch, 0x800);
CHECK_OFFSETOF(Liquid, mCommand, 0x850);
CHECK_OFFSETOF(Liquid, mLife, 0x890);
CHECK_OFFSETOF(Liquid, mHitKind, 0x8C0);
CHECK_OFFSETOF(Liquid, mPunchLoss, 0x998);
CHECK_OFFSETOF(Liquid, mLifeBar, 0x9C0);
CHECK_OFFSETOF(Liquid, mCamera, 0xA28);
CHECK_OFFSETOF(Liquid, mWalls, 0xAA4);
CHECK_SIZEOF(Liquid, 0xAD0);

/* What he does from now on. */
INLINE void LiquidSet(Liquid* self, LiquidFunc act) {
    self->mAct = act;
    self->mTime = 0;
    self->mControl.mTurn.z = 0;
    self->mControl.mTurn.x = 0;
}

/* Turns the walls around the place on (1) or off. */
INLINE void LiquidSetWalls(Liquid* self, s32 on) {
    s32 i;

    if (on == 1) {
        for (i = 0; i < kLiquidWalls; i++) {
            *self->mWalls[i] &= ~8;
        }
    } else {
        for (i = 0; i < kLiquidWalls; i++) {
            *self->mWalls[i] |= 8;
        }
    }
}

extern s32 lbl_80561908;                    /* 1: Snake and Liquid hold each other (a guess) */

/* the weapons that count as hits: Target.mKind */
#define kHitBlow 0x30100000000LL
#define kHitKick 0x200000000LL

/* LiquidActs.c: what a blow of Snake's leads to, called by whoever finds that it has hit */
void LiquidHurt(Liquid* self, s32 time);            /* 7F0D02BC */
void LiquidThrownBack(Liquid* self, s32 time);      /* 7F0D0398 */
void LiquidFall(Liquid* self, s32 time);            /* 7F0D0590 */
extern const u8 gLiquidShakes1[];                   /* 7F478D34  for the pad's motors: when he breaks free */
extern const u8 gLiquidShakes2[];                   /* 7F478D40 */

/* LiquidMoves.c */
void LiquidAct(Liquid* self);                       /* 7F0D1360  his frame, called by the actor's update */
void LiquidStand(Liquid* self, s32 time);           /* 7F0D2BE0  the LiquidFunc that the others go back to */

/* LiquidThink.c */
void LiquidThink(Liquid* self);                     /* 7F0D9FD8  decides: sets mCommand and mWay */

/* LiquidActor.c */
void* NewLiquid(s32 name, s32 map);                 /* 7F0DBC10 */
void LiquidCameraSet(s32 mode);                     /* 7F0DA1F4 */

/* LiquidEffects.c */
s32 LiquidEffectAdd(Liquid* self, s32 number);      /* 7F0D6104  0: no room */
void LiquidEffectsRun(Liquid* self);                /* 7F0D6190 */

#endif
