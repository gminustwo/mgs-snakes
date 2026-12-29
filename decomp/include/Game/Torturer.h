#ifndef GAME_TORTURER_H
#define GAME_TORTURER_H

#include "Engine/Actor.h"
#include "Game/Body.h"
#include "Game/Camera.h"
#include "Game/Control.h"

/* Ocelot beside the torture machine (Game/Torturer.c): he walks from point to point, talks, and works the machine. Snake's side is
 * Game/Torture.c. That it is Ocelot is a guess: his models are only known by their hashes. */

enum { kTorturerLines = 27, kTorturerScripts = 12 };

/* Torturer.mFlags */
enum {
    kTorturerArrived = 1,
    kTorturerSaid = 2,                /* a line has ended */
    kTorturerMoved = 4,               /* a motion has */
    kTorturerSpeaks = 0x10,
    kTorturerWalks = 0x20,
    kTorturerWorks = 0x200,           /* he works the machine, with mLine (a guess) */
    kTorturerPlaced = 0x400           /* the scene is over, he goes to mPlace (a guess); the script's "f" sets it */
};

/* One of the messages that he sends when their time comes. */
typedef struct TorturerStep {
    s16 mTime;                      /* 0x0  -1: when one of mFlags is set */
    s32 mWhat;                      /* 0x4 */
    s32 mValue;                     /* 0x8 */
    s32 mFlags;                     /* 0xC */
} TorturerStep;
CHECK_SIZEOF(TorturerStep, 0x10);

typedef struct Torturer {
    ActorListEnd mActor;            /* 0x000 */
    Control mControl;               /* 0x020 */
    u8 x100_[0xB0];
    Body mBody;                     /* 0x1B0 */
    u8 x1dc_[0x1F8];
    Lighting mLighting;             /* 0x3D4 */
    void* x454_;                    /* 0x454  an actor */
    s32 mPointCount;                /* 0x458 */
    Vec4 mPoints[16];               /* 0x45C */
    Vec4* mGoal;                    /* 0x55C  one of them */
    s32 x560_;
    Angles x564_;                   /* 0x564  y: how fast he falls */
    s32 mEndScript;                 /* 0x56C */
    s32 mLineCount;                 /* 0x570 */
    s32 mVoices[kTorturerLines];      /* 0x574 */
    s32 mTexts[kTorturerLines];       /* 0x5E0  their subtitles */
    u8 x64c_[4];
    s32 mKind;                      /* 0x650  the script's "c" */
    s32 mPhase;                     /* 0x654 */
    s32 mFlags;                     /* 0x658 */
    u64 mTime;                      /* 0x660  in the phase */
    u64 x668_;                      /* 0x668 */
    u64 mWorkTime;                  /* 0x670 */
    s32 x678_;                      /* 0x678 */
    s32 mStepCount;                 /* 0x67C */
    s32 mStepsDone;                 /* 0x680 */
    TorturerStep* mSteps;             /* 0x684  the next one */
    s16 x688_;
    s16 x68a_;
    s16 mWorkStep;                  /* 0x68C */
    u8 x68e_[6];
    s32 mScripts[kTorturerScripts];   /* 0x694 */
    Vec4 mPlace;                    /* 0x6C4  where he is put at the end, */
    Angles mPlaceAngles;            /* 0x6D4  how he stands there */
    s16 mPlaceMotion;               /* 0x6DC */
    s16 mPlaceValue;                /* 0x6DE */
    Camera* mCamera;                /* 0x6E0 */
    void* mHair;                    /* 0x6E4  an actor */
    u8 x6e8_[8];
} Torturer;
CHECK_OFFSETOF(Torturer, mLighting, 0x3D4);
CHECK_OFFSETOF(Torturer, mGoal, 0x55C);
CHECK_OFFSETOF(Torturer, mTexts, 0x5E0);
CHECK_OFFSETOF(Torturer, mTime, 0x660);
CHECK_OFFSETOF(Torturer, mWorkStep, 0x68C);
CHECK_OFFSETOF(Torturer, mPlace, 0x6C4);
CHECK_OFFSETOF(Torturer, mCamera, 0x6E0);
CHECK_SIZEOF(Torturer, 0x6F0);

extern Torturer* gTorturer;                       /* 805594A8 */

void* NewTorturer(s32 name, s32 map);                  /* 7F0A3180 */
void fn_7F0A2920(Torturer* self);                      /* reads the messages about his camera, from the file before this one */

#endif
