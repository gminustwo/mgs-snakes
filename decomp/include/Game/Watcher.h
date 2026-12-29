#ifndef GAME_WATCHER_H
#define GAME_WATCHER_H

#include "Engine/Actor.h"
#include "Engine/Light.h"
#include "Game/AimTarget.h"
#include "Game/Body.h"
#include "Game/Control.h"
#include "Game/Radar.h"
#include "Game/Target.h"
#include "Game/WatcherPocket.h"
#include "Game/WeaponAction.h"
#include "Game/ZoneDoor.h"

/* The usual guard of the stages, in the parts that his actors have in common: WatcherActs is what he does and what can be done to him,
 * WatcherWork what he knows and wants. Near to Game/Guard.h, which seems to be an earlier copy of the same. Two kinds of actor have both
 * (7F1550xx and 7F3891xx). His files lie from 7F12155C on. Most names here are guesses. */

struct WatcherActs;
struct WatcherWork;
struct StormMember;
struct StormSquad;
typedef void (*WatcherFunc)(struct WatcherActs* acts, s32 time);
typedef s32 (*WatcherCheckFunc)(struct WatcherActs* acts);

/* A point and where it lies. */
typedef struct WatcherPoint {
    Vec4 mAt;                       /* 0x00 */
    s16 x10_;                       /* 0x10  the direction to it */
    s16 x12_;                       /* 0x12  the direction to look in when he is there */
    s32 x14_;                       /* 0x14  how far it is */
    s32 mPlace;                     /* 0x18  see Game/Ground.h */
    s32 mMap;                       /* 0x1C  its bit */
} WatcherPoint;
CHECK_SIZEOF(WatcherPoint, 0x20);

typedef struct WatcherState {
    Vec4 mAt;                       /* 0x00  where he is; y: the ground's height */
    s32 mPlace;                     /* 0x10 */
    s32 x14_;                       /* 0x14 */
    u8 x18_[0x4];
    s32 x1c_;                       /* 0x1C */
    u8 x20_[0x4];
    Vec4 x24_;                      /* 0x24 */
} WatcherState;
CHECK_SIZEOF(WatcherState, 0x34);

/* A patrol of the map (Game/Ground.h): the points to walk to. */
enum { kWatcherPoints = 64 };

typedef struct WatcherWay {
    Vec4 mPoints[kWatcherPoints];           /* 0x000 */
    Vec4 mPoints2[kWatcherPoints];          /* 0x400  a second place for each, see PatrolPoint */
    s32 mMaps[kWatcherPoints];              /* 0x800  bits */
    s16 mCommands[kWatcherPoints];          /* 0x900 */
    s16 x980_[kWatcherPoints];              /* 0x980 */
    s16 mYaws[kWatcherPoints];              /* 0xA00  where to look there */
    s16 xa80_[kWatcherPoints];              /* 0xA80 */
    s32 xb00_[kWatcherPoints];              /* 0xB00 */
    s16 xc00_;                      /* 0xC00 */
    s16 xc02_;                      /* 0xC02 */
    s16 xc04_;                      /* 0xC04  the direction to look at the point */
    s16 xc06_;                      /* 0xC06  xa80_ of the point he is at, */
    s32 xc08_;                      /* 0xC08  the same as flags */
    s16 mPatrol;                    /* 0xC0C  its number */
    s16 mPatrolBefore;              /* 0xC0E */
    s8 mNow;                        /* 0xC10 */
    s8 mCount;                      /* 0xC11 */
    s8 xc12_;                       /* 0xC12  the point to begin at, -1: the nearest (a guess) */
    u8 xc13_;
} WatcherWay;
CHECK_SIZEOF(WatcherWay, 0xC14);

/* The guards of a stage in three steps: up to four teams of up to four groups. */
enum { kWatcherTeams = 4, kWatcherGroups = 4, kWatcherMembers = 64 };

typedef struct WatcherGroup {
    s32 mNumber;                    /* 0x00 */
    s32 mCount;                     /* 0x04 */
    s32 x08_;                       /* 0x08 */
    s32 xc_[8];                     /* 0x0C  see fn_7F16E47C */
    struct WatcherWork* mMembers[kWatcherMembers];  /* 0x2C  some may be NULL */
} WatcherGroup;
CHECK_SIZEOF(WatcherGroup, 0x12C);

typedef struct WatcherTeam {
    s32 mNumber;                    /* 0x00 */
    s32 mCount;                     /* 0x04 */
    WatcherGroup* mGroups[kWatcherGroups];          /* 0x08 */
} WatcherTeam;
CHECK_SIZEOF(WatcherTeam, 0x18);

/* Option 'e': a script's function, called when somebody says so (fn_7F16E8F8). */
typedef struct WatcherCall {
    s16 x0_, x2_;
    s32 mScript;                    /* 0x4  -1: the list's end */
} WatcherCall;
CHECK_SIZEOF(WatcherCall, 0x8);

/* Option 'p': a script's function for the three numbers that fn_7F16F1B8 gets. */
typedef struct WatcherEvent {
    s16 x0_, x2_, x4_;
    s32 mScript;                    /* 0x8 */
} WatcherEvent;
CHECK_SIZEOF(WatcherEvent, 0xC);

