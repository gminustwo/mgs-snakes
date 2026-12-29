#ifndef GAME_WALKER_H
#define GAME_WALKER_H

#include "Engine/Actor.h"
#include "Game/Body.h"
#include "Game/Control.h"
#include "Game/Radar.h"

/* A figure that a stage's script makes for scenes: Meryl, Otacon or others. It walks from point to point (from the script or a map's patrols),
 * and at each does what the point says: waits, plays a motion, speaks, or calls a function of the script. Nothing can hurt it.
 *   Game/Walker.c       the actor
 *   Game/WalkerThink.c  what to do next: mOrders, mGoalYaw
 *   Game/WalkerRun.c    doing it: motions and their sounds */

struct Walker;
typedef void (*WalkerFunc)(struct Walker* self, s32 time);

enum { kWalkerPoints = 32, kWalkerLines = 8, kWalkerScripts = 8, kWalkerSounds = 4, kWalkerMotions = 12, kWalkerCounts = 16 };

enum {                              /* Walker.mFlags: what WalkerEnd has to end */
    kWalkerHasControl = 1,
    kWalkerHasBody = 2,
    kWalkerHasX9e8 = 4,             /* the next two are never set here */
    kWalkerHasThing = 8,
    kWalkerHasX474 = 0x10,
    kWalkerRaisesDust = 0x20        /* a guess: fn_7F1F5448, as behind the tank's tracks */
};

enum {                              /* what a point says to do: its command & 31, or the bits made from that (Walker.mAction) */
    kWalkerActions = 0x1FFF,        /* Walker.mOrders: a motion for each bit */
    kCommandWalk = 15,              /* nothing: on to the next one */
    kCommandLine = 16,              /* 16 to 25: speaks */
    kCommandLineLast = 25,
    kCommandRun = 29,               /* runs from here on, or no longer */
    kCommandScript = 30,
    kCommandEnd = 31                /* it goes */
};

enum {                              /* Walker.mWait: frames, or one of these */
    kWaitForMotion = 31000,
    kWaitForVoice = 32000,          /* or until the stage's counter (LipSyncEventCount) is far enough */
    kWaitForMessage = 32001
};

enum { kWalkerStands = 0, kWalkerWalks = 1, kWalkerActs = 2, kWalkerIsStuck = 3, kWalkerGivesUp = 4 };     /* Walker.mState; the last two are guesses */

/* A sound that belongs to a frame of a motion */
typedef struct WalkerSound {
    s16 mFrame;                     /* 0x0 */
    s16 mSound;                     /* 0x2 */
    s16 mKind;                      /* 0x4  for SoundPlayAt */
    s16 mDust;                      /* 0x6  a guess: which foot, 0: none */
} WalkerSound;

typedef struct WalkerSounds {
    s32 mCount;                     /* 0x00 */
    WalkerSound mSounds[kWalkerSounds];     /* 0x04 */
} WalkerSounds;
CHECK_SIZEOF(WalkerSounds, 0x24);

