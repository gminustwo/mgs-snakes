#ifndef GAME_WATERENTRY_H
#define GAME_WATERENTRY_H

#include "Engine/Math.h"

/* The two effects that a stage with water puts here (guesses), NULL: none. */
extern void* (*lbl_80580974)(Vec4* at, f32 f1, f32 f2, s32 r4);         /* a splash */
extern void* (*lbl_8058096C)(Vec4* at, s32 side, s32 near, s32 far, s32 force, s32 r8, s32 kind, s32 flags);     /* an explosion below the
    water; the arguments are fn_7F23ADAC's */

s32 WaterEntry(Vec4* from, Vec4* step, f32 radius, f32 height);         /* 7F23A52C  1: it fell into the water in this step; f1, f2: the splash's */

#endif
