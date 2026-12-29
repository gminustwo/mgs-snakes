#ifndef GAME_MERYL_H
#define GAME_MERYL_H

#include "Engine/Actor.h"
#include "Game/Body.h"
#include "Game/Control.h"
#include "Game/FigureTargets.h"
#include "Game/LifeBar.h"
#include "Game/Radar.h"
#include "Game/Target.h"
#include "Game/WatcherPocket.h"
#include "Game/ZoneDoor.h"

/* Meryl as an actor who fights or follows Snake. MerylMoves.c moves her (it carries out mCommand), MerylThink.c decides
 * what she does, MerylActor.c makes her. */

struct Meryl;
struct AllyHolder;                  /* Game/MerylAlly.h */

enum {
    kMerylVoices = 25,
    kMerylPatrolPoints = 32
};

/* Which voices are used for what. The meanings are guesses from when they are started. */
enum {
    kVoiceHeld = 0,
    kVoiceAtPlace1 = 4,             /* Snake stands at one of three places in the room */
    kVoiceAtPlace2 = 5,
    kVoiceReady = 6,
    kVoiceStared = 7,               /* five, one after the other, when Snake stares at her */
    kVoiceBehind = 12,              /* when she knocks somebody down who is on the floor */
    kVoiceAngry = 13,               /* two in turn */
    kVoiceImpatient = 18
};

/* mCommand: what MerylThink.c wants. The others are only known by their numbers. */
enum {
    kMerylStrikes = 0x4000,         /* together with the hold, see gMerylHold */
    kMerylWaits = 0x10000,
    kMerylListens = 0x20000,        /* while the voice for a stare plays */
    kMerylStrike1 = 0x400000,       /* by how Snake is: standing, */
    kMerylStrike2 = 0x800000,       /* in one of the states 0x30, */
    kMerylStrike3 = 0x1000000,      /* 0x4000 */
    kMerylStands = 0x2000000,
    kMerylAims = 0x4000000,
    kMerylIdles = 0x20000000,
    kMerylScene = 0x40000000
};

/* mEvent, for one frame: what happened to her in the last one. */
enum {
    kMerylWasHit = 1,
    kMerylRecovered = 2,            /* the reaction to it is over */
    kMerylStruck = 3                /* her own blow is over */
};

/* Who and what she watches, from the options of the script's command. */
typedef struct MerylWatch {
    s8 x0_;                         /* 0x00 */
    s8 mB;                          /* 0x01  the options b */
    s8 mA;                          /* 0x02  and a */
    s8 mRoute;                      /* 0x03  which of mRoutes */
    u8 mZones[4];                   /* 0x04  the option n */
    s8 mRoutes[4];                  /* 0x08  the option r: patrols of the map */
    s16 mLife;                      /* 0x0C  the option l */
    s16 mMaxLife;                   /* 0x0E */
    s16 mStamina;                   /* 0x10  the option f */
    s8 x12_;
    s8 mWantedRoute;                /* 0x13  a message changes it */
} MerylWatch;
CHECK_SIZEOF(MerylWatch, 0x14);

typedef struct MerylMotion {
    s32 mAction;                    /* 0x00 */
    s16 mFall;                      /* 0x04  up, millimeters per frame */
    u8 x06_[0xE];
    s32 x14_;                       /* 0x14  1 when she falls asleep or stunned */
    s16 mNumber;                    /* 0x18  the motion she plays */
    s16 mRadius;                    /* 0x1A  a guess */
    s16 x1c_;
    u8 x1e_[2];
    void (*mFunc)(struct Meryl* self, s32 time);        /* 0x20  how she moves now */
    void (*mFunc2)(struct Meryl* self, s32 time);       /* 0x24  something on top of it */
    s32 mTime;                      /* 0x28 */
    s32 mTime2;                     /* 0x2C */
} MerylMotion;
CHECK_SIZEOF(MerylMotion, 0x30);

/* Who has hold of her. fn_7F0B1A5C gets it as a Vec4*. */
typedef struct MerylHeld {
    s32 x0_;
    s32 x4_;
    struct AllyHolder* mHolder;     /* 0x8  or NULL */
    s32 mFlags;                     /* 0xC  kHeldEnds ... (Game/MerylAlly.h) */
} MerylHeld;
CHECK_SIZEOF(MerylHeld, 0x10);

