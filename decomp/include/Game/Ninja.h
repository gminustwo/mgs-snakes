#ifndef GAME_NINJA_H
#define GAME_NINJA_H

#include "Engine/Actor.h"
#include "Engine/Transform.h"
#include "Game/AimTarget.h"
#include "Game/Body.h"
#include "Game/Camera.h"
#include "Game/Control.h"
#include "Game/LifeBar.h"
#include "Game/Target.h"

/* The fight with the cyborg ninja (Gray Fox). The fight has eight phases, each of them states, each state steps; what the steps do is in
 * the first half (7F0C2BF8-7F0C6A5C), which one comes next in NinjaPhases.c. */

enum { kNinjaRoutes = 16, kNinjaRoutePoints = 32, kNinjaTasks = 8, kNinjaTexts = 34 };

/* Ninja.mAction, by the acts of NinjaAct.c. 7 to 10 and 21 to 30 are others: he stands, falls or gets up in some way. */
enum {
    kNinjaJump = 1, kNinjaJump2, kNinjaJump3, kNinjaJump4, kNinjaVanish, kNinjaVanish2,
    kNinjaStrike = 12, kNinjaStrike2, kNinjaStrike3, kNinjaStrike4, kNinjaStrike5, kNinjaStrike6, kNinjaStrikeJump, kNinjaStrike7,
    kNinjaSpin
};

typedef struct NinjaRoute {         /* one of the map's patrols (Game/Ground.h) */
    s32 mCount;                     /* 0x000 */
    Vec4 mPoints[kNinjaRoutePoints];        /* 0x004 */
} NinjaRoute;
CHECK_SIZEOF(NinjaRoute, 0x204);

struct Ninja;
typedef void (*NinjaTask)(struct Ninja* self);
typedef void (*NinjaActFunc)(struct Ninja* self, s32 time);

