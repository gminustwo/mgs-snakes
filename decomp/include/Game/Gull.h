#ifndef GAME_GULL_H
#define GAME_GULL_H

#include "Engine/Actor.h"
#include "Engine/Message.h"
#include "Game/Body.h"
#include "Game/Control.h"
#include "Game/MotionPoses.h"
#include "Game/PosePlay.h"
#include "Game/Target.h"

/* Sea gulls (their motions are the hash of "kamome") and the flock they belong to, which a script makes and commands by messages. All
 * gulls share one set of poses, worked out once. It was one long source file from 7F3635F0 to 7F373C48. The flock is an actor whose
 * children the gulls are; it runs their frames itself, their own updates are empty. */

struct GullFlock;
struct Gull;
typedef void (*GullFunc)(struct Gull* gull);
typedef void (*GullMove)(struct Gull* gull, s32 time);              /* what it shows; time: frames since that began */
typedef s32 (*GullTest)(struct Gull* gull);

enum {                              /* Gull.mHits */
    kGullHit = 1,
    kGullDead = 2,
    kGullAsleep = 4,                /* hit by a tranquilizer */
    kGullDizzy = 8,                 /* by a stun grenade */
    kGullHurt = 0x10,               /* takes no more hits for now */
    kGullLies = 0x100               /* a guess */
};

enum { kGullOrders = 36 };

typedef struct Gull {
    Actor mActor;                   /* 0x000 */
    Body mBody;                     /* 0x030 */
    Body mBody2;                    /* 0x05C  shown with mShown 1, */
    Body mBody3;                    /* 0x088  and with others: when its motion isn't one of the flock's poses */
    s16 mNumber;                    /* 0x0B4  in the flock, from 0 */
    s16 xb6_;
    s32 mSounds;                    /* 0x0B8  bits: what it is heard doing in this frame */
    s32 xbc_;
    s32 mOrder;                     /* 0x0C0  an order of the flock's: the message's first word, */
    s32 mOrderFrom;                 /* 0x0C4  and which message it was; -1: none */
    s32 mShown;                     /* 0x0C8  0: mBody */
    void* mMarks;                   /* 0x0CC  the stars or the Zs over its head, or NULL */
    s32 mMoveTime;                  /* 0x0D0  frames in mMove */
    s32 mHits;                      /* 0x0D4  kGull... */
    s16 xd8_;                       /* 0x0D8 */
    s16 mMoveDone;                  /* 0x0DA  the motion has come to its end in this frame */
    s32 mAction;                    /* 0x0DC  what the state wants to be shown */
    s32 mActionMotion;              /* 0x0E0  the motion that goes with it, for the moves that play one */
    s32 mLastAction;                /* 0x0E4 */
    s32 xe8_;                       /* 0x0E8 */
    s32 mMotion;                    /* 0x0EC */
    s32 mMode;                      /* 0x0F0  1: hurt or dead (the others can hear it: a guess) */
    s32 xf4_;                       /* 0x0F4 */
    s32 mState;                     /* 0x0F8  what it does: 0, 1 it sits or walks, 2 to 5 it flies, 27 and more it is hurt or gone (guesses) */
    s32 mTime;                      /* 0x0FC  frames in mState */
    s32 mNextState;                 /* 0x100  -1: none, */
    s32 mNextWait;                  /* 0x104  after so many frames */
    s32 mTurnDown;                  /* 0x108  frames */
    PosePlay mPlayer;               /* 0x10C */
    Angles x154_;                   /* 0x154 */
    u8 x15c_;                       /* 0x15C */
    u8 mIsWet;                      /* 0x15D  1: it has fallen into the water */
    u8 mHasLeft;                    /* 0x15E  it has been away from the last of mPoints */
    u8 x15f_;
    Vec4 mPosition;                 /* 0x160 */
    Vec4 mStep;                     /* 0x170  how far it went in the last frame */
    Vec4 mMotionStep;               /* 0x180  the motion's, seen from the gull (a guess) */
    f32 mGround;                    /* 0x190  what the motion's height is added to */
    Vec4 mSway;                     /* 0x194  only x is used */
    Angles mRotation;               /* 0x1A4 */
    Angles mTurn;                   /* 0x1AC  where mRotation goes, */
    Matrix mMatrix;                 /* 0x1B4  made from mPosition and mRotation */
    s32 mTurnFrames;                /* 0x1F4  in so many frames */
    s32 x1f8_;                      /* 0x1F8 */
    f32 mSpeed;                     /* 0x1FC  1: GullFlock.mSpeed */
    Vec4 mMin, mMax;                /* 0x200  the box it stays in */
    s16 mPoint;                     /* 0x220  which of mPoints it flies to */
    s16 x222_;
    s32 mCurveTime, mCurveFrames;   /* 0x224 */
    Vec4 mFrom, mTo;                /* 0x22C  the ends of its way, */
    Vec4 mFromStep, mToStep;        /* 0x24C  and the speeds there, for CurvePoint */
    Vec4 mNext;                     /* 0x26C  mPosition becomes this */
    Vec4 mPoints[16];               /* 0x27C  in its box, in a mixed order */
    s32 mStartY;                    /* 0x37C */
    s32 mStateEnd;                  /* 0x380  mTime when the state ends, -1: it stays */
    s32 mDistance;                  /* 0x384 */
    s32 mStartYaw;                  /* 0x388 */
    Vec4 mGoal;                     /* 0x38C */
    Vec4 mGoalStep;                 /* 0x39C  the direction it comes from */
    s32 mPart;                      /* 0x3AC  a bone of the one it sits on, */
    Vec4 mOnPart;                   /* 0x3B0  and where on it */
    Vec4 mFall;                     /* 0x3C0  how fast; y down */
    Vec4 mBeforeGoal;               /* 0x3D0 */
    u16 mIsNear;                    /* 0x3E0  flies straight at mVictim, no longer from zone to zone */
    u16 mWakesAt;                   /* 0x3E2  mTime */
    u16 mDropWait;                  /* 0x3E4  frames until it can let something fall again */
    u16 x3e6_;
    u32 mVictimName;                /* 0x3E8  order 0x22 is for those with this number; 0 at first */
    Control* mVictim;               /* 0x3EC  whom it goes for or sits on */
    Target* mVictimTarget;          /* 0x3F0 */
    s32 mMap;                       /* 0x3F4 */
    s32 mGrounds;                   /* 0x3F8 */
    Message* mMessages;             /* 0x3FC */
    u32 mName;                      /* 0x400 */
    u8 x404_[0xC];
    Target mTarget;                 /* 0x410 */
    Vec4 mHitWay;                   /* 0x4D0  of what hit it */
    s16 mLife;                      /* 0x4E0 */
    s16 x4e2_, mSoundWait, mCryWait;        /* 0x4E2 */
    GullMove mMove;                 /* 0x4E8 */
    GullTest mChooseMove;           /* 0x4EC */
    GullTest mTakeHits;             /* 0x4F0 */
    struct Gull* mPrevGull;         /* 0x4F4 */
    struct Gull* mNextGull;         /* 0x4F8 */
    struct GullFlock* mFlock;       /* 0x4FC */
    GullFunc mFrame;                /* 0x500 */
    GullFunc mEnd;                  /* 0x504 */
    u8 x508_[8];
} Gull;
CHECK_SIZEOF(Gull, 0x510);
CHECK_OFFSETOF(Gull, mMatrix, 0x1B4);
CHECK_OFFSETOF(Gull, mGoal, 0x38C);
CHECK_OFFSETOF(Gull, mTarget, 0x410);
CHECK_OFFSETOF(Gull, mFrame, 0x500);