/* What the guards of a stage have in common: work->mSquad points to it. The actor of 7F173370 (Game/SquadCommand.c) keeps it. */
typedef struct WatcherSquad {
    s32 mTeamCount;                 /* 0x000 */
    WatcherTeam* mTeams[kWatcherTeams];             /* 0x004 */
    s32 x14_;                       /* 0x014  WatcherRaid.x04_ */
    s32 mName;                      /* 0x018  its own, for messages */
    s32 x1c_;                       /* 0x01C  option 'n' */
    s32 mAlarm;                     /* 0x020  0 to 0x400; GameState.x13e_ is 1 while it goes down to 0, */
    s32 mSearch;                    /* 0x024  2 while this and mSearchTime do, */
    s32 mCaution;                   /* 0x028  and 3 while this one does (guesses) */
    s32 mAlarmMost;                 /* 0x02C  the highest mAlarm of a guard, */
    s32 mSearchMost;                /* 0x030  and x25e_ */
    u8 x34_[0x4];
    s32 mAlarmLeast;                /* 0x038  mAlarmMost is at least that, for one frame */
    s32 mSearchTime;                /* 0x03C  frames */
    s32 x40_;                       /* 0x040  see fn_7F17036C */
    s16 x44_;                       /* 0x044 */
    s16 mNoiseWait;                 /* 0x046  frames until a noise is answered (a guess) */
    s16 mNoises;                    /* 0x048  how many were heard */
    s32 mOrders;                    /* 0x04C  flags; 0x10, 0x20, 0x40: nobody of that kind is left (a guess) */
    s32 x50_;                       /* 0x050  the same */
    s32 x54_[8];                    /* 0x054  option 'l' */
    s16 mNoise;                     /* 0x074  this frame's, 0: none */
    s32 mNoiseDistance;             /* 0x078  how far away it was for the one who heard it, */
    s8 mNoiseTeam;                  /* 0x07C  -1: nobody, */
    s8 mNoiseGroup;                 /* 0x07D */
    s8 mNoiseMember;                /* 0x07E */
    struct WatcherWork* mBusy[24];  /* 0x080  those who are held or the like (a guess) */
    s16 mBusyCount;                 /* 0x0E0 */
    s16 mUpCount;                   /* 0x0E2  how many have not bit 0x40000000 of WatcherActs.mFlags */
    s16 mGoneCount;                 /* 0x0E4  those, and all that lie about: the whole number, though the name says less */
    s16 xe6_;                       /* 0x0E6 */
    s16 xe8_;                       /* 0x0E8  counted up to */
    s16 xea_;                       /* 0x0EA  option 'k'; */
    s16 xec_;                       /* 0x0EC  up to */
    s16 xee_;                       /* 0x0EE  option 'b'; */
    s16 xf0_;                       /* 0x0F0 */
    s16 xf2_;                       /* 0x0F2  option 'u' */
    s16 xf4_;                       /* 0x0F4 */
    s16 xf6_;                       /* 0x0F6  option 't' */
    s16 xf8_, xfa_;                 /* 0x0F8 */
    WatcherCall mCalls[16];         /* 0x0FC  option 'e' */
    s32 mReportsDone;               /* 0x17C  a bit for each of what follows: its time is over */
    s32 mReportNames[8];            /* 0x180  who does not answer, by name (a guess); 0: free */
    s16 mReportTimes[8];            /* 0x1A0  frames */
    Vec4 mReportPlaces[8];          /* 0x1B0 */
    s32 mReportMaps[8];             /* 0x230 */
    s32 mReportFlags[8];            /* 0x250 */
    s32 mReportsWatched;            /* 0x270  bits: these end when he is well again or gone */
    s32 x274_;                      /* 0x274 */
    Vec4 x278_;                     /* 0x278  where to look (WatcherSquadPoint.c), */
    s32 x288_;                      /* 0x288  its map */
    s32 x28c_;                      /* 0x28C */
    u8 x290_[0x4];
    s32 mPlaceCount;                /* 0x294  option 'r' */
    Vec4 mPlaces[16];               /* 0x298 */
    s32 mPlaceMaps[16];             /* 0x398 */
    s32 mPlaceCount2;               /* 0x3D8  option 'A' */
    Vec4 mPlaces2[16];              /* 0x3DC */
    s32 mPlaceMaps2[16];            /* 0x4DC */
    s32 mPointCount;                /* 0x51C  option 'c' */
    s32 mNextPoint;                 /* 0x520 */
    Vec4 mPoints[8];                /* 0x524 */
    s32 mPointMaps[8];              /* 0x5A4 */
    s32 mFlags;                     /* 0x5C4 */
    s32 mOptions;                   /* 0x5C8  option 's': flags */
    Vec4 mWanted;                   /* 0x5CC  where everybody goes */
    s32 mWantedMap;                 /* 0x5DC */
    s32 mSeen;                      /* 0x5E0  flags for this frame; 1: somebody sees Snake (a guess) */
    Control* mAlly;                 /* 0x5E4  where they go in place of Snake */
    s32 x5e8_;                      /* 0x5E8  1; 0: Snake was put to a place next to his */
    s32 mSnakeHasPlace;             /* 0x5EC */
    u8 x5f0_[0x8];
    s32 mPlace;                     /* 0x5F8  Snake's, as far as he can be followed: see Game/Ground.h, */
    u8 x5fc_[0x8];
    Vec4 mAt;                       /* 0x604 */
    u8 x614_[0x20];
    s32 mMap;                       /* 0x634 */
    u8 x638_[0x8];
    Vec4 x640_;                     /* 0x640 */
    s32 mAlarmPlace;                /* 0x650  Snake's place when the last alarm began or ended */
    s32 x654_[32];                  /* 0x654  flags by number of a guard (a guess), set by messages */
    s32 mEventCount;                /* 0x6D4 */
    WatcherEvent mEvents[32];       /* 0x6D8 */
    s32 mEventCount2;               /* 0x858  the same, given later (fn_7F16F01C) */
    WatcherEvent mEvents2[32];      /* 0x85C */
    s16 x9dc_[16];                  /* 0x9DC  two numbers for each member */
    s16 x9fc_[16];                  /* 0x9FC */
} WatcherSquad;
CHECK_SIZEOF(WatcherSquad, 0xA1C);
CHECK_OFFSETOF(WatcherSquad, mCalls, 0xFC);
CHECK_OFFSETOF(WatcherSquad, mPlaceCount, 0x294);
CHECK_OFFSETOF(WatcherSquad, mFlags, 0x5C4);
CHECK_OFFSETOF(WatcherSquad, mAt, 0x604);
CHECK_OFFSETOF(WatcherSquad, mEvents, 0x6D8);
extern WatcherSquad gWatcherSquad;                                          /* 805724C0 */

typedef struct WatcherFiles {
    s32 mModel;                     /* 0x00  hashes: his model's, */
    s32 mGun;                       /* 0x04  his gun's, */
    s32 mMagazine;                  /* 0x08  and its magazine's */
    s32 mMotions;                   /* 0x0C */
    s32 mName;                      /* 0x10  the control's */
    s32 x14_;                       /* 0x14 */
    s16 x18_[4];                    /* 0x18 */
    s32 x20_;                       /* 0x20 */
} WatcherFiles;
CHECK_SIZEOF(WatcherFiles, 0x24);

typedef struct WatcherFace {
    s32 mShakes;                    /* 0x00  see GuardFace */
    s32 xa8_;                       /* 0x04 */
    s32 xac_;                       /* 0x08 */
    s32 mGoggles;                   /* 0x0C  1: up, 2: down (a guess) */
    s32 mStars;                     /* 0x10  the state that the actor of fn_7F3828F4 looks at */
    s32 xb8_;                       /* 0x14 */
    s32 xbc_;                       /* 0x18 */
    s32 mHasMagazine;               /* 0x1C */
    s32 x20_;                       /* 0x20  0: the magazine is out (a guess, see fn_7F38D34C); what the actor of Game/GuardShield.h goes by */
    s32 mMarks;                     /* 0x24  what fn_7F22DA88 was told last */
    s32 xcc_;                       /* 0x28 */
    s32 xd0_;                       /* 0x2C */
    s32 mTagIsShown;                /* 0x30  his dog tag */
    u8 x34_[0x2];
    s16 xda_;                       /* 0x36 */
    s32* xdc_;                      /* 0x38  work->x28c_ */
    WeaponAction mMagazineAction;   /* 0x3C */
    WeaponAction mGunAction;        /* 0x64 */
} WatcherFace;
CHECK_SIZEOF(WatcherFace, 0x8C);

/* Where he can be hit, and what that did to him: GuardHits (Game/Guard.h) with one more s16. The numbers count from the beginning of
 * WatcherActs here too, where this lies at 0x10. */
#define WATCHER_HITS                                                                                                          \
    Target mTarget;                 /* 0x0010  the whole of him */                                                            \
    TargetTouch mTouch;             /* 0x00D0  mOther: who holds him; xc_: how */                                             \
    TargetDamage mDamage;           /* 0x00E0 */                                                                              \
    Target mTargets1[3];            /* 0x0100  parts of him, in four groups */                                                \
    TargetDamage mDamage1[3];       /* 0x0340 */                                                                              \
    Target mTargets2[3];            /* 0x03A0 */                                                                              \
    TargetDamage mDamage2[3];       /* 0x05E0 */                                                                              \
    Target mTargets3[8];            /* 0x0640 */                                                                              \
    TargetDamage mDamage3[8];       /* 0x0C40 */                                                                              \
    Target mTargets4[1];            /* 0x0D40 */                                                                              \
    TargetDamage mDamage4[1];       /* 0x0E00 */                                                                              \
    Target mTouchBox;               /* 0x0E20 */                                                                              \
    Target* mHitTarget;             /* 0x0EE0  the one that was hit last, */                                                  \
    s32 mHitPart;                   /* 0x0EE4  its part of the object, */                                                     \
    Vec4 mHitFrom;                  /* 0x0EE8  and where that came from */                                                    \
    s16 xef8_;                      /* 0x0EF8 */                                                                              \
    s16 xefa_;                      /* 0x0EFA  how often he makes a sound (fn_7F12ED84), in frames */                         \
    s16 mLifeFull;                  /* 0x0EFC  what the next four begin with */                                               \
    s16 mFaintFull;                 /* 0x0EFE */                                                                              \
    s16 xf00_;                      /* 0x0F00 */                                                                              \
    s16 mWakeFull;                  /* 0x0F02 */                                                                              \
    s16 mLife;                      /* 0x0F04  0: he is dead */                                                               \
    s16 mFaint;                     /* 0x0F06  0: he is stunned */                                                            \
    s16 xf08_;                      /* 0x0F08 */                                                                              \
    s16 mWake;                      /* 0x0F0A  below 0: he sleeps */                                                          \
    s16 xf0c_;                      /* 0x0F0C  counts down */                                                                 \
    s16 xf0e_;                      /* 0x0F0E  flags; 1, 2: an arm, 4, 8: a leg is hurt (a guess) */                          \
    s16 xf10_;                      /* 0x0F10 */                                                                              \
    s16 mSleepTime;                 /* 0x0F12  how long he still lies there */                                                \
    u8 xf14_[8];                    /* 0x0F14  hits, counted by kind; [5] to [7]: darts that put him to sleep (a guess) */    \
    s8 xf1c_[8];                    /* 0x0F1C */                                                                              \
    s32 mTraits;                    /* 0x0F24  flags */                                                                       \
    u64 mHitKind                    /* 0x0F28  Target.mKind of the last hit */

typedef struct WatcherHits {
    WATCHER_HITS;
} WatcherHits;
CHECK_SIZEOF(WatcherHits, 0xF20);
CHECK_OFFSETOF(WatcherHits, mLife, 0xEF4);

