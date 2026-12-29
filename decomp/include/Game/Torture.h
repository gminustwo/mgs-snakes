#ifndef GAME_TORTURE_H
#define GAME_TORTURE_H

#include "Engine/Actor.h"
#include "Engine/Math.h"
#include "Engine/Pad.h"
#include "Game/Body.h"
#include "Game/Camera.h"
#include "Game/Control.h"
#include "Game/LifeBar.h"
#include "Game/Target.h"

/* Snake on the torture machine. As long as the current flows he loses life, and the player gets some back with every press of a button;
 * a button that comes at even intervals is taken for a machine's, and then it doesn't count. Game/Torture.c, the picture's part of it
 * from 7F0A82EC on. Game/Torturer.c is who tortures him, Game/TortureBed.c what he lies on. */

struct Torture;
typedef void (*TortureAct)(struct Torture* self, s32 time);

enum { kTortureVoices = 8, kTortureRounds = 6, kTorturePoints = 8 };

/* Torture.mPhase */
enum {
    kTortureWaits,                  /* he hangs there */
    kTortureTurns,                  /* the bed turns up */
    kTortureTalks,
    kTortureCurrent,                /* the rounds */
    kTorturePhase4,
    kTortureTurnsBack,
    kTortureGivesUp,
    kTortureEnds
};

/* Torture.mFlags */
enum {
    kTortureFirstPerson = 1,        /* the player looks through his eyes */
    kTortureCurrentFlows = 2,
    kTortureNoGivingUp = 4
};

/* Torture.mFlags2 */
enum {
    kTortureNoFirstPerson = 1,
    kTorturePresses = 2,            /* the presses count */
    kTortureDone = 4,               /* the act is over: the phase goes on */
    kTortureTurnsBed = 8,           /* the bed turns with him */
    kTortureDead = 0x10,
    kTortureTold = 0x40,            /* the script has told it the rounds */
    kTortureX80 = 0x80,             /* the script's "f" */
    kTortureSaid1 = 0x100,          /* the lines that he says when a button is pressed */
    kTortureSaid2 = 0x200,
    kTortureSaid3 = 0x400,
    kTortureSaidAll = 0x700,
    kTortureOnlyFirstPerson = 0x2000,
    kTortureHeadStill = 0x4000      /* the player can't turn his head */
};

