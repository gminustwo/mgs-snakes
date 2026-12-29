#ifndef SDK_AXART_H
#define SDK_AXART_H

#include "Sdk/AX.h"
#include "Sdk/MIX.h"

/* The library over AX and MIX that moves a voice's volumes, pitch and place: a sound has a list of parts, each changes one of them. Every
   part begins with an ArtPart. Volumes are tenths of a decibel, pitch is in hundredths of a halftone, both in 65536ths. */

enum {
    kArt3D = 1,
    kArtPanning,
    kArtTime,
    kArtSource,
    kArtPitch,
    kArtPitchRamp,
    kArtPitchWave,
    kArtVolume,
    kArtVolumeA,
    kArtVolumeB,
    kArtVolumeRamp,
    kArtVolumeARamp,
    kArtVolumeBRamp,
    kArtVolumeWave,
    kArtVolumeAWave,
    kArtVolumeBWave,
    kArtLowPass
};

typedef struct ArtPart {
    struct ArtPart* mNext;          /* 0x0 */
    u32 mType;                      /* 0x4 */
} ArtPart;

typedef struct Art3D {
    ArtPart mPart;
    f32 mAngleX;                    /* 0x08 */
    f32 mAngleY;                    /* 0x0C */
    f32 mDistance;                  /* 0x10 */
    f32 mSpeed;                     /* 0x14 */
    u32 mChanged;                   /* 0x18 */
    u8 mPan;                        /* 0x1C  what comes of it */
    u8 mSpan;
    u8 mSource;
    u16 mDelayLeft, mDelayRight;    /* 0x20 */
    f32 mPitch;                     /* 0x24 */
    s32 mVolume;                    /* 0x28 */
} Art3D;
CHECK_SIZEOF(Art3D, 0x2C);

typedef struct ArtPanning {
    ArtPart mPart;
    u8 mPan, mSpan;                 /* 0x8 */
} ArtPanning;
CHECK_SIZEOF(ArtPanning, 0xC);

typedef struct ArtTime {
    ArtPart mPart;
    u16 mLeft, mRight;              /* 0x8 */
} ArtTime;

typedef struct ArtSource {
    ArtPart mPart;
    u8 mSource;                     /* 0x8 */
} ArtSource;

typedef struct ArtValue {
    ArtPart mPart;
    s32 mValue;                     /* 0x8 */
} ArtValue;
CHECK_SIZEOF(ArtValue, 0xC);

typedef struct ArtRamp {
    ArtPart mPart;
    s32 mStep;                      /* 0x08 */
    s32 mGoal;                      /* 0x0C */
    s32 mValue;                     /* 0x10 */
} ArtRamp;
CHECK_SIZEOF(ArtRamp, 0x14);

typedef struct Wave {
    f32* mTable;                    /* 0x00 */
    u32 mLength;                    /* 0x04 */
    f32 mStep;                      /* 0x08 */
    u32 mAt;                        /* 0x0C */
    f32 mPart;                      /* 0x10 */
    f32 mBefore, mAfter;            /* 0x14 */
    f32 mValue;                     /* 0x1C */
} Wave;
CHECK_SIZEOF(Wave, 0x20);

typedef struct ArtWave {
    ArtPart mPart;
    Wave mWave;                     /* 0x08 */
    s32 mDepth;                     /* 0x28 */
} ArtWave;
CHECK_SIZEOF(ArtWave, 0x2C);

typedef struct ArtLowPass {
    ArtPart mPart;
    u32 mBegins;                    /* 0x08 */
    u32 mTone;                      /* 0x0C  0 to 23, the last ones the darkest */
    u32 mChanged;                   /* 0x10 */
} ArtLowPass;

typedef struct ArtSound {
    struct ArtSound* mNext;         /* 0x00 */
    struct ArtSound* mBefore;       /* 0x04 */
    AXVoice* mVoice;                  /* 0x08 */
    f32 mRate;                      /* 0x0C  samples a second */
    ArtPart* mParts;                /* 0x10 */
} ArtSound;
CHECK_SIZEOF(ArtSound, 0x14);

extern ArtSound* gArtSounds;        /* 8020E598 */

void ArtRampStep(ArtRamp* ramp);
void ArtVolumeRampStep(ArtRamp* ramp);
void Art3DSetSpeedScale(f32 scale);
void Art3DSetDistanceScale(f32 scale);
void Art3DUpdate(Art3D* part);
f32 ArtPitchFactor(s32 cents);
void ArtInit(void);
void ArtUpdate(void);
void ArtSoundInit(ArtSound* sound, AXVoice* voice, u32 rate);
void ArtSoundAdd(ArtSound* sound);
void ArtSoundRemove(ArtSound* sound);
void Art3DInit(Art3D* part);
void ArtPanningInit(ArtPanning* part);
void ArtPitchInit(ArtValue* part);
void ArtVolumeAInit(ArtValue* part);
void ArtVolumeRampInit(ArtRamp* part);
void WaveStep(Wave* wave);
void ArtSoundUpdate(ArtSound* sound);
void ArtSoundAddPart(ArtSound* sound, ArtPart* part);
void ArtLowPassUpdate(ArtLowPass* part, AXVoice* voice);

#endif