enum {                              /* WatcherActs.xf4e_, how he goes; the others have other motions */
    kGoesWalking = 0,
    kGoesSlowly = 1,
    kGoesLeft = 2,                  /* sideways and backwards: he looks another way than he goes */
    kGoesRight = 3,
    kGoesBack = 4,
    kGoesAiming = 5,
    kGoesRunning = 7,
    kGoesCarefully = 8,             /* a guess */
    kGoesFast = 9,                  /* runs, 60 a frame instead of 50 */
    kGoesSneaking = 10              /* a guess */
};

typedef struct WatcherActs {
    void* mActor;                   /* 0x0000 */
    u8 x04_[0xC];
    union {
        WatcherHits mHits;          /* 0x0010 */
        struct {
            WATCHER_HITS;
        };
    };
    Control* mControl;              /* 0x0F30 */
    Body* mBody;                    /* 0x0F34 */
    WatcherFiles* mFiles;           /* 0x0F38 */
    WatcherFace* mFace;             /* 0x0F3C */
    Lighting* mLighting;            /* 0x0F40 */
    f32 mHeightBefore;              /* 0x0F44  the motion's */
    s16 mWantedYaw;                 /* 0x0F48  -1: none */
    s16 xf4a_;                      /* 0x0F4A */
    s16 xf4c_;                      /* 0x0F4C  not 0: it is over with being hit (a guess) */
    s16 xf4e_;                      /* 0x0F4E  how he goes: kGoesWalking ..., 0 to 14, see fn_7F1267C4 */
    s16 mLies;                      /* 0x0F50  1: on his back, 2: on something, 0: neither (guesses) */
    s16 xf52_;                      /* 0x0F52  mWantedYaw when fn_7F127094 began */
    s16 xf54_;                      /* 0x0F54  -1 at the start of a frame (WatcherActor.c) */
    s16 mYawBefore;                 /* 0x0F56  of the last frame */
    s16 mJerk;                      /* 0x0F58  counts down: frames that he still jerks from a hit */
    s16 mAimYaw;                    /* 0x0F5A */
    Vec4 mAimAt;                    /* 0x0F5C */
    Vec4 mGoTo;                     /* 0x0F6C  where fn_7F126D0C goes */
    s32 xf7c_;                      /* 0x0F7C */
    u64 mFlags;                     /* 0x0F80  for this frame */
    u64 mFlagsBefore;               /* 0x0F88  of the last one */
    s32* mWorkFlags1;               /* 0x0F90  work's */
    s32* mWorkFlags2;               /* 0x0F94 */
    s32* mWorkFlags0;               /* 0x0F98 */
    s32 mTouchFlags;                /* 0x0F9C  bits for this frame */
    s32 mTime;                      /* 0x0FA0  frames since mFunc was set */
    u32 mHeldTime;                  /* 0x0FA4  frames that he is held */
    s32 mNumbers[3];                /* 0x0FA8  the motion in each layer */
    s32 mMotionFiles[3];            /* 0x0FB4  and the file it is from */
    WatcherCheckFunc mCheck;        /* 0x0FC0 */
    WatcherCheckFunc mObey;         /* 0x0FC4 */
    s32 mOrders;                    /* 0x0FC8  bits, for this frame */
    u8 xfcc_[0x4];
    s16 xfd0_;                      /* 0x0FD0 */
    s16 xfd2_;                      /* 0x0FD2 */
    s32 mMotion;                    /* 0x0FD4  that a hit or a fall is to begin */
    s32 xfd8_;                      /* 0x0FD8 */
    s32 xfdc_;                      /* 0x0FDC */
    s32 xfe0_;                      /* 0x0FE0 */
    s32 xfe4_;                      /* 0x0FE4 */
    u8 xfe8_[0x2];
    s16 mOut;                       /* 0x0FEA  1: unconscious, 2: asleep (a guess) */
    s16 mOutStage;                  /* 0x0FEC  how deep, 1 to 4 */
    u8 xfee_[0x2];
    void* mMarks;                   /* 0x0FF0  fn_7F22DD68 */
    void* mScars;                   /* 0x0FF4  fn_7F2D8CF0 */
    void* xff8_;                    /* 0x0FF8 */
    u8 xffc_[0x14];
    Target mBlow;                   /* 0x1010  a guess: hits others when he is thrown */
    TargetDamage mBlowDamage;       /* 0x10D0 */
    u8 x10f0_[0x98];
    s32 x1188_;                     /* 0x1188 */
    void* x118c_;                   /* 0x118C  told where he was hit, with trait 8 (Game/WatcherHeld.c) */
    void* x1190_;                   /* 0x1190 */
    s32 x1194_;                     /* 0x1194  what x1190_ looks at: 1: he let go of it (a guess) */
    u8 x1198_[0x8];
    Target mPunch;                  /* 0x11A0  what he hits with (fn_7F132C50) */
    TargetDamage mPunchDamage;      /* 0x1260 */
    WatcherPocket mPocket;          /* 0x1280 */
    WatcherPocket mPocket2;         /* 0x12A4 */
    WatcherPocket mTagPocket;       /* 0x12C8  option 'j', his dog tag; a TagPocket's end is mFace's */
    s32 mTag;                       /* 0x12EC  its number, -1: none */
    s32 x12f0_;                     /* 0x12F0 */
    s32 x12f4_;                     /* 0x12F4 */
    s16 x12f8_;                     /* 0x12F8 */
    s16 mVoice;                     /* 0x12FA  what he says, for SoundAdjust */
    u8 x12fc_[0x4];
    s32 x1300_;                     /* 0x1300 */
    s32* mMotionList;               /* 0x1304  the numbers of his motions */
    Angles mAimTurn;                /* 0x1308 */
    WatcherFunc mFunc;              /* 0x1310 */
    u8 x1314_[0x8];
    s32 x131c_;                     /* 0x131C */
    void* mShake;                   /* 0x1320 */
    f32 mSlow;                      /* 0x1324  not 0: his step is multiplied by it, for one frame */
    s32 mStepYaw;                   /* 0x1328  0 or more: his step goes that way, for one frame */
    Target* mBlowTarget;            /* 0x132C  the one that ActKick hits */
    u8 x1330_[0x4];
    s32* x1334_;                    /* 0x1334  a name that gets a message when he dies (a guess), NULL: none */
    u8 x1338_[0x8];
} WatcherActs;
CHECK_SIZEOF(WatcherActs, 0x1340);

/* That is what he does from now on. */
INLINE void WatcherDo(WatcherActs* acts, WatcherFunc func) {
    acts->mFunc = func;
    acts->mTime = 0;
}

/* WatcherWork from mRadar on: what he sees. */
typedef struct WatcherLook {
    RadarMark mRadar;               /* 0x00 */
    s16 mYaw;                       /* 0x24 */
    s16 mPitch;                     /* 0x26 */
    s16 mWidth;                     /* 0x28 */
    u16 mLengthMost;                /* 0x2A */
    s32 mLength;                    /* 0x2C */
    s32 x30_;
    s32 x34_;
    s32 mColor;                     /* 0x38 */
} WatcherLook;
CHECK_SIZEOF(WatcherLook, 0x3C);

/* Something that he sees or goes to. */
typedef struct WatcherThing {
    Vec4* mAt;                      /* 0x00 */
    s32* mPlace;                    /* 0x04 */
    s32 x8_;
    s32* mMap;                      /* 0x0C */
    s32 x10_;
    s32 mDistance;                  /* 0x14  what follows is found by fn_7F12C780 */
    s16 x18_;                       /* 0x18  the direction to it */
    s16 mSeen;                      /* 0x1A  0: he doesn't see it, 1: a wall is between, 2: far away, 3: he sees it */
    s16 x1c_;                       /* 0x1C  flags; 1: mSeen is left as it is */
    s16 mSeenLast;                  /* 0x1E */
    s32 mNear, mFar;                /* 0x20  how far he sees now, for 3 and for 2 */
} WatcherThing;
CHECK_SIZEOF(WatcherThing, 0x28);

