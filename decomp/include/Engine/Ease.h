#ifndef ENGINE_EASE_H
#define ENGINE_EASE_H

#include "types.h"

/* Moving a value closer to another one, once per frame. By 2, 4 ...: it goes that part of the way. A step is how far it goes at most.
 * In: it is there after that many frames (count them down to 1). Angles are 4096 a turn and go the short way round. */

s32 EaseBy2(s32 from, s32 to);                                      /* 7F3C9798 */
s32 EaseBy4(s32 from, s32 to);                                      /* 7F3C97E4  the last ones by 1 at a time */
s32 EaseBy8(s32 from, s32 to);                                      /* 7F3C9844 */
s32 EaseBy16(s32 from, s32 to);                                     /* 7F3C98A4 */
s32 EaseBy32(s32 from, s32 to);                                     /* 7F3C9904 */
s32 AngleNear(s32 angle, s32 to);                                   /* 7F3C9964  the same angle, at most half a turn from the other */
s32 ClampAround(s32 value, s32 middle, s32 range);                  /* 7F3C99A8 */
s32 AngleClampAround(s32 angle, s32 middle, s32 range);             /* 7F3C99F0 */
s32 EaseStep(s32 from, s32 to, s32 step);                           /* 7F3C9A2C */
s32 EaseIn(s32 from, s32 to, s32 frames);                           /* 7F3C9A7C  frames up to 15 */

f32 EaseFBy2(f32 from, f32 to);                                     /* 7F3C9AE0 */
f32 EaseFBy4(f32 from, f32 to);                                     /* 7F3C9B14 */
f32 EaseFBy8(f32 from, f32 to);                                     /* 7F3C9B48 */
f32 EaseFBy16(f32 from, f32 to);                                    /* 7F3C9B7C */
f32 EaseFBy(f32 from, f32 to, f32 part);                            /* 7F3C9BB0 */
f32 ClampFAround(f32 value, f32 middle, f32 range);                 /* 7F3C9BE0 */
f32 EaseFStep(f32 from, f32 to, f32 step);                          /* 7F3C9C28 */
f32 EaseFIn(f32 from, f32 to, s32 frames);                          /* 7F3C9C80 */

s32 EaseAngleBy2(s32 from, s32 to);                                 /* 7F3C9CE8 */
s32 EaseAngleBy4(s32 from, s32 to);                                 /* 7F3C9D3C */
s32 EaseAngleBy8(s32 from, s32 to);                                 /* 7F3C9D90 */
s32 EaseAngleBy16(s32 from, s32 to);                                /* 7F3C9DE4 */
s32 EaseAngleStep(s32 from, s32 to, s32 step);                      /* 7F3C9E38 */
s32 EaseAngleIn(s32 from, s32 to, s32 frames);                      /* 7F3C9E94  frames up to 15 */

/* The same for several values in a row: s16, or f32 where the name has an F. */
void EaseAllBy8(void* values, const void* to, s32 count);             /* 7F3C9EF0 */
void EaseFAllBy2(void* values, const void* to, s32 count);            /* 7F3C9F44 */
void EaseFAllBy4(void* values, const void* to, s32 count);            /* 7F3C9F98 */
void EaseFAllBy8(void* values, const void* to, s32 count);            /* 7F3C9FEC */
void EaseFAllBy16(void* values, const void* to, s32 count);           /* 7F3CA040 */
void EaseFAllBy(void* values, const void* to, s32 count, f32 part);   /* 7F3CA094 */
void ClampFAllAround(void* values, const void* middle, const void* range, s32 count);      /* 7F3CA100 */
void EaseFAllIn(void* values, const void* to, s32 frames, s32 count); /* 7F3CA160 */
void EaseAnglesBy2(void* angles, const void* to, s32 count);          /* 7F3CA1BC */
void EaseAnglesBy4(void* angles, const void* to, s32 count);          /* 7F3CA210 */
void EaseAnglesBy8(void* angles, const void* to, s32 count);          /* 7F3CA264 */
void EaseAnglesBy16(void* angles, const void* to, s32 count);         /* 7F3CA2B8 */
void EaseAnglesBy32(void* angles, const void* to, s32 count);         /* 7F3CA30C */
void EaseAnglesStep(void* angles, const void* to, s32 count, s32 step);                   /* 7F3CA394 */
void EaseAnglesIn(void* angles, const void* to, s32 frames, s32 count);                   /* 7F3CA3F0 */
void EaseAnglesInExactly(void* angles, const void* to, s32 frames, s32 count);            /* 7F3CA474  in floats, for any number of frames */

#endif
