#ifndef SOUND_PLAYING_H
#define SOUND_PLAYING_H

#include "Engine/Math.h"

struct Camera;

/* Sounds that go on until they are stopped. A started one is known by a number, 0: none. The meanings are read from their callers. */

u16 fn_8004F994(u16 sound, u16 r4, u8* volume, u16* pair, u8* level);      /* the number the sound library knows it by; what it writes to may
                                                                                   be NULL. pair: the second half of one in stereo, or 0 */
s32 fn_80050158(u16 sound, u8 volume, const Vec4* place, u8 group, u16 owner, s32 flags);   /* starts it */
void fn_800506B8(s32 playing, s32 level, s32 frames);                           /* its volume (level: from fn_80052050) */
void fn_800510DC(s32 playing, const Vec4* place);
void fn_80051688(s32 playing, s32 action, s32 value, s32 percent);              /* kSoundsStop and the others of Sound/Voice.h; value: frames,
                                                                                   or what is set */
s32 fn_8004FFC4(u16 sound, u8 volume, const Vec4* place, s32 reach, u8 r7, u8 curve, u8 group, u16 owner, s32 flags);  /* starts one that gets
                                                                                   lower with the distance; reach: how far it is heard */
s32 fn_80050098(u16 sound, u8 volume, f32 x, f32 y, u8 group, u16 owner, s32 flags);                                  /* or at an angle */
void fn_8004FF78(u16 sound, u8 volume);                                         /* or for the Codec's faces (a guess) */
void fn_800511A4(s32 playing, u8 frames);                                       /* until what its flags say happens, at least 1 */
s32 fn_80052050(s32 percent);                                                   /* a volume in tenths of a decibel (a guess) */
void fn_7F397048(s32 playing, s32 other, u8 level, s32 percent);                 /* the volume of both, or of one and 0; percent -1: as speech has it (a guess) */
void fn_7F3972D4(f32 view[3][4], const struct Camera* camera);                  /* from where streams are heard (a guess); NULL, NULL: nowhere */
void fn_800510B4(f32 view[3][4], const struct Camera* camera);                  /* the same: fn_7F3972D4 only calls it */
s32 SoundCommand(s32 code, const Vec4* at);                                     /* 7F39735C  see Game/SoundPlace.c for the codes; returns 0 */
s32 SoundStart(s32 code, const Vec4* at, s32 kind, s32 flags);                  /* 7F3970EC  what plays, or 0 */
void fn_7F396E64(void);                                                         /* once, at the start */
void fn_7F396F08(s32 bank);                                                     /* loads the stage's sounds */
void fn_7F396F84(s32 bank);                                                     /* loads those that every stage has */
s32 fn_7F39701C(void);                                                          /* the volume of speech, in percent */
void fn_7F39702C(s32 percent);
void fn_7F397FE8(s32 r3);                                                       /* a value that no one reads */
s32 fn_7F3980DC(void);                                                          /* a value that a stage's script sets, -1: none */
u16 fn_7F398194(u16 sound);                                                     /* the sound that a script put in its place */
u16 fn_7F3981E8(u16 sound, s32* priority);                                      /* the line of speech for a sound, 0: none */
void fn_8004EEAC(u32 size);                                                     /* once, at the start; size: for the tables of all banks */
void fn_8004F318(s32 bank, s32 r4);                                             /* loads a bank of sounds */
s32 fn_8004F500(void);                                                          /* drops the last one; -1: there is none */
void fn_8004F038(s32 mode, s32 set, s32 use);                                     /* 1: one speaker, 2: two, 4: surround (a guess) */

#endif
