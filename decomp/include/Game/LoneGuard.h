#ifndef GAME_LONEGUARD_H
#define GAME_LONEGUARD_H

#include "Engine/Actor.h"
#include "Engine/Light.h"
#include "Engine/Pad.h"
#include "Game/AimTarget.h"
#include "Game/Body.h"
#include "Game/BoxWatch.h"
#include "Game/Camera.h"
#include "Game/CaveWay.h"
#include "Game/Control.h"
#include "Game/Radar.h"
#include "Game/Ragdoll.h"
#include "Game/Target.h"

/* A guard (the model "in_door") with a part of his own in the story: he walks the ways the script gives him, notices Snake, speaks, can be
 * held, thrown and knocked out, and tells the script how it went. Who he is isn't known; perhaps Meryl in a guard's clothes.
 * One source file: LoneGuard.c (7F4344FC-7F4385AC) has the setup, his tools and the first acts, LoneGuardActs.c (from 7F438918) the
 * others, how he is hurt and his modes. Names and meanings are guesses from the code where no more is said. */

struct LoneGuard;

/* What he does now: called every frame, time counts from 0. */
typedef void (*LoneGuardAct)(struct LoneGuard* self, s32 time);

enum {                              /* mFlags */
    kLoneSeesSnake2 = 2,            /* a guess, see fn_7F435EA8 */
    kLoneModeNext = 8,              /* mNextMode counts */
    kLoneFlag20 = 0x20,
    kLoneCantBeHit = 0x200,         /* he falls or lies */
    kLoneHeld = 0x800,
    kLoneOut = 0x1000,              /* he takes no part any more */
    kLoneFlag80000000 = 0x80000000
};

enum {                              /* mSnakeBits */
    kSnakeInBox = 1,                /* gState->x15cc_ and gSnakeStatus & 2 */
    kSnakeInZone1 = 2,              /* in the zone 0x565AF5 */
    kSnakeInZone2 = 8               /* in the zone 0x8630C3 */
};

enum {                              /* mTouched.xc_, guesses */
    kHoldStarts = 1,                /* in Snake's as well: the guard has gone */
    kHoldKills = 0x4000,            /* he breaks his neck */
    kHoldTightens = 0x1000,
    kHoldThrown = 0x8000,
    kHoldLetGo = 0x20000
};

enum { kLoneWays = 5, kLonePoints = 16, kLoneVoices = 18, kLoneScripts = 8, kLoneHitsMost = 10 };