typedef struct WatcherWork {
    void* mActor;                   /* 0x000 */
    Control* mControl;              /* 0x004 */
    WatcherWay* mWay;               /* 0x008 */
    WatcherState* mState;           /* 0x00C */
    WatcherActs* mActs;             /* 0x010 */
    Lighting* mLighting;            /* 0x014 */
    WatcherPoint mGoal;             /* 0x018 */
    WatcherPoint x38_;              /* 0x038  another goal: the box (Game/WatcherBox.c) */
    WatcherWay* mWay2;              /* 0x058 */
    AimTarget mAim;                 /* 0x05C */
    void* x7c_;                     /* 0x07C */
    WatcherFiles mFiles;            /* 0x080 */
    WatcherFace mFace;              /* 0x0A4 */
    s16 x130_;                      /* 0x130 */
    s16 x132_;                      /* 0x132 */
    s16 mNumber;                    /* 0x134 */
    u8 x136_[0x2];
    s32 x138_;                      /* 0x138 */
    s32 x13c_;                      /* 0x13C */
    s32 mPlaces[4];                 /* 0x140  where he was, the newest first */
    Body* mGun;                     /* 0x150 */
    Body* mMagazine;                /* 0x154 */
    u8 x158_[0x8];
    Object* mShadow;                /* 0x160 */
    void* x164_;                    /* 0x164 */
    s32 x168_;                      /* 0x168 */
    union {
        WatcherThing mSnake;        /* 0x16C  what he sees of Snake */
        struct {                    /*        its fields under their first names here */
            u8 x16c_[0x14];
            s32 mSnakeDistance;     /* 0x180 */
            s16 x184_;              /* 0x184 */
            s16 x186_;              /* 0x186 */
            s16 x188_;              /* 0x188 */
            s16 x18a_;              /* 0x18A  mSeenLast */
        };
    };
    WatcherThing x194_;             /* 0x194  somebody else that he fights (a guess) */
    s32 x1bc_;                      /* 0x1BC  mPartner's x138_ */
    struct WatcherWork* mPartner;   /* 0x1C0  whom he goes with (WatcherPartner.c) */
    struct WatcherWork* x1c4_;      /* 0x1C4 */
    WatcherThing mPartnerSeen;      /* 0x1C8 */
    Vec4 x1f0_;                     /* 0x1F0 */
    s32 x200_;                      /* 0x200 */
    RadarMark mRadar;               /* 0x204 */
    s16 mLookYaw;                   /* 0x228  the head's */
    s16 mLookPitch;                 /* 0x22A */
    s16 mLookWidth;                 /* 0x22C */
    u16 mLookLengthMost;            /* 0x22E */
    s32 mLookLength;                /* 0x230 */
    s32 x234_;                      /* 0x234 */
    u8 x238_[0x4];
    s32 mLookColor;                 /* 0x23C */
    s32 mLookLengths[4];            /* 0x240  by GameState.x13e_ */
    s32 mNoticed;                   /* 0x250  bits: what he noticed in this frame (a guess) */
    s32 x254_;                      /* 0x254  flags */
    s32 x258_;                      /* 0x258 */
    s16 mAlarm;                     /* 0x25C  0 to 0x400 */
    s16 x25e_;                      /* 0x25E */
    u8 x260_[0x2];
    u16 x262_;                      /* 0x262  the spot he looks at (Game/Spots.h), */
    u16 x264_;                      /* 0x264  and the number of its list */
    u16 mSpotSeen;                  /* 0x266  the number of a spot (Game/Spots.h) that he noticed */
    s16 mStartPatrol;               /* 0x268  the patrol whose first point he goes to while x330_ has 0x4000 (WatcherPatrol.c) */
    s16 mSeesPartTime;              /* 0x26A  frames that he sees a part of Snake (WatcherSenses.c) */
    s16 x26c_;                      /* 0x26C */
    s16 x26e_;                      /* 0x26E  how many noises he has heard */
    s16 x270_;                      /* 0x270 */
    s16 mSquadPoint;                /* 0x272 */
    u16 mSpot;                      /* 0x274  the one he goes to, WatcherSpot.c */
    u8 x276_[0x2];
    s32 x278_;                      /* 0x278 */
    s32 x27c_;                      /* 0x27C  a guard's name (fn_7F16EA18) */
    s32 x280_;                      /* 0x280 */
    s32 x284_;                      /* 0x284 */
    s32 x288_;                      /* 0x288 */
    s32 x28c_;                      /* 0x28C */
    s32 mShots;                     /* 0x290  a magazine's */
    Vec4 x294_;                     /* 0x294  where he searches (a guess), */
    s32 x2a4_;                      /* 0x2A4  its map; 0: where everybody does */
    s32 x2a8_;                      /* 0x2A8  how many of x2ae_ there are, x2ac_: the one he is at */
    s16 x2ac_;                      /* 0x2AC */
    s16 x2ae_[4];                   /* 0x2AE */
    u8 x2b6_[0x2];
    s32 x2b8_;                      /* 0x2B8 */
    u8 x2bc_[0x8];
    Vec4 mStart;                    /* 0x2C4 */
    s32 mStartMap;                  /* 0x2D4 */
    struct WatcherWork* x2d8_;      /* 0x2D8 */
    Vec4 x2dc_;                     /* 0x2DC  the goal that he set out to (fn_7F16A398) */
    s32 x2ec_;                      /* 0x2EC  how near he goes, or what he says, or the flags of a spot */
    s32 x2f0_;                      /* 0x2F0  the step after that, or bits of x254_ to clear */
    u8 x2f4_[0x8];
    void (*x2fc_)(struct WatcherWork* work);        /* 0x2FC  what follows when he is there */
    u8 x300_[0x4];
    s32 x304_;                      /* 0x304 */
    s32 x308_;                      /* 0x308 */
    s32 x30c_;                      /* 0x30C */
    s32 x310_;                      /* 0x310 */
    s32 x314_;                      /* 0x314 */
    s32 x318_;                      /* 0x318 */
    s32 x31c_;                      /* 0x31C */
    s32 x320_;                      /* 0x320  flags */
    s32 x324_;                      /* 0x324  flags */
    s32 x328_;                      /* 0x328 */
    s32 x32c_;                      /* 0x32C  flags; 1: he isn't there */
    s32 x330_;                      /* 0x330  flags */
    s32 x334_;                      /* 0x334  flags for this frame (a guess) */
    s32 mRaidStep;                  /* 0x338  how far he is with WatcherRaid.mStep; 30000 and more: he waits (guesses) */
    s32 x33c_[12];                  /* 0x33C  a script call, see fn_7F129B98: when he is hit (a guess) */
    s32 mHasLaser;                  /* 0x36C  a guess: for the actor in x7c_ */
    s32 mHasLamp;                   /* 0x370  the lamp on his gun: 1, 2 (a guess) */
    s32 mGunFlags;                  /* 0x374 */
    s32 x378_;                      /* 0x378 */
    void* x37c_;                    /* 0x37C */
    ZoneUser mZoneUser;             /* 0x380 */
    WatcherSquad* mSquad;           /* 0x394 */
    union {
        s32* x398_;                 /* 0x398  a script call, see fn_7F129B98 */
        struct StormMember* mStorm; /*        the other kind of actor (Game/StormSquad.h) */
    };
    s8* x39c_;                      /* 0x39C  the same; [0xF]: counts something */
    struct StormSquad* mStormSquad; /* 0x3A0  the same */
    void* x3a4_;                    /* 0x3A4 */
    void* mGear;                    /* 0x3A8 */
    s32 x3ac_;                      /* 0x3AC */
    u8 x3b0_[0x4];
    s32 x3b4_;                      /* 0x3B4 */
    Vec4 mOwnGoal;                  /* 0x3B8 */
    s32 mOwnGoalMap;                /* 0x3C8  -1: none */
    s32 x3cc_;                      /* 0x3CC  0: he comes back anywhere, else where Snake doesn't see it (a guess) */
    void* mBreath;                  /* 0x3D0  fn_7F2C5C9C */
    s32 x3d4_;                      /* 0x3D4  these three are only used by the guards of Game/StormSquad.h. Option 'B' */
    s32 x3d8_;                      /* 0x3D8  option 'S': about how many frames lie between his shots with x330_ 0x80000, */
    s32 x3dc_;                      /* 0x3DC  and how many are left; he shoots in the last ten */
} WatcherWork;
CHECK_SIZEOF(WatcherWork, 0x3E0);

/* 0 when all he had noticed (x2f0_) was one who doesn't answer, or 0x2000000: then the squad isn't told how high the alarm is. */
INLINE s32 WatcherRaisesAlarm(s32 noticed) {
    if (noticed == 0x40000) {
        return 0;
    }
    return noticed != 0x2000000;
}