enum {                              /* GullFlock.mFlags */
    kGullsHearLittle = 1,           /* a noise at mNoise, by its strength */
    kGullsHearNoise = 2,
    kGullsHearLoud = 4,
    kGullsHearGull = 0x10,          /* one of them, at mGullPlace */
    kGullsState9 = 0x100,           /* one of them is in that state */
    kGullsState10 = 0x200,
    kGullsAtSnake = 0x400,          /* in state 17 to 19: mGathered of them */
    kGullsBoxSeen = 0x1000,         /* a guess, as the next: Snake's box is there to sit on, */
    kGullsLeave = 0x2000            /* and they leave him */
};

typedef struct GullFlock {
    Actor mActor;                   /* 0x000 */
    s32 mName;                      /* 0x030 */
    s32 mMap;                       /* 0x034 */
    s32 x38_;
    s32 x3c_;                       /* 0x03C  option q */
    s32 mFar;                       /* 0x040  option x */
    s32 mModels[4];                 /* 0x044  option d: for mBody (0: 0x2136B1), one that isn't used, mBody2 and mBody3 */
    s32 mHasSeed;                   /* 0x054  1: its random numbers are its own, begun by option s */
    s32 mSeed;                      /* 0x058 */
    s32 mKind;                      /* 0x05C  option b: how they take noises */
    u8 x60_[8];
    s32 mFlagsBefore;               /* 0x068  of the last frame */
    s32 mFlags;                     /* 0x06C */
    s32 mFlags2;                    /* 0x070  0x10: Snake can't startle them (a guess) */
    Vec4 mNoise;                    /* 0x074 */
    Vec4 mGullPlace;                /* 0x084 */
    Vec4 mSnakeMiddle;              /* 0x094  between two of his parts */
    f32 mSpeed;                     /* 0x0A4  option z */
    s32 mReach;                     /* 0x0A8  800, set by order 0x1E */
    s32 mFallSpeed;                 /* 0x0AC  option g, set by order 0x19 */
    s32 mWaterY;                    /* 0x0B0  option e; those that fall that low are gone */
    s32 mScript;                    /* 0x0B4  option w: told what happens to them */
    Message* mMessages;             /* 0x0B8 */
    s32 mMessageCount;              /* 0x0BC */
    u8 mOrdersTaken[kGullOrders];   /* 0x0C0  for each message: by how many (a guess), */
    u8 mOrdersGiven[kGullOrders];   /* 0x0E4  and to how many */
    u8 x108_[8];
    Target mAttack;                 /* 0x110 */
    TargetDamage mAttackDamage;     /* 0x1D0 */
    Target mAttack2;                /* 0x1F0 */
    TargetDamage mAttack2Damage;    /* 0x2B0 */
    Control mControl;               /* 0x2D0  goes with the first gull */
    u8 x3b0_[0xB0];
    s16 mMade, mCount;              /* 0x460 */
    s32 mCries[4];                  /* 0x464  which sound next, 0 to 3 */
    MotionPoses mPoses;             /* 0x474 */
    s16 mSnakeStill;                /* 0x4A4  frames that Snake has been in his box or the like, up to 360 */
    s16 mGathered;                  /* 0x4A6  how many are around him (a guess) */
    s16 x4a8_;
    s16 mPecks;                     /* 0x4AA  a guess: from 20 on he is hurt */
    s32 mDropBox;                   /* 0x4AC  option c, a named box: gulls there let something fall */
    s32 mDropWait;                  /* 0x4B0 */
    s32 mDropWait2;                 /* 0x4B4  the same over Snake */
    struct Gull* mAttackers[4];     /* 0x4B8 */
    struct Gull* mCallers[4];       /* 0x4C8 */
    struct Gull* mPeckers[20];      /* 0x4D8  a guess */
    struct Gull* mFirst;            /* 0x528 */
    struct Gull* mLast;             /* 0x52C */
} GullFlock;
CHECK_SIZEOF(GullFlock, 0x530);
CHECK_OFFSETOF(GullFlock, mControl, 0x2D0);
CHECK_OFFSETOF(GullFlock, mPoses, 0x474);
CHECK_OFFSETOF(GullFlock, mPeckers, 0x4D8);