typedef struct LoneGuard {
    Actor mActor;                   /* 0x000 */
    Control mControl;               /* 0x030 */
    BoxWatch mWatch;                /* 0x110  which boxes he is in */
    u8 x1b8_[8];
    Body mBody;                     /* 0x1C0 */
    s32 mEyes;                      /* 0x1EC  the state that the actor of fn_7F3828F4 looks at; 1: he blinks, 5: shut (a guess) */
    Ragdoll* mShake;                /* 0x1F0 */
    s32 mShakeStrength;             /* 0x1F4 */
    u8 x1f8_[0x9C];
    Angles mBodyTurns[32];          /* 0x294  what fn_7F042C1C gives the body */
    Angles mTurns[16];              /* 0x394  of his bones: cleared by LoneClearTurns */
    Lighting mLighting;             /* 0x414 */
    u8 x494_[0xC];
    Target mBlow;                   /* 0x4A0  hits Snake */
    Target mTarget;                 /* 0x560 */
    Target mTouch;                  /* 0x620  what Snake runs into */
    TargetTouch mTouched;           /* 0x6E0  mOther: Snake's while he holds him; xc_: kHold... */
    AimTarget mAim;                 /* 0x6F0 */
    TargetDamage mDamage;           /* 0x710  his life; x16_ counts how often he was knocked out: 10 kill him */
    TargetDamage mBlowDamage;       /* 0x730 */
    RadarMark mMark;                /* 0x750 */
    s32 mMarkColor;                 /* 0x774 */
    void* mGun;                     /* 0x778  LoneGuardGun.c */
    void* x77c_;                    /* 0x77C  an actor that ends with him */
    u8 x780_[4];
    s32 mGunFlags;                  /* 0x784  kLoneGun... */
    void* x788_;                    /* 0x788  an actor that ends with him */
    u8 x78c_[0x14];
    Vec4 mWays[kLoneWays][kLonePoints];     /* 0x7A0  w: what he does there */
    Vec4* mPoint;                   /* 0xCA0  in mWays: where he goes */
    s32 mArrived;                   /* 0xCA4 */
    s32 xca8_;
    CaveWay mWay;                   /* 0xCAC */
    Vec4 xcdc_;                     /* 0xCDC  mWays[0][0] */
    Vec4 mPost;                     /* 0xCEC  mWays[4][0] */
    s32 mMode;                      /* 0xCFC */
    s32 mModeTime;                  /* 0xD00 */
    s32 mNextMode;                  /* 0xD04  below 0: he goes */
    s32 xd08_;
    s32 mFlags;                     /* 0xD0C */
    u8 xd10_[4];
    s32 mSnakeBits;                 /* 0xD14 */
    s32 mLife;                      /* 0xD18 */
    u8 xd1c_[4];
    u64 mStatus;                    /* 0xD20  gSnakeStatus of the last frame */
    Vec4 mSpeed;                    /* 0xD28 */
    LoneGuardAct mAct;              /* 0xD38 */
    s32 mTime;                      /* 0xD3C  of mAct */
    u8 xd40_[4];
    LoneGuardAct mNextAct;          /* 0xD44 */
    LoneGuardAct mActBefore;        /* 0xD48  goes on after fn_7F439C8C */
    s32 mMotion;                    /* 0xD4C */
    void* mHeadMark;                /* 0xD50  the actor of fn_7F22DD68 */
    s16 mStep;                      /* 0xD54  of mAct */
    s16 mCount;                     /* 0xD56  frames, or what else mAct counts */
    s16 mPlace;                     /* 0xD58  where he looks for Snake next, see fn_7F4390B8 */
    s16 xd5a_;
    s16 xd5c_, xd5e_;               /* 0xD5C */
    s32 mDoor;                      /* 0xD60  a name that gets a message, */
    s32 mDoorOpens;                 /* 0xD64  this one */
    s16 xd68_, xd6a_;               /* 0xD68 */
    s32* mWall;                     /* 0xD6C  fn_7F10C1C8's; its flags come first, 8: off (a guess) */
    Vec4 mSeen;                     /* 0xD70  where Snake was, w: his direction */
    s32 xd80_;
    u16 xd84_;                      /* 0xD84  the option c */
    u16 xd86_;                      /* 0xD86  the option s */
    u16 mScene;                     /* 0xD88  the option f; a guess */
    u16 mKnockTime;                 /* 0xD8A  frames until the sound 0x725 */
    s32 xd8c_;
    s32 xd90_;
    s32 mVoices[kLoneVoices];       /* 0xD94 */
    s32 mTexts[kLoneVoices];        /* 0xDDC  the option v: a subtitle for each voice */
    s32 mScripts[kLoneScripts];     /* 0xE24  the option e: functions of the script */
    s32 mVoice;                     /* 0xE44  what he says */
    s32 mHeldTime;                  /* 0xE48 */
    Camera* mCamera;                /* 0xE4C */
} LoneGuard;
CHECK_SIZEOF(LoneGuard, 0xE50);
CHECK_OFFSETOF(LoneGuard, mBody, 0x1C0);
CHECK_OFFSETOF(LoneGuard, mTurns, 0x394);
CHECK_OFFSETOF(LoneGuard, mTarget, 0x560);
CHECK_OFFSETOF(LoneGuard, mAim, 0x6F0);
CHECK_OFFSETOF(LoneGuard, mMark, 0x750);
CHECK_OFFSETOF(LoneGuard, mGunFlags, 0x784);
CHECK_OFFSETOF(LoneGuard, mPoint, 0xCA0);
CHECK_OFFSETOF(LoneGuard, mMode, 0xCFC);
CHECK_OFFSETOF(LoneGuard, mAct, 0xD38);
CHECK_OFFSETOF(LoneGuard, mSeen, 0xD70);
CHECK_OFFSETOF(LoneGuard, mVoices, 0xD94);
CHECK_OFFSETOF(LoneGuard, mCamera, 0xE4C);