/* A step in which nothing happens: mostly the last one. */
INLINE void WatcherStepDone(WatcherWork* work) {
    work->x314_++;
}
CHECK_OFFSETOF(WatcherActs, mFlags, 0xF80);
CHECK_OFFSETOF(WatcherActs, mPunch, 0x11A0);
CHECK_OFFSETOF(WatcherWork, mFace, 0xA4);
CHECK_OFFSETOF(WatcherWork, mZoneUser, 0x380);

/* WatcherWay.c: goals. Each fills in to->mAt, mPlace and mMap. */
void fn_7F12D6DC(WatcherWay* way);                                          /* the next point */
void fn_7F12D748(WatcherWay* way, WatcherPoint* to);                        /* the next point as the goal */
void fn_7F12D7D4(WatcherWay* way, WatcherPoint* to);                        /* the point there is now */
s32 fn_7F12D878(WatcherWay* way, WatcherPoint* to, s32 number);             /* that one; returns the next number */
void fn_7F12D90C(WatcherState* state, WatcherPoint* to, WatcherSquad* squad);
void fn_7F12D940(WatcherWay* way, s32 r4, WatcherPoint* to, const Vec4* at);    /* the nearest one to "at" (a guess) */
void fn_7F12D9E0(WatcherPoint* to, const Vec4* at, s32 map);                /* any point */
void fn_7F12DA40(WatcherWork* work, WatcherPoint* to);                      /* the squad's, his own, or where Snake was heard (a guess) */
void fn_7F12DB14(const WatcherThing* thing, WatcherPoint* to);
void fn_7F12DB54(WatcherPoint* to, const Vec4* at, s32 map);                /* any point; the same as fn_7F12D9E0 */
void fn_7F12DBB8(WatcherPoint* to, s32 r4, s32 r5);
void fn_7F12DC24(WatcherPoint* to, s32 zone, s32 map);                      /* a zone's middle */
void fn_7F12DC8C(WatcherPoint* to, s32 place);
void fn_7F12DCEC(WatcherPoint* to, s32 zone, s32 map);                      /* a zone next to that one without a door between */
void fn_7F12DDC0(WatcherPoint* to, const Vec4* at, s32 place);

/* A guard as a stage's saved state keeps him, in case Snake comes back (GameState from 0x4F4 on). */
typedef struct WatcherRecord {
    s32 mStage;                     /* 0x00 */
    s32 mMap;                       /* 0x04  its bit */
    s32 mName;                      /* 0x08 */
    s32 xc_;
    s32 mSleepTime;                 /* 0x10 */
    f32 x, y, z;                    /* 0x14 */
    s16 mYaw;                       /* 0x20 */
    u8 mState;                      /* 0x22  0: about; 1: he sleeps, 2: is stunned, 3: is dead, 5: another kind of actor (guesses) */
    u8 mLies;                       /* 0x23  4: he is dragged or the like */
    s16 mLife;                      /* 0x24 */
    s16 mFaint;                     /* 0x26 */
    s16 mWounds;                    /* 0x28  WatcherHits.xf0e_ */
    u8 mPockets;                    /* 0x2A  how much is gone from each, 4 bits */
    u8 mWhen;                       /* 0x2B */
} WatcherRecord;
CHECK_SIZEOF(WatcherRecord, 0x2C);

/* Game/WatcherDown.c: the actor that takes the place of a guard who won't get up any more. */
void* NewWatcherDown(WatcherFiles* files, Vec4* position, Angles* rotation, Body* from, s32 motion, s32 lies, void* scars, s32 flags,
                     WatcherActs* before, s32 options);     /* 7F1250B8  from: whose pose he takes over, NULL: the motion's; flags: x32c_ */
void* fn_7F1252E8(WatcherWork* work);                       /* the same from a WatcherRecord; NULL: there is none for him */

/* Game/WatcherMotions.c: standing and walking. Some of the acts are WatcherActs.mFunc. */
void fn_7F125EA8(WatcherActs* acts, s32 layer, s32 number, s32 r6, u64 bones, s32 frames, s32 hurt, s32 file);  /* begins a motion of a
                                                                               file; hurt: 0 to 6, what hurt limbs do to it */
void fn_7F125F38(WatcherActs* acts, s32 layer, s32 number, s32 r6, u64 bones, s32 frames, s32 hurt);            /* of his own file */
s32 fn_7F126174(WatcherActs* acts);                                         /* the numbers of his motions, by mTraits: he stands, */
s32 fn_7F1261DC(WatcherActs* acts);
s32 fn_7F126204(WatcherActs* acts);                                         /* walks */
s32 fn_7F126274(WatcherActs* acts);
s32 fn_7F1262AC(WatcherActs* acts);
s32 fn_7F1262E4(WatcherActs* acts);
s32 fn_7F1262FC(WatcherActs* acts);
s32 fn_7F126314(WatcherActs* acts);
s32 fn_7F12632C(WatcherActs* acts);
s32 fn_7F126394(WatcherActs* acts);
s32 fn_7F1263AC(WatcherActs* acts);
void fn_7F1263C4(WatcherActs* acts, s32 time);                              /* stands: what most acts end with */
void fn_7F1264AC(WatcherActs* acts, s32 time);                              /* stands until he has other orders */
void fn_7F1265AC(WatcherActs* acts, s32 time);                              /* sets off */
void fn_7F126D0C(WatcherActs* acts, s32 time);                              /* goes to mGoTo */
void fn_7F127094(WatcherActs* acts, s32 time);                              /* turns to mWantedYaw */
void fn_7F127290(WatcherActs* acts, s32 time);                              /* has the motion mMotion and stays in his place */
void fn_7F127434(WatcherActs* acts, s32 time);                              /* has it once */
void fn_7F127518(WatcherActs* acts, s32 time);
void fn_7F127940(WatcherActs* acts, s32 time);                              /* Game/WatcherMoves.c */
void fn_7F127AC4(WatcherActs* acts, s32 time);

/* Of the files beside these. */
void fn_7F14ADBC(WatcherRecord* to, s32 stage, s32 map, s32 name, const Vec4* at, s32 yaw, s32 state, s32 lies, s32 sleepTime,
                 s32 pockets, s32 life, s32 faint, s32 wounds, s32 xc);     /* fills it in */