typedef struct Ninja {
    ActorListEnd mActor;            /* 0x0000  as much as an actor that has no owner needs */
    Control mControl;               /* 0x0020 */
    u8 x100_[0xB0];
    Body mBody;                     /* 0x01B0 */
    u8 x1dc_[0x98];
    Vec4 mTurns[21];                /* 0x0274  for his bones, see fn_7F042C1C (a guess) */
    Angles mTurns2[21];             /* 0x03C4  more angles for them; only the head's (12) is used */
    Lighting mLighting;             /* 0x046C */
    s32 x4ec_;                      /* 0x04EC  0: the one that fights (a guess) */
    Body mSword;                    /* 0x04F0 */
    s32 x51c_;                      /* 0x051C  1: he fights without the sword (a guess) */
    Target mTarget;                 /* 0x0520 */
    TargetDamage mDamage;           /* 0x05E0 */
    Target mAttack;                 /* 0x0600 */
    TargetDamage mAttackDamage;     /* 0x06C0 */
    TargetTouch mTouch;             /* 0x06E0 */
    AimTarget mAimTarget;           /* 0x06F0 */
    s32 mSpeedUp;                   /* 0x0710  how fast he rises, 16 less each frame */
    Vec4 mActFrom;                  /* 0x0714  where he was when the act began */
    NinjaRoute mRoutes[kNinjaRoutes];       /* 0x0724 */
    s16 mRouteCount;                /* 0x2764 */
    u8 x2766_[2];
    s16 mRoute;                     /* 0x2768  which one he follows, */
    s16 mPoint;                     /* 0x276A  and its point */
    Vec4 mGoal;                     /* 0x276C  where he goes */
    s32 mGoalZone;                  /* 0x277C  the zones it is in, one a byte (a guess) */
    s32 mWayZone;                   /* 0x2780  mGoalZone when the way there was looked for, -1: it wasn't yet */
    s32 mZone;                      /* 0x2784  the zones he is in */
    s32 mNextZone;                  /* 0x2788  the next ones on the way, */
    Vec4 mNext;                     /* 0x278C  and where they are */
    s32 mKeptZone;                  /* 0x279C  mGoalZone and */
    Vec4 mKeptGoal;                 /* 0x27A0  mGoal, put aside */
    NinjaActFunc mAct;              /* 0x27B0  what he does, NULL: he stands */
    NinjaActFunc mAct2;             /* 0x27B4  something on top of it, or NULL */
    s32 mActTime;                   /* 0x27B8  frames since mAct began, */
    s32 mAct2Time;                  /* 0x27BC  and mAct2 */
    s32 mMotion;                    /* 0x27C0  see NinjaPlay in NinjaAct.c; 0: he stands */
    s32 mIsDone;                    /* 0x27C4  1 in this frame: the act has come to its end */
    s32 x27c8_;                     /* 0x27C8  1: nothing between him and Snake (a guess) */
    s32 mAction;                    /* 0x27CC  what he shall do in this frame, -1: nothing */
    s32 mTurnTo;                    /* 0x27D0  the yaw he shall turn to, -1: none */
    s32 x27d4_;                     /* 0x27D4 */
    s32 x27d8_;                     /* 0x27D8 */
    s32 mFlags;                     /* 0x27DC  of this frame: 2, 4 */
    s32 mPhase;                     /* 0x27E0  0 to 7 */
    s32 mState;                     /* 0x27E4  0 to 9 */
    s32 mStep;                      /* 0x27E8 */
    s32 mStepTime;                  /* 0x27EC  frames since the step began */
    s32 mStateTime;                 /* 0x27F0  frames since the state began, or the step */
    s32 mFrames;                    /* 0x27F4  since he was made */
    s32 mCount;                     /* 0x27F8  attacks or hits, for the phase to go on */
    s32 mPlaces;                    /* 0x27FC  how often he appeared somewhere else */
    s32 mLife;                      /* 0x2800  255 at first */
    s32 x2804_;
    s32 mFilm;                      /* 0x2808  how the camera films him, 0 to 7 */
    s32 mSafeTime;                  /* 0x280C  frames in which nothing hits him */
    s32 mEyeOn;                     /* 0x2810  1 in this frame: his eye shines */
    s32 mSwordShown;                /* 0x2814  0: no sword and no trail behind it, 1; 2: a brighter trail */
    s32 mIsActive;                  /* 0x2818  1 in this frame: what hangs on his parts 4 and 8 is shown (a guess) */
    s32 mSparks;                    /* 0x281C  1 in this frame: sparks run over his body, 2: none */
    u8 x2820_[4];
    s32 x2824_;                     /* 0x2824  1 in this frame: he is down (a guess) */
    s32 x2828_;                     /* 0x2828  1 when phase 3 begins, until he is hit hard */
    s32 mStuck;                     /* 0x282C  in this frame: 1: he may not go there, 2: he is too high (a guess) */
    s32 x2830_;                     /* 0x2830  not 0: he can't be pushed, and nothing is active */
    s32 mMaxLife;                   /* 0x2834 */
    void* mActors[2];               /* 0x2838  or NULL: effects that go with him while he is seen (a guess) */
    s32 x2840_[2];                  /* 0x2840  what fn_7F0BB40C returned */
    s32 mSnakeYaw;                  /* 0x2848  the way to Snake (a guess) */
    s32 mSnakeDistance;             /* 0x284C */
    u8 x2850_[8];
    u64 mHit;                       /* 0x2858  the weapon that hit him in this frame, 0: none */
    u64 mLastHit;                   /* 0x2860  the one that he still feels */
    s32 mHits;                      /* 0x2868  in a row */
    NinjaTask mTasks[kNinjaTasks];  /* 0x286C  run every frame, NULL: free */
    Angles mCorners[4];             /* 0x288C  x, z: a box around his hands and feet */
    u8 x28ac_[4];
    Angles x28b0_;                  /* 0x28B0 */
    s32 mEndScript;                 /* 0x28B8  the script's "e", called at the end */
    s32 mPhaseScript;               /* 0x28BC  "w", called when phase 3 begins */
    s32 mStartScript;               /* 0x28C0  "b" */
    s32 mTexts[kNinjaTexts];        /* 0x28C4  the script's "v": numbers of what he says, for StreamPlayVoice */
    s32 mVoice;                     /* 0x294C  the sound that he speaks with */
    s32 mStream;                    /* 0x2950 */
    s32 x2954_;                     /* 0x2954 */
    s16 x2958_;                     /* 0x2958  frames left of something that a loud noise began */
    s16 mHitSound;                  /* 0x295A  1: this attack has not been heard to hit yet */
    s16 mWayOut;                    /* 0x295C  the yaw to the place that he jumps to (a guess) */
    u8 x295e_[2];
    u8 mWeak[4];                    /* 0x2960  what kinds of hits cost him, by the game's difficulty or the script's "y", */
    u8 mForce[4];                   /* 0x2964  and what his attacks cost Snake, "z" */
    Camera* mCamera;                /* 0x2968 */
    u8 x296c_[4];
    LifeBar mBar;                   /* 0x2970 */
    s32 mAlarm;                     /* 0x29D8  lbl_8057EFF0 of the frame before */
    s8 mHasHit;                     /* 0x29DC  1: his attack met somebody */
    u8 x29dd_[3];
    s32 mAmmo;                      /* 0x29E0  Snake's count of weapon 21 when it was looked at last */
    void* mEye;                     /* 0x29E4  the actor that lights his eye. These three are sent to it: */
    s32 mEyeTime;                   /* 0x29E8  counts down to the next flicker */
    s32 mEyeLight;                  /* 0x29EC  0 to 255 */
    s32 mEyeFrames;                 /* 0x29F0  to get there */
    u8 x29f4_[4];
    u64 mHurtKind;                  /* 0x29F8  Target.mKind of what hurt him last */
    s32 x2a00_;                     /* 0x2A00  counts, for what he says */
    s32 mTaunts;                    /* 0x2A04  how often he ran after Snake's back (a guess) */
    s32 mFalls;                     /* 0x2A08 */
    s32 mTeases;                    /* 0x2A0C  0 to 5: what he says next (a guess) */
    s32 x2a10_;                     /* 0x2A10  the same for something else */
    s16 mSnakeItem;                 /* 0x2A14  Snake's things while a scene has taken them */
    s16 mSnakeWeapon;               /* 0x2A16 */
    u8 x2a18_[8];
} Ninja;
CHECK_OFFSETOF(Ninja, mBody, 0x1B0);
CHECK_OFFSETOF(Ninja, mLighting, 0x46C);
CHECK_OFFSETOF(Ninja, mAimTarget, 0x6F0);
CHECK_OFFSETOF(Ninja, mRouteCount, 0x2764);
CHECK_OFFSETOF(Ninja, mGoal, 0x276C);
CHECK_OFFSETOF(Ninja, mKeptGoal, 0x27A0);
CHECK_OFFSETOF(Ninja, mTasks, 0x286C);
CHECK_OFFSETOF(Ninja, mBar, 0x2970);
CHECK_OFFSETOF(Ninja, mAction, 0x27CC);
CHECK_OFFSETOF(Ninja, mLife, 0x2800);
CHECK_OFFSETOF(Ninja, mActors, 0x2838);
CHECK_OFFSETOF(Ninja, mHit, 0x2858);
CHECK_OFFSETOF(Ninja, mEndScript, 0x28B8);
CHECK_OFFSETOF(Ninja, mVoice, 0x294C);
CHECK_OFFSETOF(Ninja, mAlarm, 0x29D8);
CHECK_OFFSETOF(Ninja, mFalls, 0x2A08);
CHECK_OFFSETOF(Ninja, mAct, 0x27B0);
CHECK_OFFSETOF(Ninja, mSparks, 0x281C);
CHECK_OFFSETOF(Ninja, mHurtKind, 0x29F8);
CHECK_SIZEOF(Ninja, 0x2A20);