/* Game/LoneGuard.c */
void* NewLoneGuard(s32 name, s32 where);                /* 7F43569C  the script's command 0x5B9F50 */
s32 LoneTurnFromWall(LoneGuard* self);                   /* he turns away from the wall he falls against; 1: he did */
void LoneSetAct(LoneGuard* self, LoneGuardAct act);    /* begins an act */
void LoneSetMotion(LoneGuard* self, s32 motion, s32 frames);      /* begins a motion */
s32 LoneMotionEnded(LoneGuard* self);                   /* 1: it has ended */
s32 LoneHasFlags(LoneGuard* self, s32 flags);        /* 1: mFlags has one of these */
void LoneSetFlags(LoneGuard* self, s32 flags);       /* sets them */
void LoneClearFlags(LoneGuard* self, s32 flags);       /* clears them */
void LoneTurnBones(LoneGuard* self);                  /* his bones turn as mTurns says */
void LoneClearTurns(LoneGuard* self);                  /* clears mTurns */
void LoneSetMode(LoneGuard* self, s32 mode);        /* asks for a mode */
void LoneShowOnRadar(LoneGuard* self);                  /* the radar shows him */
void LoneHideOnRadar(LoneGuard* self);                  /* or not */
void LoneNoteSnakeNear(LoneGuard* self);                  /* Snake stands near him, nothing between: a bit in gSnakeStatus */
s32 LoneWallBefore(LoneGuard* self);                   /* how far from Snake the wall between them is, -1: there is none */
void fn_7F435B68(LoneGuard* self, LoneGuardAct next);
s32 LoneIsInBox(LoneGuard* self, u32 name);         /* 1: he is in the box of that name */
s32 LoneSnakeIsInBox(u32 name);                          /* 1: Snake is */
void LoneUpdateSnakeBits(LoneGuard* self);                  /* mSnakeBits */
void fn_7F435EA8(LoneGuard* self);
void fn_7F435FAC(LoneGuard* self);
void LoneSetWay(LoneGuard* self, s32 way);         /* goes to the first point of mWays[way] */
void LoneTurnToSnake(LoneGuard* self);                  /* he turns to Snake */
s32 LoneSnakeDistance(LoneGuard* self);                   /* how far Snake is, seen from above */
void LoneAimAtSnake(LoneGuard* self);                  /* he aims up or down at Snake */
void LoneGoToDoor(LoneGuard* self, s32 door, s32 opens, LoneGuardAct next);
void LoneLeave(LoneGuard* self);                  /* he goes, and tells the script how it was */
void LoneTellEnd(LoneGuard* self);
void LoneBeginMode(LoneGuard* self);                  /* the next mode begins */
void fn_7F436AD4(LoneGuard* self);
void fn_7F436CD4(LoneGuard* self);
void LoneSetAlarm(LoneGuard* self, s32 on);          /* the alarm (a guess) */
void LoneStepSounds(LoneGuard* self);                  /* sounds of his steps */
void fn_7F436F90(LoneGuard* self);
void fn_7F437040(Target* target);                   /* its blow is a new one: push 0 (a guess) */

/* acts */
void fn_7F4370D0(LoneGuard* self, s32 time);
void fn_7F4372E0(LoneGuard* self, s32 time);
void fn_7F437388(LoneGuard* self, s32 time);
void fn_7F43753C(LoneGuard* self, s32 time);
void fn_7F4378A8(LoneGuard* self, s32 time);
void fn_7F437A88(LoneGuard* self, s32 time);
void fn_7F437C34(LoneGuard* self, s32 time);
void fn_7F437E14(LoneGuard* self, s32 time);
void fn_7F437E7C(LoneGuard* self, s32 time);
void fn_7F438188(LoneGuard* self, s32 time);
void fn_7F43823C(LoneGuard* self, s32 time);
void fn_7F43845C(LoneGuard* self, s32 time);
void fn_7F4385AC(LoneGuard* self, s32 time);

/* Game/LoneGuardActs.c */
void fn_7F438918(LoneGuard* self, s32 time);
void fn_7F438AC4(LoneGuard* self, s32 time);
void fn_7F438DA0(LoneGuard* self, s32 time);
void fn_7F438F30(LoneGuard* self, s32 time);
void fn_7F439608(LoneGuard* self, s32 time);
void fn_7F439740(LoneGuard* self, s32 time);
void fn_7F439C8C(LoneGuard* self, s32 time);
void fn_7F43A228(LoneGuard* self, s32 time);
void fn_7F43A3A8(LoneGuard* self, s32 time);
void fn_7F43A550(LoneGuard* self, s32 time);
void fn_7F43A628(LoneGuard* self, s32 time);
void fn_7F43B138(LoneGuard* self, s32 time);
void fn_7F43B314(LoneGuard* self, s32 time);
void fn_7F43B3B8(LoneGuard* self, s32 time);
void fn_7F43B6E0(LoneGuard* self, s32 time);
void fn_7F43B868(LoneGuard* self, s32 time);
void fn_7F43C348(LoneGuard* self);                  /* his frame: the mode and the act */

extern s32 lbl_805B1A98;                            /* how it ended: 1, 2 or 3, for the script (a guess) */

/* Game/LoneGuardGun.c */
enum { kLoneGunShown = 1, kLoneGunShoots = 2 };     /* mGunFlags */
void* fn_7F43C674(Control* control, Body* body, s32 part, s32* flags);      /* his gun, an actor; NULL: no memory */

#endif
