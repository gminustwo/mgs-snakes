#ifndef SOUND_VOICE_H
#define SOUND_VOICE_H

#include "Engine/Math.h"
#include "Sdk/OS.h"

/* what fn_80051688 and its like do */
enum {
    kSoundsNothing,
    kSoundsStop,
    kSoundsFadeOut,                 /* in so many frames */
    kSoundsPause,
    kSoundsGoOn = 5,
    kSoundsSetGroup,
    kSoundsLastTime,                /* they repeat no more */
    kSoundsFadeTo,                  /* a volume */
    kSoundsFadeBack,                /* their own volume */
    kSoundsSetPercent,
    kSoundsSetLine,
    kSoundsCount,                   /* only tells how many there are */
    kSoundsHold,                    /* the whole game stops, */
    kSoundsGoOnAll                  /* and goes on */
};

/* which of them */
enum { kSoundsRepeating = 1, kSoundsOnce = 2, kSoundsStreams = 4 };

/* Streamed sounds: speech. A started one is known by a number, 0: none. */

/* Speaks at a place. sound: its number; x: 0x22 for speech; flags, less: bits of the voice, the last ones are taken away. The unnamed
   ones are 0 in most calls. */
s32 fn_800501FC(u16 sound, u8 volume, const Vec4* at, s32 reach, u8 r7, u8 curve, u8 group, u16 owner, u32 flags, u32 less);
s32 fn_800502C8(u8 volume, u8 group, u32 flags, u32 less, OSMessageQueue* queue);       /* one that the game fills itself */
s32 fn_80050360(u16 sound, u16 second, u32* playing, u32* secondPlaying, u8 volume, u8 secondVolume, u8 group, u8 secondGroup, u16 owner,
                u32 flags, u32 less);               /* two that begin together; whether they could */
s32 fn_80051D14(void);                              /* no stream is fading out before it stops */
s32 fn_800511E8(s32 count, const s32* list);        /* one of them, by chance */
s32 fn_80051828(s32 action, s32 value, s32 kinds);  /* as fn_80051548, for the sounds of banks that repeat */
void fn_80050B54(s32 voice, u8 frames);             /* it stops after so long */
void fn_80051168(s32 voice, s32 level);             /* its volume, from fn_80052050 (a guess) */
void fn_80051130(s32 voice, u8 percent);            /* another volume of it (a guess) */
s32 fn_80051C34(u32 sound);                         /* how long a sound of a voice is, in frames (a guess) */
void fn_80051A5C(s32 voice);                        /* one that was started with flags 1 begins (a guess) */
s32 fn_80051BB0(u32 voice, u16 number, u16 sound);  /* it still plays; voice 0: any with these numbers */
s32 fn_80051AF0(s32 voice, s32 r4);                 /* how far it is, in milliseconds */
s32 fn_800569E4(void);                              /* not 0: the time of a stream is that of its sound (a guess) */
void fn_80050B98(u8 frames);                        /* all of them stop */
s32 fn_800518D4(s32 number, s32 group, s32 kinds, s32 keep);
s32 fn_80051AA0(s32 voice);                         /* one that was started with flags 1 can begin (a guess) */
s32 fn_800516D4(s32 first, s32 last, s32 r5, s32 r6, s32 volume, s32 r8);          /* changes all that play with these numbers (a guess); how many */
/* Acts on all that play in some groups, or, with NULL and 255, in all groups but those of "others". action: as for fn_80051688, 2 stops them. */
s32 fn_80051548(const u8* groups, u32 count, const u8* others, u32 otherCount, s32 action, s32 value, s32 percent, s32 kinds);
s32 fn_80051784(s32 sound, s32 r4, s32 frames, s32 r6, s32 r7);             /* fades one in (a guess) */

f32 fn_80051D98(f32 x0, f32 y0, f32 z0, f32 x1, f32 y1, f32 z1);           /* how far apart two places are (a guess) */
Vec4* SnakePlace(void);                            /* a place, or NULL: where it is heard from (a guess); not the driver's */

/* Five functions of the game that the driver calls (Game/SoundRules.c). */
void fn_80051D5C(s32 (*isAllowed)(void));
void fn_80051D68(s32 (*kind)(u32 sound));
void fn_80051D74(void (*limits)(u32 sound, s32* most, s32* rank, s32 flags));
void fn_80051D80(void (*update)(void));
void fn_80051D8C(Vec4* (*ear)(void));               /* where Snake hears from (a guess), or NULL */

#endif