/* NinjaTrail.c */
void* NewNinjaTrail(Matrix* sword, Vec4* tip, Vec4* hilt, s32* isShown);        /* 7F0BBA10  what the sword draws in the air */

/* NinjaAct.c, 7F0BBAB4-7F0C0F90 */
void NinjaTargetFunc(Target* attack, Target* target, void* data);       /* 7F0BBBD8  he is hit */
void NinjaFrame(Ninja* self);                   /* 7F0BBB8C  he thinks, and does it */
s32 NinjaAddTask(Ninja* self, s32 number);      /* 7F0C0F04  0: no room */
s32 NinjaRemoveTask(Ninja* self, NinjaTask task);       /* 7F0C0F50 */

/* 7F0C2BF8-7F0C6A5C. A step's function returns 0 while it goes on. */
void NinjaSetFilm(s32 number);
void NinjaSay(Ninja* self, s32 text);        /* he says that, if he is quiet and the play goes on */
void NinjaGiveThings(Ninja* self);                  /* Snake has his weapon and item again */
void fn_7F0C2CDC(Ninja* self);                  /* every frame: he says something when Snake's ammo 21 changes */
void NinjaTalk(Ninja* self);
void NinjaGoalNextPoint(Ninja* self);                  /* mGoal: the next point of his way */
void NinjaGoalAnyPoint(Ninja* self);                  /* mGoal: any point */
void NinjaGoalNextZone(Ninja* self);                  /* another mGoal on the way */
void NinjaGoalKept(Ninja* self);                  /* the one before again */
void NinjaGoalMiddle(Ninja* self);
void NinjaGoalHide(Ninja* self);
void NinjaGoalCopy(Ninja* self);
void NinjaGoalFar(Ninja* self);
void NinjaGoalFarther(Ninja* self);
s32 NinjaGoalPlace(Ninja* self);                   /* mGoal: one of the places where he appears; 1: every sixth time */
s32 NinjaGoalToward(Ninja* self, s32 zone);
s32 NinjaTurnToGoal(Ninja* self, s32 distance);
void NinjaChangeRoute(Ninja* self);
s32 NinjaPickAttack(Ninja* self);                   /* which attack is near enough, 0: none */
s32 NinjaIsHit(Ninja* self);                   /* 1: he was hit, and the state is another one */
s32 NinjaIsHit2(Ninja* self);
s32 NinjaIsHit3(Ninja* self);
s32 NinjaIsHit4(Ninja* self);
void NinjaStepScene(Ninja* self);
void NinjaStepScene2(Ninja* self);
s32 NinjaStepNone(Ninja* self);
s32 NinjaStepNone2(Ninja* self);
s32 NinjaStepCopies(Ninja* self);
s32 fn_7F0C4E18(Ninja* self);
void fn_7F0C4E6C(s32 angle, s32 length, Angles* to);            /* so far in that direction, y 0 */
s32 NinjaStepAside(Ninja* self);
s32 NinjaStepWalk(Ninja* self);
s32 NinjaStepJump(Ninja* self);
s32 NinjaStepJumpAside(Ninja* self);
s32 NinjaStepVanish(Ninja* self);
s32 NinjaStepVanish2(Ninja* self);
void NinjaStepAppear(Ninja* self);
s32 NinjaStepVanishToSnake(Ninja* self);
s32 NinjaStepVanishScene(Ninja* self);
s32 NinjaStepVanishFar(Ninja* self);
s32 NinjaStepJumpAway(Ninja* self);
s32 NinjaStepAwaitEnd(Ninja* self);
s32 fn_7F0C55A8(Ninja* self);
s32 fn_7F0C55EC(Ninja* self);
s32 NinjaStepStunned(Ninja* self);
s32 NinjaStepRecover(Ninja* self);
s32 fn_7F0C5788(Ninja* self);
s32 NinjaStepTease(Ninja* self);
s32 NinjaStepWait(Ninja* self);                   /* mStepTime++ */
s32 NinjaStepHurt(Ninja* self);
s32 NinjaPointCommand(Ninja* self);
s32 NinjaStepChase(Ninja* self);
s32 NinjaStepRunAtSnake(Ninja* self);
s32 NinjaStepGo(Ninja* self);
s32 NinjaStepGoStraight(Ninja* self);
s32 NinjaStepGoToward(Ninja* self);
s32 NinjaStepHide(Ninja* self);
s32 NinjaStepHidden(Ninja* self);
s32 NinjaStepAwaitSnake(Ninja* self);
void NinjaStepPause(Ninja* self);
void NinjaStepStand(Ninja* self);
void NinjaStepWaitNear(Ninja* self);
void NinjaStepSeesWeapon(Ninja* self);
void NinjaStepWaitNear2(Ninja* self);
void NinjaStepReady(Ninja* self);
s32 NinjaStepStand2(Ninja* self);
s32 NinjaStepFace(Ninja* self);
s32 NinjaStepStrike(Ninja* self);
s32 NinjaStepStrike2(Ninja* self);
s32 NinjaStepStrike3(Ninja* self);
s32 NinjaStepStrike4(Ninja* self);
s32 NinjaStepStrike5(Ninja* self);
s32 NinjaStepStrike6(Ninja* self);
s32 NinjaStepStrikeJump(Ninja* self);
s32 NinjaStepStrike7(Ninja* self);
s32 NinjaStepSpin(Ninja* self);
s32 NinjaStepSay(Ninja* self);

extern s32 lbl_805618C8;            /* mAttack is on the list in this frame */

extern s32 lbl_805618F8;            /* frames left, 600 when mAlarm rises; NinjaPhases.c counts it down */

/* NinjaPhases.c */
extern s32 lbl_805618CC;            /* 1: phase 4 has begun and he hides (a guess) */
void NinjaThink(Ninja* self);                   /* 7F0CA7EC  his frame: the phase, the state and the step decide what he does */

#endif
