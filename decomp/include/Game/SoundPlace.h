#ifndef GAME_SOUNDPLACE_H
#define GAME_SOUNDPLACE_H

#include "Engine/Math.h"

/* Starting sounds: a code is the volume (0 to 63) << 18 and the sound's number; with a kind in its top byte it is a command. How they are
   heard at a place: kind 0 usual, 1 loud, 2 only in first person, 5 only while aiming. */

/* How a sound of its own ranges fades: up to four distances, with the volume before the first and then at each. */
typedef struct SoundCurve {
    s32 mDistances[4];              /* 0x00  -1: not used */
    s32 mVolumes[5];                /* 0x10  0 to 63, 255: not used */
} SoundCurve;
CHECK_SIZEOF(SoundCurve, 0x24);

typedef struct SoundRange {
    s32 mCount;                     /* 0x00 */
    f32 mCosFront, mCosBack;        /* 0x04 */
    SoundCurve mFront, mBack;       /* 0x0C */
    f32 x54_;                       /* 0x54  1 */
} SoundRange;
CHECK_SIZEOF(SoundRange, 0x58);

s32 MusicPlaying(void);                                                 /* 7F0105F4  its code, 0: none */
void SoundShiftDistances(const Vec4* at, const s32* from, s32* to, s32 count);      /* 7F010604 */
void SoundCommandNow(s32 code);                                         /* 7F011604  music as well */
void SoundSend(s32 code, const Vec4* at);                               /* 7F01163C */
void SoundPlay(s32 pan, s32 volume, s32 sound);                         /* 7F011698 */
s32 SoundCode(s32 pan, s32 volume, s32 sound);                          /* 7F0116C0 */
void SoundPlayAlways(s32 volume, s32 sound);                            /* 7F0116DC */
s32 SoundPanAt(const Vec4* at, s32 kind);                               /* 7F011710  always the middle */
s32 SoundVolumeAt(const Vec4* at, s32 kind);                            /* 7F011718 */
void SoundLevelByRanges(const Vec4* at, s32* volume, s32* pan, struct SoundRange* const* ranges);   /* 7F011750 */
void SoundPlayAt(s32 sound, const Vec4* at, s32 kind);                  /* 7F0117B8 */
void SoundPlayFrom(s32 pan, s32 volume, s32 sound, const Vec4* at);     /* 7F011814 */
s32 SoundStartWith(s32 sound, s32 volume, const Vec4* at, s32 r6, s32 r7); /* 7F011848 */
s32 SoundStartAt(s32 sound, const Vec4* at, s32 kind, s32 r6, s32 r7);  /* 7F0118D8 */
void SoundPlayScaled(s32 sound, const Vec4* at, s32 kind, f32 scale);   /* 7F011940 */
void SoundCommandAt(s32 sound, const Vec4* at, s32 kind);               /* 7F0119E0 */
void SoundPlayFull(const Vec4* at, s32 sound);                          /* 7F011A44 */
void SoundPlayVolume(const Vec4* at, s32 sound, s32 volume);            /* 7F011A74 */
void SoundPlayByRanges(s32 sound, const Vec4* at, struct SoundRange* const* ranges);    /* 7F011AA8 */
void SoundAdjust(s32 which, s32 pan, s32 volume);                       /* 7F011B0C */
void SoundAdjustAt(s32 which, const Vec4* at, s32 kind);                /* 7F011B44 */
u8 SoundVolumePercent(u8 volume, u8 share);                             /* 7F011FD4  0-63 to percent, and that share of it */
void SoundTablesInit(void);                                             /* 7F011B9C */
s32 SoundScript(void);                                                  /* 7F011DBC */

#endif
