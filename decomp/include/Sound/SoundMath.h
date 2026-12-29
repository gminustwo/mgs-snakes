#ifndef SOUND_SOUNDMATH_H
#define SOUND_SOUNDMATH_H

#include "types.h"

void fn_80051E24(s32 r3, s32 first, s32 second);
void fn_80051E88(void);
u32 fn_80051ED0(u32 distance, u32 near, u32 far, u32 percent);
s32 fn_80051F14(u32 distance, u32 reach, u8 curve);     /* curve: 1 to 7, 0: always full */
s32 fn_800520D8(s32 percent);                           /* another way than fn_80052050: louder between 0 and 50 (tenths of a decibel) */

#endif
