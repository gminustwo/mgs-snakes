#ifndef GAME_JAILGUARD_H
#define GAME_JAILGUARD_H

#include "Engine/Actor.h"
#include "Engine/Light.h"
#include "Game/Body.h"
#include "Game/Control.h"
#include "Game/FigureTargets.h"
#include "Game/MerylAlly.h"
#include "Game/Radar.h"
#include "Game/Target.h"

/* The guard who watches Snake at one place of a stage (the script's command 0x195AAA; "jail" is a guess: both begin at fixed places a few
 * meters apart). It was two source files: JailGuard.c thinks (mCommand, mWalkYaw) and makes him, JailGuardActs.c moves him. Like the
 * Meryl of Game/MerylAlly.h he can be hit, held, choked and dragged. Meanings are guesses from the code where no more is said. */

struct JailGuard;

/* What he does now: called every frame, time counts from 0. Set by GuardDo. */
typedef void (*GuardAct)(struct JailGuard* self, s32 time);

enum {                              /* mCommand, for one frame */
    kGuardAims = 1,
    kGuardShoots = 2,               /* with kGuardAims */
    kGuardWatches = 4,
    kGuardCalls = 8
};

enum {                              /* mShakeFlags */
    kGuardShakes1 = 1,              /* how strong */
    kGuardShakes2 = 2,
    kGuardShakes3 = 4,
    kGuardShakesPart = 8            /* only the part that was hit */
};