void fn_7F14AE34(const WatcherRecord* record);                              /* keeps it */
WatcherRecord* fn_7F14AED8(s32 stage, s32 name);                            /* NULL: there is none */
WatcherRecord* fn_7F14AF44(s32 stage, s32 name);                            /* the same for those of another kind, by xc_ */
s32 fn_7F170398(void);                                                      /* flags, 0x20000: patrols end at their last point */
s32 fn_7F16E37C(void);                                                      /* mOrders: flags */
s32 fn_7F16E7C4(void);                                                      /* mReportNames' first whose time is over, -1: none */
s32 fn_7F16F2C0(WatcherWork* work);                                         /* mNoise if he hears it, 0: he doesn't */
s32 fn_7F16F5E0(WatcherWork* work);                                         /* fn_7F1217EC */
struct WatcherWork* fn_7F16F504(struct WatcherWork* work);                  /* one of mBusy whom he sees, NULL: none */
s32 fn_7F17036C(void);                                                      /* another number every time */
void fn_7F16F17C(void);                                                     /* forgets mEvents2 */
void fn_7F16F1B8(s32 r3, s32 r4, s32 r5);                                   /* calls the functions of mEvents for these */
void fn_7F16F298(s32 flags);                                                /* sets these somewhere */
void fn_7F16F958(Vec4* at, s32* map);                                       /* where everybody goes (a guess) */
struct MapRoutePoint* fn_7F16CEF4(s32 map, s32 route, s32 point);
s32 fn_7F12D5BC(WatcherWay* way, const Vec4* at, s32 now, s32 range);       /* the number of the nearest point */
void fn_7F163064(WatcherActs* acts, s32 lies, s32 sleepTime, s32 r6);        /* he lies from the beginning */
void fn_7F163D8C(WatcherWork* work);
void fn_7F163ED4(WatcherWork* work);
void fn_7F1157F0(WatcherActs* acts, Control* control, Body* body);          /* sets it up */
void fn_7F115900(WatcherActs* acts, s32 flags);                             /* mTraits |= */
void fn_7F115910(WatcherHits* hits, s16 life, s16 faint, s16 wake);         /* the start values, wake: twice mWake */
void fn_7F115994(WatcherActs* acts, s32 r4, s32* motions);                  /* sets mMotionList */
void fn_7F11599C(WatcherActs* acts, WatcherFunc func);                      /* sets mFunc */
void fn_7F115A0C(WatcherActs* acts, WatcherFunc func, s32 motion, s32 orders, s32 file);    /* fn_7F1159D8 with motions of another file */
void fn_7F115C24(WatcherActs* acts, s32 layer, s32 number, s32 r6, u64 bones, s32 frames);      /* fn_7F115B94, also for the one that plays */
void fn_7F115970(WatcherHits* hits, s8 a, s8 b, s8 c, s8 d);                /* sets xf1c_ */
void fn_7F115CC4(WatcherActs* acts, s32 flags);                             /* mTarget.mFlags |= */
void fn_7F115D00(WatcherActs* acts, s32 flags);                             /* mTouchFlags |= */
void fn_7F115CE4(WatcherActs* acts, u64 flags);                              /* mFlags |= */
void fn_7F115CD4(WatcherActs* acts, s32 flags);                             /* mTarget.mFlags &= ~ */
void fn_7F115788(WatcherActs* acts);                                        /* a frame: mFunc is called */
void fn_7F115B94(WatcherActs* acts, s32 layer, s32 number, s32 r6, u64 bones, s32 frames);      /* begins a motion */
void fn_7F130060(WatcherThing* thing, Vec4* at, s32* place, s32 r6, s32* map);      /* fills it in */
void fn_7F12C780(WatcherWork* work, WatcherThing* thing, s32 maps);         /* does he see it? */
s32 fn_7F129460(WatcherActs* acts);
void fn_7F130084(WatcherWork* work, Control* control, s32 name);            /* sets up his parts: the control, */
void fn_7F13019C(WatcherWork* work, Body* body, s32 model, Control* control, Lighting* lighting);       /* his body, */
void fn_7F1317C0(WatcherWork* work, WatcherActs* acts, Control* control, Body* body, s32 life, s32 faint, s32 wake, s32* motions);
void fn_7F131214(WatcherWork* work, Body* body, Body* gun, s32 model, s32 r7);      /* and his gun */
void fn_7F12EAC0(WatcherWork* work);                                        /* their end */
struct WatcherWork* fn_7F16F65C(struct WatcherWork* work, u64 flags, s32* distance);    /* the nearest other one whose x320_ has one of these */
struct WatcherWork* fn_7F16E968(s32 name);                                  /* the one of that name, NULL: none */
WatcherSquad* fn_7F1701F4(void);
s32 fn_7F16E334(WatcherWork* work);                                         /* how many are in his group */
s32 fn_7F16F2B0(void);                                                      /* what kind of noise it was: 6, 8, 9 (a guess) */
void fn_7F16D01C(s32 sound, WatcherWork* work);                             /* he makes that sound, one of all guards at a time (a guess) */
void fn_7F16D090(s32 sound, WatcherWork* work);                             /* the same for those with 0x400 in x330_ */
s32 fn_7F16D914(s32 voice, WatcherWork* work);                              /* he speaks by radio (a guess); returns how long, -1: no */
void fn_7F16DC0C(WatcherWork* work);                                        /* that is broken off */
void fn_7F16DD8C(WatcherWork* work);                                        /* the same, and more */
void fn_7F16E450(Vec4* at);
s32 fn_7F16E4C0(s32 name, Vec4* at, s32 map, s32 time, s32 kinds);    /* reports that guard there; its number of eight, -1: none */
void fn_7F16E678(s32 name);                                                 /* that is forgotten */
Vec4* fn_7F16E814(s32 name);                                                /* its place, */
s32 fn_7F16E860(s32 name);                                                  /* map */
s32 fn_7F16E8AC(s32 name);                                                  /* and kinds; 0: it isn't reported */
WatcherWork* fn_7F16EA18(u32 name);                                         /* the guard whose control has that name */
void fn_7F16F938(s32 alarm);                                                /* how high the alarm is, see fn_7F16F948 */
s32 fn_7F1742F8(const Vec4* from, const Vec4* to);                          /* how far it is from one to the other */
void fn_7F173978(Body* body, const Vec4* to, s32 map);                      /* something from his head to there (a guess) */

/* WatcherMoves.c: WatcherFuncs */
void fn_7F127C68(WatcherActs* acts, s32 time);
void fn_7F127E14(WatcherActs* acts, s32 time);
void fn_7F127F18(WatcherActs* acts, s32 time);
void fn_7F12801C(WatcherActs* acts, s32 time);
void fn_7F1281BC(WatcherActs* acts, s32 time);
void fn_7F1282B8(WatcherActs* acts, s32 time);
void fn_7F1284D8(WatcherActs* acts, s32 time);
void fn_7F128510(WatcherActs* acts, s32 time);
void fn_7F128684(WatcherActs* acts, s32 time);
void fn_7F1287D8(WatcherActs* acts, s32 time);
void fn_7F128930(WatcherActs* acts, s32 time);
void fn_7F128A98(WatcherActs* acts, s32 time);
void fn_7F128CB4(WatcherActs* acts, s32 time);
void fn_7F128EBC(WatcherActs* acts, s32 time);
void fn_7F128FBC(WatcherActs* acts, s32 time);
void WatcherSay(u16 sound, u8 volume, const Vec4* at);                      /* 7F128DA4  one voice at a time for all guards */
void WatcherHush(u8 frames);                                               /* 7F128E3C  it stops, and nobody speaks for two seconds */

/* Something that he hears or sees. */
typedef struct WatcherNoise {
    Vec4 mAt;                       /* 0x00 */
    s32 mPlace;                     /* 0x10 */
    s32 mFlags;                     /* 0x14  0x40: only near by, 0x100: seen from below (guesses) */
} WatcherNoise;