extern GullFlock* lbl_805816F0;                                             /* the stage's flock, or NULL */
extern s32 (*lbl_80580970)(Vec4* at, s32 range);                            /* GullsNear while there is a flock */

/* 7F3635F0-7F368D70 */
void GullSetTakeHits(Gull* gull, GullTest fn);  /* 7F3635F0  sets mTakeHits */
s32 GullFlockAddAttacker(GullFlock* flock, Gull* gull);  /* 7F3636A4  puts it into mAttackers; 0: there is no room */
void GullCountWaits(Gull* gull);  /* 7F363874 */
void GullFindSounds(Gull* gull);  /* 7F3638B4 */
s32 GullFindVictim(Gull* gull, u32 name);  /* 7F364228  sets mVictim and its name; 0: it isn't there */
s32 GullYawAlongWall(Gull* gull);  /* 7F3671F0  a yaw along the wall beside it */
f32 GullMotionPart(Gull* gull);  /* 7F3675A4  how much of the motion is over, 0 to 1 */
s32 PosePlayerIsDone(PosePlay* player, s32 unused);  /* 7F36763C  1: the motion's last frame */
void GullSetMove(Gull* gull, GullMove move);  /* 7F367A14  sets mMove, mMoveTime */
s32 GullSound(Gull* gull, s32 sound, Vec4* at, s32 kind);  /* 7F3635F8  one of the gulls' sounds; the gull isn't used */
s32 GullCry(Gull* gull, s32 sound, s32 kind);  /* 7F363634  from its head */
void GullFlockForgetCallers(GullFlock* flock);  /* 7F363660  forgets mAttackers and mCallers */
s32 GullFlockAddCaller(GullFlock* flock, Gull* gull);  /* 7F3636F0  puts it into mCallers; 0: there is no room */
void GullStartWaits(Gull* gull);  /* 7F36373C  its first waits */
s32 GullRandomBetween(GullFlock* flock, s32 low, s32 high);  /* 7F3637DC  a random number, both can come */
void GullFlockHurtSnake(GullFlock* flock);  /* 7F363A94  Snake is hurt */
void GullSetNextState(Gull* gull, s32 state, s32 time);  /* 7F363E00  sets mNextState */
s32 GullRandom(GullFlock* flock, s32 count);  /* 7F363E0C  random, 0 to count - 1 */
void GullSetState(Gull* gull, s32 state);  /* 7F363EE4  sets mState */
struct AimTarget* AimTargetFindNamed(u32 name);  /* 7F3641A0  the one whose control has that name, or NULL */
void GullReadMessages(Gull* gull);  /* 7F366F84  its messages and orders */
void GullHitFunc(Target* attack, Target* target, void* data);  /* 7F367360  mTarget's function */
void GullPlay(Gull* gull, s32 layer, s32 motion);  /* 7F367718  begins a motion; layer: always 0 */
/* GullMoves */
void fn_7F36777C(Gull* gull, s32 time);
void GullStand(Gull* gull, s32 time);  /* 7F3677F0 */
void GullWalk(Gull* gull, s32 time);  /* 7F367A24 */
void GullFly(Gull* gull, s32 time);  /* 7F367CD4 */
void fn_7F368290(Gull* gull, s32 time);
void fn_7F36831C(Gull* gull, s32 time);
void fn_7F3683EC(Gull* gull, s32 time);
void fn_7F3685CC(Gull* gull, s32 time);
void fn_7F368688(Gull* gull, s32 time);
void fn_7F368788(Gull* gull, s32 time);
void fn_7F368844(Gull* gull, s32 time);
void fn_7F3688E8(Gull* gull, s32 time);
void fn_7F368A08(Gull* gull, s32 time);
void fn_7F368B1C(Gull* gull, s32 time);
void fn_7F368BA8(Gull* gull, s32 time);
void fn_7F368C70(Gull* gull, s32 time);
void fn_7F368D70(Gull* gull, s32 time);
void fn_7F368E1C(Gull* gull, s32 time);