typedef struct JailGuard {
    Actor mActor;                   /* 0x000 */
    Control mControl;               /* 0x030 */
    u8 x110_[0xB0];                 /* 0x110  goes with the control */
    Body mBody;                     /* 0x1C0 */
    RadarMark mMark;                /* 0x1EC */
    Lighting mLighting;             /* 0x210 */
    u8 x290_[4];
    Body mGun;                      /* 0x294  hangs on part 6 */
    Target mTargets[kFigureTargets];        /* 0x2C0 */
    Target mBlow;                   /* 0xC80 */
    Target mTouch;                  /* 0xD40 */
    TargetDamage mDamage;           /* 0xE00  his life; mTargets point to it */
    TargetDamage mBlowDamage;       /* 0xE20 */
    u8 xe40_[0x20];
    u8 xe60_[8];                    /* 0xE60  the TargetTouch of mTouch: this and the next two */
    AllyHolder* mHolder;            /* 0xE68  or NULL */
    s32 mHeldFlags;                 /* 0xE6C  kHeld... */
    s32 mHitTarget;                 /* 0xE70  the number of the one that was hit */
    s32 mVoice;                     /* 0xE74  that says his last words */
    s32 mLastWords[1];              /* 0xE78  sounds */
    s32 mLastWord;                  /* 0xE7C  which one; -1, -2 when it was said */
    s32 mCries[2];                  /* 0xE80  sounds */
    s32 mFall;                      /* 0xE88  his step up or down */
    Angles mTurn;                   /* 0xE8C  of his chest (a guess: bone 2) */
    s32 mSpotYaw;                   /* 0xE94  the way to the place he watches */
    s32 mGoalYaw;                   /* 0xE98  the way he has to go */
    s32 mGoalDistance;              /* 0xE9C */
    s32 xea0_;
    Vec4 mGoal;                     /* 0xEA4 */
    Angles mDoor;                   /* 0xEB4  x, y, z: a place he goes to at the end (a guess) */
    GuardAct mAct;                  /* 0xEBC */
    s32 xec0_;
    s32 mActTime;                   /* 0xEC4 */
    s32 xec8_;
    s32 mMotion;                    /* 0xECC  a place in the list of his motions */
    s32 mYaw;                       /* 0xED0  where he looks */
    s32 mAimYaw;                    /* 0xED4  goes there */
    s32 mAimPitch;                  /* 0xED8 */
    s16 mWait;                      /* 0xEDC */
    s32 mCommand;                   /* 0xEE0 */
    s32 mWalkYaw;                   /* 0xEE4  -1: stands */
    s32 xee8_;                      /* 0xEE8  these two: 0, or he doesn't think at all */
    s32 xeec_;
    s32 mMode;                      /* 0xEF0 */
    s32 mModeTime;                  /* 0xEF4 */
    s32 mSpread;                    /* 0xEF8  of a shot */
    s32 mHurtKind;                  /* 0xEFC  how he was hit or held last */
    s32 mIsOnBack;                  /* 0xF00 */
    s32 mWake;                      /* 0xF04  0: sleeps */
    s32 mStamina;                   /* 0xF08  0: is out */
    s32 mFallsNot;                  /* 0xF0C  hit while he lay: no new motion */
    s32 mBleeds;                    /* 0xF10 */
    u8 xf14_[0x10];
    s32 mMarksKind;                 /* 0xF24 */
    void* mMarks;                   /* 0xF28  an actor */
    s32 mShakeFlags;                /* 0xF2C */
    void* mShake;                   /* 0xF30 */
    void* mScars;                   /* 0xF34  the marks of bullets */
    Vec4 mHitAt;                    /* 0xF38 */
    void* mShot;                    /* 0xF48  his own last bullet, which doesn't hurt him */
    s32 mThinkTime;                 /* 0xF4C */
    s32 mPhaseTime;                 /* 0xF50 */
    u8 xf54_[4];
    s32 mSnakeYaw;                  /* 0xF58 */
    s32 mSnakeDistance;             /* 0xF5C */
    u8 xf60_[4];
    void* xf64_;                    /* 0xF64  two actors that end with him, or NULL */
    void* xf68_;
    f32 mShade;                     /* 0xF6C  1 down to 0.35, see fn_7F0A8C9C */
    TagPocket mTag;                  /* 0xF70 */
    s32 mHere;                      /* 0xF9C  places, see Game/Ground.h */
    s32 mNext;                      /* 0xFA0 */
    s32 mGoalBefore;                /* 0xFA4 */
    Vec4 xfa8_;
    s32 mStart;                     /* 0xFB8 */
    s32 mStartMap;                  /* 0xFBC */
    s32 mGoalPlace;                 /* 0xFC0 */
    u8 xfc4_[4];
    Vec4 mNextPoint;                /* 0xFC8 */
    s32 mIsFar;                     /* 0xFD8  the goal is in another zone */
    u8 xfdc_[4];
} JailGuard;
CHECK_OFFSETOF(JailGuard, mBody, 0x1C0);
CHECK_OFFSETOF(JailGuard, mMark, 0x1EC);
CHECK_OFFSETOF(JailGuard, mGun, 0x294);
CHECK_OFFSETOF(JailGuard, mTargets, 0x2C0);
CHECK_OFFSETOF(JailGuard, mTouch, 0xD40);
CHECK_OFFSETOF(JailGuard, mHolder, 0xE68);
CHECK_OFFSETOF(JailGuard, mFall, 0xE88);
CHECK_OFFSETOF(JailGuard, mAct, 0xEBC);
CHECK_OFFSETOF(JailGuard, mMode, 0xEF0);
CHECK_OFFSETOF(JailGuard, mMarksKind, 0xF24);
CHECK_OFFSETOF(JailGuard, mShot, 0xF48);
CHECK_OFFSETOF(JailGuard, mSnakeYaw, 0xF58);
CHECK_OFFSETOF(JailGuard, mTag, 0xF70);
CHECK_OFFSETOF(JailGuard, mNextPoint, 0xFC8);
CHECK_SIZEOF(JailGuard, 0xFE0);

extern s32 lbl_805594C0;            /* how far the scene is, up to 12; the file of 7F0ACF9C sets it */
extern JailGuard* gJailGuard;       /* 805594C8  NULL: he isn't there */

/* JailGuard.c */
void fn_7F0A8468(JailGuard* self);          /* what he wants to do next */
Control* fn_7F0A8C1C(void);                 /* his, or NULL */
s32 fn_7F0A8C40(void);                      /* 1: he is dead */
s32 fn_7F0A8C6C(void);                      /* 1: he is alive and well; he has to be there */
f32 fn_7F0A8C9C(void);                      /* gets darker with every call */
void fn_7F0A8FDC(JailGuard* self);          /* he can be hit and touched, */
void fn_7F0A9010(JailGuard* self);          /* can't, */
void fn_7F0A90A8(JailGuard* self);          /* or only the shots count */
void fn_7F0A91B4(JailGuard* self);          /* can't be touched */
s32 fn_7F0A94E8(const s16* from, const s16* to);        /* the direction from one to the other */
void* NewJailGuard(s32 name);               /* 7F0A99BC */

/* JailGuardActs.c */
void fn_7F0A9A68(JailGuard* self);          /* his frame */
void fn_7F0AAFD4(JailGuard* self);          /* forgets what hit him */

#endif
