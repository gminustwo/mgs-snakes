#ifndef SOUND_SOUNDS_H
#define SOUND_SOUNDS_H

#include "Engine/Math.h"
#include "Sdk/AXArt.h"
#include "Sdk/OS.h"
#include "Sdk/SP.h"

/* What plays: 64 places, each with a sound of a bank or a stream (sd_sound.c). For the callers see Voice.h and Playing.h; this is for the
   sound files themselves. A sound is known by a number whose low six bits are its place. */

/* One voice of the console's sound chip with all that changes it. A sound of a bank has one, a stream one or two. */
typedef struct SoundVoice {
    AXVoice* mVoice;                  /* 0x00  NULL: none */
    SPEntry* mEntry;                /* 0x04  what it plays */
    volatile u32 mFlags;            /* 0x08 */
    ArtSound mArt;                  /* 0x0C */
    Art3D m3D;                      /* 0x20  by angle and distance, or */
    ArtPanning mPanning;            /* 0x4C  in the middle */
    ArtValue mPitch;                /* 0x58 */
    ArtRamp mFade;                  /* 0x64  a volume that moves */
    ArtRamp mFadeToo;               /* 0x78 */
    ArtValue mEcho;                 /* 0x8C  how much goes to the reverb */
} SoundVoice;
CHECK_SIZEOF(SoundVoice, 0x98);

enum {
    kVoiceArt = 1,                  /* mArt is in the list of what is updated */
    kVoicePaused = 2,
    kVoiceStart = 4,                /* asked for: to begin, */
    kVoiceStop = 8,                 /* to stop, */
    kVoicePause = 0x10,             /* to wait */
    kVoice3D = 0x20                 /* has no place yet */
};

/* Sound::mFlags. What begins a sound (fn_800501FC, SoundStart) passes them on. */
enum {
    kSoundWaits = 1,                /* a stream: gets ready and waits for fn_80051A5C */
    kSoundEnds = 2,                 /* after mFrames, */
    kSoundRests = 4,                /* or it only gives its voice back */
    kSoundPlaced = 8,               /* its direction comes from mPlace, */
    kSoundOnce = 0x10,              /* a stream (a guess) */
    kSoundFar = 0x20,               /* and so does its volume */
    kSoundChosen = 0x40,            /* a shared one that may have a stream now */
    kSoundStream = 0x80,
    kSoundShared = 0x200,           /* two at a time play; the others go on without a sound */
    kSoundAngles = 0x400,           /* its direction is mAngleX and mAngleY */
    kSoundHeld = 0x800,             /* it begins when mFrames is over */
    kSoundPauses = 0x1000,
    kSoundKept = 0x2000,            /* not stopped with all the others */
    kSoundLastTime = 0x8000,        /* it is not to repeat any more; 0x4000 is set with it */
    kSoundLinked = 0x10000,         /* one of two that begin together */
    kSoundFromGame = 0x20000,       /* the game fills mQueue's requests */
    kSoundIn3D = 0x40000,
    kSoundStopped = 0x80000         /* the whole game waits, and this one with it */
};

typedef struct Sound {
    u32 mId;                        /* 0x00 */
    u32 mStream;                    /* 0x04  0: the sound is one of a bank */
    SoundVoice mVoice;              /* 0x08  a stream has its own */
    OSMessageQueue* mQueue;         /* 0xA0  the game's, for a stream that it fills itself */
    Vec mPlace;                     /* 0xA4 */
    u32 mFlags;                     /* 0xB0 */
    u32 mReach;                     /* 0xB4  how far it is heard */
    s32 mLevel;                     /* 0xB8  tenths of a decibel, from the distance */
    f32 mAngleX, mAngleY;           /* 0xBC */
    u16 mNumber;                    /* 0xC4 */
    u16 mPair;                      /* 0xC6  the number of the stream that belongs to it */
    u16 mOwner;                     /* 0xC8 */
    u16 mLine;                      /* 0xCA */
    u8 mPercent;                    /* 0xCC */
    u8 xcd_;
    u8 mCurve;                      /* 0xCE  how it gets lower with the distance */
    u8 mGroup;                      /* 0xCF */
    u8 mUsed;                       /* 0xD0 */
    u8 mFrames;                     /* 0xD1  until what mFlags says happens */
} Sound;
CHECK_SIZEOF(Sound, 0xD4);
CHECK_OFFSETOF(Sound, mFlags, 0xB0);

#define kSounds 64

extern Sound gSounds[kSounds];                                      /* 8020E5C0 */
extern s32 (*gSoundsAllowed)(void);                                 /* 8020E5AC */
extern s32 (*gSoundKind)(u32 sound);                                /* 8020E5B0  1: the plain file, else the one with an L */

s32 fn_8004F028(void);                                              /* the speakers, as fn_8004F038 takes them */
void fn_8004F594(AXVoice* voice);                                   /* for AXAcquireVoice: another one took it */
void fn_8004EAC8(SoundVoice* voice, u32 flag);                      /* asks for one of kVoiceStart to kVoicePause, 0: for none */
void fn_8004F5D8(SoundVoice* voice, u32 rate, s32 in3D);            /* puts together what changes it */
s32 fn_8004F270(char* path, s32 change);                            /* the file's number on the disk, also looked for in "shared" */
void fn_800505A4(SoundVoice* voice, s32 level, s32 frames, s32 second); /* its volume from now on, in that many frames */
void fn_80050638(Sound* sound, SoundVoice** first, SoundVoice** second);    /* its voices, or NULL */
void fn_80050734(SoundVoice* voice);                                /* frees it */
void fn_80050A88(Sound* sound, s32 level, u8 frames, u32 flag);     /* fades it, then does what the flag says */
s32 fn_80051974(Sound* sound);                                      /* starts its stream; whether it could */

#endif
