#ifndef GAME_CODECFACE_H
#define GAME_CODECFACE_H

#include "Engine/Actor.h"
#include "Engine/DrawCall.h"
#include "Engine/Light.h"
#include "Engine/Math.h"
#include "Game/Picture.h"
#include "Sdk/OS.h"

/* One of the two faces on the codec's screen (Game/CodecFace.c): a picture in a frame, with pictures of the eyes and the mouth on top. What
 * is left of the PlayStation's face, a model that turned and spoke, is still set here and there but does nothing. The names are guesses. */

enum { kCodecFaces = 2 };           /* 0: the left one, 1: the right one */

/* A face as it speaks. */
typedef struct FaceLook {
    s32 mTexture;                   /* 0x00  also its name */
    s32 mEyes[3];                   /* 0x04  0: as in the face */
    s32 mMouths[3];                 /* 0x10 */
    u8 mEyesX, mEyesY;              /* 0x1C  where in the face, whose size is 104 x 178 here */
    u8 mEyesWidth, mEyesHeight;     /* 0x1E */
    u8 mMouthX, mMouthY;            /* 0x20 */
    u8 mMouthWidth, mMouthHeight;   /* 0x22 */
} FaceLook;
CHECK_SIZEOF(FaceLook, 0x24);

typedef struct FaceStep {
    s32 mTexture;                   /* 0x0  0: a command */
    s16 mFrames;                    /* 0x4  or 0: a sound, 1: all again */
    s16 mFade;                      /* 0x6  frames; or the sound, or how often (255: forever) */
} FaceStep;
CHECK_SIZEOF(FaceStep, 0x8);

/* Pictures one after the other. */
typedef struct FaceMovie {
    s32 mName;                      /* 0x0 */
    s32 mCount;                     /* 0x4 */
    FaceStep* mSteps;               /* 0x8 */
} FaceMovie;

enum { kFaceLook, kFaceMovie };

typedef struct FaceEntry {
    s32 mKind;                      /* 0x0 */
    union {
        FaceLook mLook;             /* 0x4 */
        FaceMovie mMovie;           /* 0x4 */
    } mData;
} FaceEntry;
CHECK_SIZEOF(FaceEntry, 0x28);

enum {
    kFaceNone,
    kFaceSpeaks,                    /* a FaceLook */
    kFacePlays,                     /* a FaceMovie */
    kFaceNoise,                     /* only noise */
    kFaceStands                     /* nobody sets it here */
};

typedef struct FaceState {
    s16 mMode;                      /* 0x00  kFaceNone.. */
    u16 mPerson;                    /* 0x02  whose voice moves the mouth */
    s16 mOpen;                      /* 0x04  how far the frame is open: from 5 on up and down as well */
    s16 mOpenStep;                  /* 0x06  what is added in a frame; 0: it is open */
    s16 mStep;                      /* 0x08  of the movie */
    s16 mFade;                      /* 0x0A  frames until only the new picture is there */
    s16 mFadeLength;                /* 0x0C */
    s16 mTime;                      /* 0x0E  frames until the next step, or how far the blinking is */
    s16 mMouth;                     /* 0x10  1 to 3; or how often the movie runs again */
    void* mShown;                   /* 0x14  a FaceLook or a FaceMovie */
    s32 mIsOn;                      /* 0x18 */
} FaceState;
CHECK_SIZEOF(FaceState, 0x1C);