typedef struct Walker {
    Actor mActor;                   /* 0x000 */
    Control mControl;               /* 0x030 */
    u8 x110_[0xB0];
    Body mBody;                     /* 0x1C0 */
    u8 x1ec_[0x1D8];
    Lighting mLight;                /* 0x3C4 */
    u8 x444_[4];
    Body mThing;                    /* 0x448  what it has in its hand (a guess) */
    void* x474_;                    /* 0x474  an actor */
    u8 x478_[0xCC];
    s32 mFall;                      /* 0x544  how fast */
    u8 x548_[0xA];
    s16 mRoute;                     /* 0x552  which of mRoutes */
    u8 x554_[4];
    s8 mRoutes[4];                  /* 0x558  the map's patrols */
    s32 mPointCount;                /* 0x55C */
    Vec4 mPoints[kWalkerPoints];    /* 0x560  w: what to do there: command | direction << 8 | wait (or a number) << 10 */
    s32 mPoint;                     /* 0x760 */
    Vec4 x764_;                     /* 0x764  where it started */
    Vec4 mGoal;                     /* 0x774 */
    s32 x784_;                      /* 0x784  the place (Game/Ground.h) and map of x764_ */
    s32 x788_;                      /* 0x788 */
    s32 x78c_;
    s32 mGoalPlace;                 /* 0x790 */
    s32 mGoalMap;                   /* 0x794 */
    u8 x798_[8];
    s32 x7a0_;                      /* 0x7A0 */
    Vec4 x7a4_;                     /* 0x7A4 */
    WalkerFunc mUpdate;             /* 0x7B4 */
    s32 x7b8_;
    s32 mTime;                      /* 0x7BC  of mUpdate */
    s32 x7c0_;
    s32 mMotion;                    /* 0x7C4  0: stands, 1: walks */
    s32 mHasEnded;                  /* 0x7C8  the motion */
    s32 mOrders;                    /* 0x7CC  kWalkerActions */
    s32 x7d0_;
    u32 mAction;                    /* 0x7D4 */
    s16 mWait;                      /* 0x7D8 */
    s16 mGoalYaw;                   /* 0x7DA  -1: stands still */
    s16 x7dc_;
    s16 mNumber;                    /* 0x7DE  what mWait is about: a message's second word, or 1 + an index of mCounts */
    s32 x7e0_;                      /* 0x7E0  not 0: doesn't think */
    s32 x7e4_;                      /* 0x7E4 */
    s32 mState;                     /* 0x7E8 */
    s32 mStateTime;                 /* 0x7EC */
    s32 mFrames;                    /* 0x7F0 */
    u8 x7f4_[0xC];
    u16 mWaits[8];                  /* 0x800  the script's "f" */
    u16 mYaws[4];                   /* 0x810  "v" */
    WalkerSounds mSounds[kWalkerMotions];   /* 0x818  "x" */
    s32 x9c8_;                      /* 0x9C8  "b" */
    s16 mIsRunning;                 /* 0x9CC */
    s16 mRunMotion;                 /* 0x9CE  "i"; its motion is one more. -1: none */
    s32 mDust;                      /* 0x9D0 */
    s16 mHasSounds;                 /* 0x9D4 */
    s16 x9d6_;
    void* mDustActor;               /* 0x9D8 */
    s32 mSnakeYaw;                  /* 0x9DC */
    s32 mSnakeDistance;             /* 0x9E0 */
    s32 x9e4_;
    void* x9e8_;                    /* 0x9E8  an actor */
    s32 mVoices[kWalkerLines];      /* 0x9EC  "t" */
    s32 xa0c_;                      /* 0xA0C */
    s16 mBreathPart;                /* 0xA10  "k"; this and the next are for a function that is empty here */
    s16 mBreathTime;                /* 0xA12  "h" */
    s32 xa14_;                      /* 0xA14 */
    s32 xa18_;                      /* 0xA18 */
    s32 mTexts[kWalkerLines];       /* 0xA1C  "s" */
    s32 mVoice;                     /* 0xA3C  the one that plays */
    s8 mCounts[kWalkerCounts];      /* 0xA40  "n" */
    s32 mFlags;                     /* 0xA50 */
    s32 mEndScript;                 /* 0xA54  "e": a function of the script, -1: none */
    s32 mScripts[kWalkerScripts];   /* 0xA58  "a" */
    s16 xa78_;                      /* 0xA78  "z" */
    s16 mFastMotion;                /* 0xA7A  "u": this one plays twice as fast. -1: none */
    void* mGear;                    /* 0xA7C  "q" */
    RadarMark mMark;                /* 0xA80 */
    s32 xaa4_;                      /* 0xAA4  "S" */
    void* mWounds;                  /* 0xAA8  "B": fn_7F2D8CF0 */
    u8 xaac_[4];
} Walker;
CHECK_SIZEOF(Walker, 0xAB0);
CHECK_OFFSETOF(Walker, mThing, 0x448);
CHECK_OFFSETOF(Walker, mFall, 0x544);
CHECK_OFFSETOF(Walker, mPoints, 0x560);
CHECK_OFFSETOF(Walker, mUpdate, 0x7B4);
CHECK_OFFSETOF(Walker, mAction, 0x7D4);
CHECK_OFFSETOF(Walker, mWaits, 0x800);
CHECK_OFFSETOF(Walker, x9c8_, 0x9C8);
CHECK_OFFSETOF(Walker, mVoices, 0x9EC);
CHECK_OFFSETOF(Walker, mFlags, 0xA50);
CHECK_OFFSETOF(Walker, mMark, 0xA80);

/* Walker.c */
void* NewWalker(s32 name, s32 map);         /* 7F0E2F90 */
void* WalkerGear(Body* body, s32 who);      /* 7F0E2BF0  0: Meryl's, else nothing. Also called at 7F37FDE4 */

/* WalkerThink.c */
void WalkerThink(Walker* self);             /* 7F0E3CF4 */

/* WalkerRun.c */
void WalkerStartActing(Walker* self);       /* 7F0E1698 */
void WalkerFrame(Walker* self);             /* 7F0E1730 */

#endif