/* WatcherHelp.c */
s32 fn_7F12928C(WatcherActs* acts);                                         /* not 0: he does without something (a guess) */
void fn_7F1292D0(WatcherWork* work);                                        /* gives back the spots he looked through */
void fn_7F129314(WatcherWork* work);                                        /* shoots every fourth frame, if xfd0_ says so */
s32 fn_7F129390(void);
s32 fn_7F1293F0(void);                                                      /* 1: Snake can't be seen (a guess) */
void fn_7F129438(WatcherWork* work, Vec4* at, s32 map);                     /* sets mStart */
s32 fn_7F12948C(WatcherActs* acts);
s32 fn_7F1294B0(WatcherWork* work);                                         /* 1: another guard is near */
s32 fn_7F129510(WatcherWork* work, s32 name, u64 wanted, u64 unwanted);     /* 1: he sees that guard, and mFlags are so; wanted -1: any */
TargetParts* TargetPartsFind(Target* target, s32 order);                    /* 7F12AFFC  WatcherHelp.c: the parts with that order; NULL: none */
void fn_7F129620(Vec4* at);                                                 /* Snake can take hold of somebody there (a guess) */
void fn_7F129704(WatcherWork* work, s32 patrol);                            /* takes that patrol, */
void fn_7F129744(WatcherWork* work, s32 patrol);                            /* for mWay2 */
s32 fn_7F129784(const Vec4* at, s32 zone, u32 map);                         /* the neighbor zone a point is in, -1: none */
void fn_7F12981C(ZoneDoor* door, s32 isAt, Vec4* to, s32* yaw);             /* where one stands before a door */
void fn_7F1298AC(WatcherWork* work);
s32 fn_7F1298E4(WatcherWork* work, WatcherNoise* noise, s32* distance, s32* yaw);      /* 1: he sees it */
s32 fn_7F129B3C(s32 map, const Vec4* from, const Vec4* to);                 /* fn_7F10B744 for looking */
s32 fn_7F129B6C(s32 map, const Vec4* from, const Vec4* to);                 /* and for walking (a guess) */
void fn_7F129B98(s32* call);                                                /* a script's function: its name, how many arguments, those */
void fn_7F129BF4(WatcherWork* work);                                        /* mPatrolBefore again, and he is there at once */
void fn_7F129CB0(WatcherWork* work, const Vec4* at, s32 map);               /* he is there at once */
void fn_7F129D18(Body* body, Control* control, s32 place, s32 most);        /* the next if nobody sees him */
void fn_7F129D8C(Control* control, s32 place, s32 most);                    /* he goes at once to a zone out of sight on the way */
s32 fn_7F129F98(s32 place, s32 yaw);                                        /* the place next to it that lies most that way */
s32 fn_7F12A080(s32 zone, s32 isLast, s32 map);                             /* the first or last zone to look at around one */
s32 fn_7F12A1E0(WatcherWork* work, s32 isSecond);                           /* shares the zones around him between two; how many */
s32 fn_7F12A548(WatcherWork* work);                                         /* all of them for him; how many */
s32 fn_7F12A5CC(Control* control, Control* from);                           /* the zone to run to from somebody */
s32 fn_7F12A748(WatcherWork* work);                                         /* how far the goal is */
s32 fn_7F12A774(s32 zone, s32 which, s32 map);                              /* a zone's neighbor, 0xFF: none */
void fn_7F12A7D0(Vec4* to, s32 zone, s32 map);                              /* its middle */
s32 fn_7F12A818(Vec4* from, s32 zone, s32 map);                             /* the direction to it */
void fn_7F12A928(WatcherActs* acts, s32 r4, s32 what);                      /* tells fn_7F22DA88 (Game/Effects.h); r4 isn't used */
void fn_7F12A96C(Control* control);                                         /* he leans into the turn */
void fn_7F12A9C0(WatcherWork* work);                                        /* he shakes when he is hit */
s32 fn_7F12AAE8(WatcherWork* work);                                         /* 1: Snake stands near with his back to him (a guess) */
void fn_7F12AB7C(Target* target, s32 size);                                 /* sets its size to gWatcherSizes[size] */
s32 fn_7F12ABAC(WatcherActs* acts, s32 motion);                             /* a frame of a blow: 0 */
s32 fn_7F12AD6C(Target* target, TargetDamage* damage, Body* body, Control* control, s32 kind);     /* he hits others while he flies: 0 */
void fn_7F12AEC8(WatcherActs* acts, Target* target, s32 isLight);           /* a blow at one alone */
void fn_7F12AF70(WatcherWork* work);                                        /* he is well again */
s32 fn_7F12B4F0(WatcherWork* work);                                         /* 1: something was done to him; what: xf08_ */
s32 fn_7F12B578(WatcherWork* work);                                         /* 1: he is next to his goal */
void fn_7F12B5E0(WatcherWork* work);                                        /* his body jerks from a hit */
void fn_7F12B6A8(WatcherWork* work);                                        /* aims at Snake */
void fn_7F12B764(WatcherWork* work);                                        /* turns his waist there */
void fn_7F12B868(WatcherWork* work);                                        /* or all that aims */
void fn_7F12BB10(WatcherActs* acts, s32 flags, const Vec4* at);             /* a shot; at NULL: straight on */
void fn_7F12C090(WatcherActs* acts);                                        /* he wakes up (a guess) */
void fn_7F12C0EC(WatcherActs* acts);                                        /* his wounds are gone, */
void fn_7F12C108(WatcherActs* acts, s32 left);                              /* or all but these */
void fn_7F12C12C(WatcherWork* work, WatcherThing* thing);                   /* the same with the walls of his own map */
void fn_7F12CDA4(WatcherWork* work);                                        /* mAlarm goes up and down */
s32 fn_7F12D00C(const Vec4* a, const Vec4* b, s32 map);                     /* 1: both are at the same place */
s32 fn_7F12D06C(const Vec4* at, s32 place);                                 /* 1: the point is in that zone */
s32 fn_7F12D0BC(u32 place);                                                 /* 1: no zone, or a closed one (a guess) */
s32 fn_7F12D1BC(WatcherState* state, WatcherPoint* to, Control* control, s32 time);    /* the way to it, every 32 frames; -1: he is in its zone */
s32 fn_7F12D240(WatcherState* state, WatcherPoint* to, Control* control, s32 time);    /* the same; 1: a door is next, -2: a closed zone */
s32 fn_7F12D2EC(WatcherPoint* to, Vec4* at, s32 range);               /* -1: he is there, else 0 with the way */
s32 fn_7F12D3A0(const Vec4* a, const Vec4* b, s32 range);                   /* 1: near each other, 1.5 m up or down */
s32 fn_7F12D434(const Vec4* a, const Vec4* b, s32 x, s32 y, s32 z);
s32 fn_7F12D4D0(const Vec4* a, const Vec4* b, s32 least, s32 most);
extern Vec4 gWatcherSizes[10];                                              /* 7F47B068  of his targets */

/* Of the files beside these. */
s32 fn_7F12FE0C(WatcherWay* way, s32 patrol);                               /* reads its points */
s32 fn_7F1328E4(s32 place1, s32 place2);                                    /* not 0: one doesn't see into the other */
void fn_7F132C28(WatcherActs* acts, u64 kind, s32 part, Vec4* size);        /* a blow with that part */
void fn_7F15EF6C(WatcherActs* acts, s32 time);                              /* he vanishes, or the like (a guess) */

/* Watcher.c: his frame. */
void fn_7F12DE18(WatcherWork* work);                                        /* he is taken out of the stage, his actor goes on */
void fn_7F12DF84(WatcherWork* work);                                        /* he moves, and takes his pose */
void fn_7F12E500(WatcherWork* work);                                        /* reads messages, and says where he is */
void fn_7F12E604(WatcherWork* work);                                        /* his boxes go where he is */
void fn_7F12EBF8(WatcherWork* work);                                        /* clears what counts for one frame */
void fn_7F12ED30(WatcherActs* acts, s32 marks, s32 out);                    /* he is stunned (1) or asleep (2) */
void fn_7F12ED84(WatcherWork* work);                                        /* does what mFlags say */
void fn_7F12FC18(WatcherWork* work);                                        /* how fast he falls */

/* WatcherTools.c */
void fn_7F132D3C(WatcherActs* acts);                                        /* mSlow and mStepYaw change his step */

/* What WatcherHunt.c, WatcherFight.c and WatcherComrade.c have for other files, and what they call. */
void fn_7F13D8F0(WatcherWork* work);                                        /* begins to fight in another way than fn_7F13DB28 */
void fn_7F13DC20(WatcherWork* work);
s32 fn_7F13AE9C(void);                                                      /* the flag of fn_7F13AE54 */
void fn_7F13AE54(s8 on);
void fn_7F13AEAC(s8 on);
s32 fn_7F13AEB8(void);
void fn_7F13AEC8(WatcherWork* work, s32 step);
void fn_7F13AF3C(WatcherWork* work, s32 step);
void fn_7F13AFA8(s32 isShut);                                               /* asks the door between two places */
void fn_7F13C4D4(WatcherWork* work);
void fn_7F16E364(s32 flags);                                                /* sets these somewhere */
s32 fn_7F16DDC0(void);
s32 fn_7F16DDD0(void);                                                      /* how many call for help now (a guess) */
void fn_7F16E290(void);                                                     /* counts in lbl_80556DBC */
void fn_7F1701B4(Vec4* at, s32 map);                                  /* where Snake was seen (a guess) */
void fn_7F171C94(void);                                                     /* the pad shakes */
extern s32 lbl_80571120;                                                    /* how high the alarm must be (a guess) */

/* Game/WatcherPartner.c: a guard with a partner. */
void fn_7F1211C4(WatcherWork* work);                                        /* a frame */
void fn_7F121318(WatcherWork* work);                                        /* back to his partner */
void fn_7F121430(WatcherWork* work);
void fn_7F1214A0(WatcherWork* work);
void fn_7F1214D4(WatcherWork* work);

/* WatcherTeam.c */
void* fn_7F158860(s32 name, s32 map);               /* a command of the script: a team with its groups */

/* WatcherActor.c and WatcherAlarm.c: the actor of the usual guard, and what he does during the alarm. */
void* fn_7F1560A8(s32 name);
void fn_7F1582A8(WatcherWork* work);                                        /* a frame of the alarm */
void fn_7F1583C4(WatcherWork* work);                                        /* the same for the one with x330_ 0x400 */
void fn_7F1584AC(WatcherWork* work);                                        /* begins it */
void fn_7F158628(WatcherWork* work);                                        /* the same for one who is made during it */
void fn_7F1703A8(WatcherWork* work);                                        /* gives him his place in the squad */
s32 fn_7F16F600(s32 team, s32 group);                                       /* x320_ of all in that group */

/* WatcherPatrol.c: a guard who goes along his patrol. */
void fn_7F154954(WatcherWork* work);                                        /* a frame */
void fn_7F154A98(WatcherWork* work);                                        /* back to it */
void fn_7F154BC0(WatcherWork* work);                                        /* he comes to himself (a guess) */
void fn_7F154C34(WatcherWork* work);                                        /* back to it, after a wait */
void fn_7F154C74(WatcherWork* work);                                        /* he stands at one of its points */