typedef struct Torture {
    ActorListEnd mActor;            /* 0x000 */
    Control mControl;               /* 0x020 */
    u8 x100_[0xB0];
    Body mBody;                     /* 0x1B0 */
    u8 x1dc_[0x2A0];
    Lighting mLighting;             /* 0x47C */
    u8 x4fc_[0x24];
    Target mTarget;                 /* 0x520 */
    TargetDamage mDamage;           /* 0x5E0 */
    u8 x600_[0x44];
    s16 mPhase;                     /* 0x644 */
    s16 mPhaseTime;                 /* 0x646 */
    s16 mFlags;                     /* 0x648 */
    s16 mFlags2;                    /* 0x64A */
    s16 mPitch;                     /* 0x64C  the bed's */
    TortureAct mAct;                /* 0x650 */
    s32 mTime;                      /* 0x654  of the act */
    s32 mPressTime;                 /* 0x658 */
    s32 mHideTime;                  /* 0x65C  frames until his body goes (above 0) or comes back (below) with first person */
    s16 mStep;                      /* 0x660  of the act, */
    s16 mCount;                     /* 0x662  and its counters */
    s16 mCount2;                    /* 0x664 */
    u8 x666_[2];
    s16 mLine;                      /* 0x668 */
    s16 x66a_;
    Vec4 mPlace;                    /* 0x66C  where he lies */
    Angles mLook;                   /* 0x67C  where he looks in first person */
    Pad* mPad;                      /* 0x684 */
    s32 mGiveUpScript;              /* 0x688  the script's "s" */
    s32 mEndScript;                 /* 0x68C  "e" */
    s32 mRoundScript;               /* 0x690  "a" */
    s32 mCurrentScript;             /* 0x694  "z": when the current comes */
    s32 mKind;                      /* 0x698  "c" */
    s32 x69c_;                      /* 0x69C  from a message */
    s32 mPressEnd;                  /* 0x6A0  mPressTime at the end */
    u8 x6a4_[0xC];
    LifeBar mTimeBar;               /* 0x6B0  how long the round still lasts */
    u8 x718_[8];
    LifeBar mLifeBar;               /* 0x720 */
    u16 mRound;                     /* 0x788 */
    u16 mRounds;                    /* 0x78A */
    u16 mRoundTimes[kTortureRounds];/* 0x78C  frames */
    u16 mRoundPains[kTortureRounds];/* 0x798  life lost in four seconds (a guess) */
    s32 mVoiceCount;                /* 0x7A4 */
    s32 mVoices[kTortureVoices];    /* 0x7A8 */
    s32 mTexts[kTortureVoices];     /* 0x7C8  their subtitles */
    Angles mViewFrom;               /* 0x7E8  the camera swings between the two; z: how far away it is */
    Angles mViewTo;                 /* 0x7F0 */
    Angles mView;                   /* 0x7F8  now */
    s16 mViewFrames[2];             /* 0x800  how long it takes, x and y */
    s32 mPointCount;                /* 0x804 */
    Vec4 mPoints[kTorturePoints];   /* 0x808 */
    void* x888_;                    /* 0x888  an actor while he hangs there */
    void* mFade;                    /* 0x88C  an actor */
    s32 mPictureTextures;           /* 0x890  see fn_7F0A82EC */
    void* mPicture;                 /* 0x894 */
    u8 x898_[4];
    Camera* mCamera;                /* 0x89C */
    s32 mLeaveScript;               /* 0x8A0  "i" */
    void* mSparks;                  /* 0x8A4  an actor */
    s32 mR1Held;                    /* 0x8A8  1: first person by the button */
    s32 mPressGap;                  /* 0x8AC  frames of the controller between two presses */
    s32 mPressedAt;                 /* 0x8B0 */
    s32 mPressState;                /* 0x8B4  0, 1: the first ones, 2: they are compared */
    s32 mEvenPresses;               /* 0x8B8 */
    s32 mIsCheating;                /* 0x8BC  1: so even can't be a finger */
    s32 mLater;                     /* 0x8C0  how often one came a bit late, */
    s32 mSooner;                    /* 0x8C4  and early */
    s32 mHum;                       /* 0x8C8  a sound */
    void* mOldSampled;              /* 0x8CC  a PADSamplingCallback */
    s32 mSamples;                   /* 0x8D0  how often the controllers were read */
    s32 mScream;                    /* 0x8D4  a voice */
    u8 x8d8_[8];
} Torture;
CHECK_OFFSETOF(Torture, mLighting, 0x47C);
CHECK_OFFSETOF(Torture, mTarget, 0x520);
CHECK_OFFSETOF(Torture, mPhase, 0x644);
CHECK_OFFSETOF(Torture, mLine, 0x668);
CHECK_OFFSETOF(Torture, mPlace, 0x66C);
CHECK_OFFSETOF(Torture, mPad, 0x684);
CHECK_OFFSETOF(Torture, mTimeBar, 0x6B0);
CHECK_OFFSETOF(Torture, mLifeBar, 0x720);
CHECK_OFFSETOF(Torture, mRound, 0x788);
CHECK_OFFSETOF(Torture, mVoiceCount, 0x7A4);
CHECK_OFFSETOF(Torture, mViewFrom, 0x7E8);
CHECK_OFFSETOF(Torture, mPointCount, 0x804);
CHECK_OFFSETOF(Torture, x888_, 0x888);
CHECK_OFFSETOF(Torture, mCamera, 0x89C);
CHECK_OFFSETOF(Torture, mScream, 0x8D4);
CHECK_SIZEOF(Torture, 0x8E0);

extern Torture* gTorture;                                   /* 805594B0 */
extern s32 gTortureKind;                                    /* 805594B4  mPhase it began with; 1 once the bed turns */
extern s32 lbl_805594B8;                                    /* 1 while gTorture is there */

void* NewTorture(s32 name, s32 map);                        /* 7F0A4BD8 */
void fn_7F0A82EC(Torture* self);                            /* makes mPicture ("press the button", a guess), in the file after this one */
void fn_7F0A844C(Torture* self);                            /* hides it */

#endif