typedef struct CodecFace {
    Actor mActor;                   /* 0x0000 */
    u8 x0030_[0x40];
    f32 x0070_[4][4];               /* 0x0070 */
    u8 x00b0_[0x40];
    Lighting mLighting;             /* 0x00F0 */
    Vec4 mTurns[64];                /* 0x0170  a quaternion for each of the model's bones (a guess) */
    u8 x0570_[0x34];
    s32 x05a4_;
    s32 mSide;                      /* 0x05A8 */
    s32 x05ac_, x05b0_, x05b4_;     /* 0x05AC */
    void* mMemory;                  /* 0x05B8 */
    DrawCall* mDrawCall;            /* 0x05BC */
    Picture* x05c0_;                /* 0x05C0  not shown */
    Picture* x05c4_[2];             /* 0x05C4  on it */
    Picture* mBack;                 /* 0x05CC  the box behind the face */
    Picture* mFrame[8];             /* 0x05D0  four corners, then the edges */
    Picture* mBefore;               /* 0x05F0  the picture that goes, or noise */
    Picture* mNow;                  /* 0x05F4 */
    Picture* mEyes;                 /* 0x05F8 */
    Picture* mMouth;                /* 0x05FC */
    Picture* mLine;                 /* 0x0600  the bright line that runs down */
    Picture* mBar;                  /* 0x0604  the wide pale one */
    FaceEntry* mEntries;            /* 0x0608  of the person who speaks */
    GXTexObj mNoise;                /* 0x060C  see CodecFaceMakeNoise */
    GXTlutObj mNoisePalette;        /* 0x062C */
    u8 x0638_[8];
    u16 mNoiseColors[256];          /* 0x0640 */
    FaceState mState;               /* 0x0840 */
    s32 mSetBefore;                 /* 0x085C  of textures; -1: none */
    s32 mSet;                       /* 0x0860 */
    u32 mTexture;                   /* 0x0864  what mNow shows */
    s32 mFrameSet;                  /* 0x0868 */
    s32 mEntryCount;                /* 0x086C */
    void* x0870_;                   /* 0x0870  an actor */
    f32 mRadius;                    /* 0x0874  how loud it is, or its size (a guess) */
    f32 x0878_, x087c_, x0880_, x0884_, x0888_;
    f32 x088c_, x0890_;
    f32 x0894_, x0898_, x089c_, x08a0_, x08a4_, x08a8_, x08ac_, x08b0_;
    f32 x08b4_, x08b8_, x08bc_;
    f32 x08c0_, x08c4_, x08c8_, x08cc_, x08d0_;
    s32 x08d4_;
    u8 x08d8_[4];
    s32 x08dc_;
    s32 x08e0_;                     /* 0x08E0  4: it goes */
    u8 x08e4_[0x28];
    s32 x090c_;
    u8 x0910_[4];
    s32 x0914_, x0918_, x091c_;     /* 0x0914 */
    u8 x0920_;
    s32 x0924_, x0928_;
    void* mMotion;                  /* 0x092C  a file of the kind 'r' */
    u8 x0930_[4];
    s32 x0934_;
    s32 x0938_, x093c_;             /* 0x0938  from the file's header */
    void* x0940_;                   /* 0x0940  its three parts */
    void* x0944_;
    void* x0948_;
    s32 x094c_, x0950_;
    f32 x0954_;
    s32 x0958_;
    s32 x095c_[5];
    s32 x0970_;
    u8 x0974_[0x6AC];
    s8 mFlag80 : 1;                 /* 0x1020 */
    s8 : 3;
    s8 mFlag08 : 1;
    s8 mFlag04 : 1;
    s8 mFlag02 : 1;
    s8 mFlag01 : 1;
    u8 x1021_[0x1F];
} CodecFace;
CHECK_OFFSETOF(CodecFace, mLighting, 0xF0);
CHECK_OFFSETOF(CodecFace, mSide, 0x5A8);
CHECK_OFFSETOF(CodecFace, mEntries, 0x608);
CHECK_OFFSETOF(CodecFace, mState, 0x840);
CHECK_OFFSETOF(CodecFace, mRadius, 0x874);
CHECK_OFFSETOF(CodecFace, x08d0_, 0x8D0);
CHECK_OFFSETOF(CodecFace, x0918_, 0x918);
CHECK_OFFSETOF(CodecFace, x0970_, 0x970);
CHECK_SIZEOF(CodecFace, 0x1040);

/* Another picture for a side, when its actor comes to it. texture kFaceNoiseName: noise. "tells": the codec is told then (fn_7F18E980). */
enum { kFaceNoiseName = 0x1932CC };
void fn_7F19D5AC(s32 side, s32 person, s32 texture, s32 fade, s32 tells);

void fn_7F19ED94(s32 side, s32 on);
void fn_7F19EDC0(s32 side, s32 r4);
void fn_7F19EE00(s32 side, s32 on);
void fn_7F19EE2C(s32 side, s32 name);
s32 fn_7F19EEF0(s32 side);                                  /* these with a result: -1: that side has no face */
s32 fn_7F19EF30(s32 side, s32 on);
s32 fn_7F19EF68(s32 side, f32 f1, f32 f2, f32 f3, f32 f4, f32 f5, f32 f6);
s32 fn_7F19EFE0(s32 side, f32 f1, f32 f2, f32 f3, f32 f4, f32 f5);
s32 fn_7F19F00C(s32 side, s32 r4, s32 r5);
void fn_7F19F1D4(s32 side, s32 r4, s32 r5, s32 r6, s32 r7, s32 r8, s32 r9);     /* empty */
void fn_7F19F1D8(void);                                     /* the codec opens: its own channels are drawn, the game's not */
void fn_7F19F27C(void);                                     /* it closes */
void fn_7F19F300(CodecFace* self);
s32 fn_7F19F338(CodecFace* self);                           /* 1 */
s32 fn_7F19F4A8(s32 side, f32 x, f32 y, f32 z);             /* where the light comes from */
s32 fn_7F19F510(s32 side, s32 r, s32 g, s32 b);             /* its color */
s32 fn_7F19F588(s32 side, s32 r, s32 g, s32 b);             /* the light from everywhere */
void fn_7F19F600(s32 side, s32 r4, s32 r5);
/* the one that is there already, or a new one */
void* fn_7F1A02F4(s32 r3, s32 r4, s32 side, s32 texture, s32 person);

extern OSSemaphore gCodecSemaphores[kCodecFaces];           /* 805746B0  one for each side's requests */

#endif