/* WatcherStart.c: a guard who goes to his place (mStartPatrol) first. */
void fn_7F1529B4(WatcherWork* work);                                        /* a frame */
void fn_7F152AEC(WatcherWork* work);                                        /* back to it */
void fn_7F152CD8(WatcherWork* work);                                        /* he comes to himself (a guess) */
void fn_7F152D50(WatcherWork* work);                                        /* back to it, after a wait */
void fn_7F152D90(WatcherWork* work);                                        /* he is there at once */

/* Of other files: begin WatcherWork.x308_ = 3 to 15 there. */
void fn_7F13DA00(WatcherWork* work);
void fn_7F13DB28(WatcherWork* work);
void fn_7F135790(WatcherWork* work);
void fn_7F148690(WatcherWork* work);
void fn_7F146A0C(WatcherWork* work);
void fn_7F146B8C(WatcherWork* work);                                        /* fn_7F146A0C from another step */
void fn_7F14808C(WatcherWork* work);
void fn_7F148018(WatcherWork* work);                                        /* a frame of that */
void fn_7F14AB7C(WatcherWork* work);                                        /* fn_7F14AA44 from other steps */
void fn_7F14ABB0(WatcherWork* work);
void fn_7F141994(WatcherWork* work);
void fn_7F141894(WatcherWork* work);
void fn_7F14AA44(WatcherWork* work);
void fn_7F147958(WatcherWork* work);
void fn_7F16A398(WatcherWork* work);
void fn_7F13994C(WatcherWork* work);
void fn_7F13FB78(WatcherWork* work);
void fn_7F1383C8(WatcherWork* work);
void fn_7F1384F4(WatcherWork* work);
void fn_7F144464(WatcherWork* work);
void fn_7F13AD7C(WatcherWork* work);
void fn_7F13ACF8(WatcherWork* work);
void fn_7F1445C0(WatcherWork* work);
void fn_7F1457F4(WatcherWork* work);
void fn_7F136674(WatcherWork* work);

/* And a frame of each. */
void fn_7F14693C(WatcherWork* work);
void fn_7F1417B0(WatcherWork* work);
void fn_7F14A928(WatcherWork* work);
void fn_7F13AC14(WatcherWork* work);
void fn_7F1478BC(WatcherWork* work);
void fn_7F138248(WatcherWork* work);
void fn_7F1485EC(WatcherWork* work);
void fn_7F135698(WatcherWork* work);
void fn_7F16A280(WatcherWork* work);
void fn_7F139838(WatcherWork* work);
void fn_7F13F9A4(WatcherWork* work);
void fn_7F144218(WatcherWork* work);
void fn_7F13D678(WatcherWork* work);
void fn_7F145740(WatcherWork* work);
void fn_7F1363D8(WatcherWork* work);
void fn_7F16709C(WatcherWork* work);                                        /* and of his own way, as he goes it undisturbed */

/* His own way (the file from 7F163F54 on). */
s32 fn_7F164CF4(WatcherActs* acts);                                         /* WatcherActs.mObey for it */
void fn_7F1651C8(WatcherWork* work);
s32 fn_7F165444(WatcherWork* work);                                         /* 1: he goes back to mPatrolBefore first */
void fn_7F165558(WatcherWork* work);
s32 fn_7F1657CC(WatcherWork* work);                                         /* the step to begin with */

/* Game/WatcherStates.c: a guard with a way of his own. */
void fn_7F1689B4(WatcherWork* work);                                        /* a frame */
void fn_7F168AFC(WatcherWork* work);                                        /* the same code */
void fn_7F168C44(WatcherWork* work);                                        /* back to his way */
void fn_7F168D74(WatcherWork* work);                                        /* he comes to himself (a guess) */
void fn_7F168E5C(WatcherWork* work);                                        /* begins, or begins again */

/* Game/WatcherReturn.c: he comes back into the stage after he was out of action (a guess). */
void fn_7F16A600(WatcherWork* work);                                        /* a frame */
void fn_7F16A68C(WatcherWork* work);                                        /* begins it */

/* Game/WatcherSearch.c: a guard that is called to search a place. */
void fn_7F16C7D8(WatcherWork* work);                                        /* a frame */
void fn_7F16C920(WatcherWork* work);                                        /* begins it */
void fn_7F16C9F8(WatcherWork* work);                                        /* the same, and he is on the way at once */
void fn_7F16CAE0(WatcherWork* work);                                        /* back to it */
void fn_7F16CC1C(WatcherWork* work);

/* Of the file from 7F16CC98 on. */
void fn_7F16F9A4(Vec4* at, s32* map, s32 isSecond, s32 isNear);                     /* where he can come back (a guess) */
void fn_7F170180(Vec4* at, s32* map);                                       /* where all search (a guess) */

void fn_7F1384C0(WatcherWork* work);                                        /* fn_7F1383C8 at another step */
s32 fn_7F16D604(s32 kind, s32 patrol, s32 point, s32 flags, WatcherWork* work);     /* fn_7F16D914 with the voice of that point */
s32 fn_7F16E304(WatcherWork* work, WatcherWork* other);                     /* 1: both are of one group */
s32 fn_7F16E47C(WatcherWork* work, s32 which);                              /* WatcherGroup.xc_ of his group */
s32 fn_7F16EFEC(s32 number);                                                /* WatcherSquad.x9dc_ */
s32 fn_7F16F004(s32 number);                                                /* and x9fc_ */
WatcherWork* fn_7F16F908(s32 team, s32 group, s32 number);
s32 fn_7F1724E0(WatcherSquad* squad, s32 team, s32 group, u64 flags);       /* 1: one of that group has some of these mFlags */
void fn_7F379370(WatcherWork* work, const Vec4* at, s32 map);               /* he goes and searches there (a guess) */
void fn_7F1159D8(WatcherActs* acts, WatcherFunc func, s32 motion, s32 orders);   /* he begins that act */
s32 fn_7F16E38C(const Vec4* at);
void fn_7F16E6E4(s32 name);

/* WatcherInit.c: what sets him up, and what his boxes do. */
s32 fn_7F12FCE8(WatcherWay* way, s32 map, s32 number);                      /* reads a map's route */
void fn_7F12FFA8(WatcherWay* way, s32 patrol, s32 now);                     /* reads a patrol; now: the point he begins at */
void fn_7F130040(WatcherLook* look, s32 yaw, s32 width, s32 length, s32 x30, s32 x34);
void fn_7F130190(WatcherWork* work, s32 motions, s32 r5);
void fn_7F130EC8(WatcherWork* work, Body* body, Body* magazine, s32 name);  /* his magazine */
void* fn_7F131130(void* owner, Body* body);                                 /* makes WatcherWork.mGear: NULL, there is none any more */
void fn_7F1311D0(WatcherWork* work);                                        /* a frame of the motion and the gun alone */
s32 fn_7F131B48(WatcherWork* work, Control* control, WatcherWay* way, WatcherState* state, WatcherActs* acts, s32 patrol, s32 now);
void fn_7F131D74(WatcherWork* work);                                        /* he is as Snake left him */
void fn_7F131F58(Target* attack, Target* target, void* work);               /* TargetFuncs: he is hurt, */
void fn_7F13200C(Target* attack, Target* target, void* work);               /* the same, but some weapons don't, */
void fn_7F132138(Target* attack, Target* target, void* work);               /* he is touched */
s32 fn_7F132190(WatcherWork* work, Control* control, Body* body, WatcherActs* acts);       /* his boxes */
s16 fn_7F132E24(s32 gun);                                                   /* WatcherTools.c: how many shots a magazine has */
extern s32 lbl_80571100;                                                    /* flags */

struct MapZone* fn_7F1328C4(s32 place);                              /* PlaceZoneAt (Game/Ground.h) */
s32 fn_7F1329C4(Vec4* from, Vec4* to, s32 fromPlace, s32 toPlace, u32 most);        /* how far it is to walk; NULL: the
                                                                               zone's middle. It stops counting at "most" */
void fn_7F132C50(WatcherActs* acts, u64 kind, s32 part, Vec4* size, Vec4* way);     /* fn_7F132C28 that pushes that way */

/* WatcherSenses.c: fills in mNoticed. */
void fn_7F1342B0(WatcherWork* work);

/* WatcherRemains.c: a copy of his body that blinks for half a second after his actor has ended. gun: the model of what he had */
void* fn_7F133180(s32 model, Control* control, Body* body, Lighting* lighting, s32 gun);

#endif