/* 7F368E1C-7F36E3B0: Game/GullStates.c */
void GullBeginKind(Gull* gull, s32 kind);                                   /* 7F369120  its first move */
s32 GullTakeHits(Gull* gull);                                               /* 7F3691DC  mTakeHits of one that is well */
void GullRunMove(Gull* gull);                                               /* 7F369C44 */
void GullStartFlying(Gull* gull);                                           /* 7F369E44  makes mPoints and the first way */
void GullMakePoints(Gull* gull, Vec4* min, Vec4* max);                      /* 7F36B030 */
void GullThink(Gull* gull);                                                 /* 7F36E0BC  its state */
void GullSetFirstState(Gull* gull, s32 kind);                               /* 7F36E108 */
void GullPrepare(Gull* gull);                                               /* 7F36E1DC */
void GullFinish(Gull* gull);                                                /* 7F36E298 */
void GullShowPlain(Gull* gull, s32 body);                                   /* 7F36E2E0  mBody2 (1) or mBody3 (2) if it is far away */
void GullMoveOn(Gull* gull);                                                /* 7F36E3B0  to mNext */

/* Game/Gull.c */
void GullShowMarks(Gull* gull, s32 kind);                                   /* 7F36EC38  1: stars, others: Zs */
void GullEndMarks(Gull* gull);                                              /* 7F36ECF4 */
void* NewGull(s32 name, s32 map, Vec4* place, s32 yaw, s32 motion, s32 kind, GullFlock* flock, s32 number, Vec4* min, Vec4* max);    /* 7F36EF6C */

/* Game/GullOrders.c */
void GullFlockSense(GullFlock* flock);                                      /* 7F36F05C  noises, Snake, and what the gulls do */
void GullFlockStartle(GullFlock* flock);                                    /* 7F36F728 */
void GullFlockTell(GullFlock* flock, s32 what);                             /* 7F36F7BC  calls mScript */
void GullFlockAdd(GullFlock* flock, Gull* gull);                            /* 7F36F804 */
void GullFlockRemove(GullFlock* flock, Gull* gull);                         /* 7F36F848 */
s32 GullsNear(Vec4* at, s32 range);                                         /* 7F36F8B4  1: there is one */
s32 GullsGoTo(Vec4* at, f32 x, f32 y, f32 z);                               /* 7F36F9B8  1: one of them flies to a place that near, or has it as its goal */
void GullFlockReadOrders(GullFlock* flock);                                 /* 7F371F6C */

void* NewGullFlock(s32 name, s32 map);                                      /* 7F373C48  Game/GullFlock.c, in gAllActors */

#endif