typedef struct Meryl {
    Actor mActor;                   /* 0x0000 */
    Control mControl;               /* 0x0030 */
    u8 x110_[0xB0];                 /* 0x0110  goes with the control: the walls it touches (a guess) */
    Body mBody;                     /* 0x01C0 */
    u8 x1ec_[4];
    ZoneUser mZoneUser;             /* 0x01F0 */
    u8 x204_[0x28];
    Angles mWaist;                  /* 0x022C  x, y: turned to Snake while she waits (a guess) */
    u8 x234_[0x50];
    Body mWeapon;                   /* 0x0284 */
    Lighting mLighting;             /* 0x02B0 */
    MerylMotion mMotion;            /* 0x0330 */
    Target mTargets[kFigureTargets];        /* 0x0360 */
    Target xd20_[2];                /* 0x0D20  the second is her blow */
    Target mTouch;                  /* 0x0EA0 */
    TargetDamage mDamage;           /* 0x0F60  with her life */
    TargetDamage mBlowDamage;       /* 0x0F80 */
    AimTarget mAim;                 /* 0x0FA0 */
    MerylHeld mHeld;                /* 0x0FC0 */
    RadarMark mMark;                /* 0x0FD0 */
    s32 mReaction;                  /* 0x0FF4  how she was hit (a guess) */
    s32 mLies;                      /* 0x0FF8  how she lies: 0, 1, 2 */
    s32 mStamina;                   /* 0x0FFC  100 at first; darts take 25 */
    s32 mStrength;                  /* 0x1000  the same for blows; 0 of either makes her helpless */
    u16 x1004_;                     /* 0x1004  counts what hit her */
    s32 x1008_;                     /* 0x1008  frames that she has been held */
    s32 x100c_;
    u64 x1010_;                     /* 0x1010  what hit her, the kinds of Target.mKind; cleared every frame as the next */
    s32 mHitTarget;                 /* 0x1018  number of the target that was hit */
    s32 mLookBone;                  /* 0x101C  these three: for fn_7F0DD028, only in the later scene */
    s32 mLook;                      /* 0x1020 */
    Vec4 mLookOffset;               /* 0x1024 */
    s32 mVoice;                     /* 0x1034  what she says, 0: nothing */
    u8 x1038_[8];
    LifeBar mLifeBar;               /* 0x1040 */
    s32 mFlags;                     /* 0x10A8  4: she has turned the controller off, 0x20: she can be hit, 0x40: for one frame, sets a flag of the control */
    s32 mHits;                      /* 0x10AC  bits for mMarks */
    void* mMarks;                   /* 0x10B0  an actor (7F22DD68) */
    s32 mShakeFlags;                /* 0x10B4  1, 2, 4: how strong; 8: only the part that was hit */
    void* mShake;                   /* 0x10B8  what shakes at her when she is hit (7F2D2410, a guess) */
    void* x10bc_;                   /* 0x10BC */
    Vec4 mHitAt;                    /* 0x10C0 */
    s32 mPatrolCount;               /* 0x10D0 */
    Vec4 mPatrol[kMerylPatrolPoints];       /* 0x10D4  w: where to look there */
    void (*mAct[1])(struct Meryl* self);    /* 0x12D4  turns mCommand into motions */
    s16 mPhase;                     /* 0x12D8  what she does: a phase of the fight, */
    s16 mMode;                      /* 0x12DA  a mode in it */
    s16 mStep;                      /* 0x12DC  and its step */
    s32 mStepTime;                  /* 0x12E0  frames */
    s32 mPatrolAt;                  /* 0x12E4 */
    s32 mCommand;                   /* 0x12E8  bits, for one frame */
    s32 mSpeed;                     /* 0x12EC  1: walks, 2: runs */
    u8 x12f0_[4];
    s16 x12f4_;
    s16 mWantedYaw;                 /* 0x12F6  -1: she doesn't move */
    s16 x12f8_;
    u8 x12fa_[6];
    s32 x1300_;                     /* 0x1300  these two are cleared every frame */
    s32 x1304_;
    s32 x1308_;
    s32 x130c_;
    s32 x1310_;
    MerylWatch mWatch;              /* 0x1314 */
    u8 x1328_[4];
    s16 mFacing;                    /* 0x132C  where she looks */
    s16 mViewAngle;                 /* 0x132E */
    s16 mViewLength;                /* 0x1330 */
    s16 mSees;                      /* 0x1332  2: sees Snake, 1: nearly (a guess) */
    s32 x1334_;
    s8 x1338_[8];                   /* 0x1338  [6]: bits, for one frame; [7]: those it may have */
    s32 mMotionState;               /* 0x1340  1: she can do something else, 8: her blow goes on (a guess) */
    Vec4 mStart;                    /* 0x1344 */
    Vec4 mTarget;                   /* 0x1354  where she goes */
    s32 mStartPlace;                /* 0x1364 */
    s32 mStartMap;                  /* 0x1368 */
    s32 mGoal;                      /* 0x136C  the place the way was made for, -1: none */
    s32 mTargetPlace;               /* 0x1370 */
    s32 mTargetMap;                 /* 0x1374 */
    s32 mHere;                      /* 0x1378 */
    s32 mNext;                      /* 0x137C  the first place on the way */
    u8 x1380_[8];
    Vec4 mNextPoint;                /* 0x1388 */
    u8 x1398_[8];
    s32 mSnakeDistance;             /* 0x13A0 */
    s32 mSnakeYaw;                  /* 0x13A4  the way to him */
    s32 mSnakePlace;                /* 0x13A8  where he was last on the ground */
    Vec4 mSnakeAt;                  /* 0x13AC */
    s32 mSnakeMap;                  /* 0x13BC */
    Vec4 mStaggerAt;                /* 0x13C0  where Snake was when she staggered */
    s16 mScene;                     /* 0x13D0  the option s; 0: MerylThinkFirst, else MerylThinkLater */
    s16 mFromPatrol;                /* 0x13D2  the option c: begins at the second point of her patrol */
    s32 x13d4_;
    s32 x13d8_;
    s32 mTexts[kMerylVoices];       /* 0x13DC  the option v: a subtitle for each voice */
    s32 mVoices[kMerylVoices];      /* 0x1440  the option t */
    s32 mPhaseTime;                 /* 0x14A4  frames */
    s16 mEvent;                     /* 0x14A8 */
    s16 mStared;                    /* 0x14AA  how long Snake has looked at her in first person, */
    s16 mStaredOther;               /* 0x14AC  and with his status bit 0x800 */
    s16 mStareVoice;                /* 0x14AE  which one is next */
    s16 mAnger;                     /* 0x14B0  0 to 14: grows when she is stared at, falls when she strikes */
    s32 mPlaceTimes[3];             /* 0x14B4  frames until she says something again about each place */
    s32 mScripts[6];                /* 0x14C0  the option a: functions for the phases of the fight */
    s16 mSafeTime;                  /* 0x14D8  frames in which nothing hurts her */
    s16 mLifeBarTime;               /* 0x14DA */
    s32 mAwayTime;                  /* 0x14DC  frames since Snake went out of her room (a guess) */
    s32 mOptionM;                   /* 0x14E0 */
    s32 mOptionE;                   /* 0x14E4 */
    s32 mOptionZ;                   /* 0x14E8 */
    void* mSwing[2];                /* 0x14EC  parts that swing after the others (7F306788) */
    void* mGear;                    /* 0x14F4  MerylGear's actor */
    TagPocket mTag;                  /* 0x14F8 */
    u8 x1524_[0xC];
} Meryl;
CHECK_OFFSETOF(Meryl, mWeapon, 0x284);
CHECK_OFFSETOF(Meryl, mTargets, 0x360);
CHECK_OFFSETOF(Meryl, mTouch, 0xEA0);
CHECK_OFFSETOF(Meryl, mMark, 0xFD0);
CHECK_OFFSETOF(Meryl, mFlags, 0x10A8);
CHECK_OFFSETOF(Meryl, mAct, 0x12D4);
CHECK_OFFSETOF(Meryl, mWatch, 0x1314);
CHECK_OFFSETOF(Meryl, mTarget, 0x1354);
CHECK_OFFSETOF(Meryl, mScene, 0x13D0);
CHECK_OFFSETOF(Meryl, mPhaseTime, 0x14A4);
CHECK_OFFSETOF(Meryl, mTag, 0x14F8);
CHECK_SIZEOF(Meryl, 0x1530);

extern s32 gMerylLife;              /* 80585DC0  also Snake's code sets these two (7F07ADAC) */
extern s32 gMerylStamina;           /* 80585DC4 */
extern Meryl* gMeryl;               /* 80585DC8  NULL: she isn't there */

/* While she strikes, she and Snake's moves (7F43DE4C ...) tell each other how far they are:
   1: Snake was caught, 2, 4: what came of it, 8: she strikes. */
extern s32 gMerylHold;              /* 80585DD0 */
extern Vec4 gMerylPosition;         /* 80585DD4 */
void MerylHoldReset(void);          /* 7F3A7B50 */
void fn_7F3A7B90(void);             /* empty */

/* MerylActor.c */
void* NewMeryl(s32 name, s32 script);       /* 7F3A7A90  the script's command 0x199217 */
Meryl* MerylGet(void);                      /* 7F3A623C */
void MerylTargetsOn(Meryl* self);           /* 7F3A624C  she can be hit and touched */
void MerylTargetsOff(Meryl* self);          /* 7F3A628C */
void MerylTargetsTouchOnly(Meryl* self);    /* 7F3A6330  hits do nothing, the targets are still there (a guess) */
void MerylTouchOn(Meryl* self);             /* 7F3A6394 */
void MerylTouchOff(Meryl* self);            /* 7F3A643C */

/* MerylThink.c: every frame, one of the two by mScene */
void MerylThinkLater(Meryl* self);          /* 7F3A3DE0 */
void MerylThinkFirst(Meryl* self);          /* 7F3A6184 */

/* MerylMoves.c */
s32 MerylHowSheLies(void);                  /* 7F39F7B4 */
s32 MerylSetAct(Meryl* self, s32 which);    /* 7F3A15B8  sets mAct if there is none; 0: there was */
void MerylHitFunc(Target* attack, Target* target, void* data);      /* 7F3A20A8  a part of her was hit */
void MerylFrame(Meryl* self);               /* 7F3A25B8  her frame: what she sees, thinks and does */

void fn_7F0DD028(Body* body, s32* isDue, Vec4* offset, s32* part);      /* Game/FigureHelpers.c */

#endif
