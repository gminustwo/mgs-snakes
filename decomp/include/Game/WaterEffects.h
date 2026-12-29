#ifndef GAME_WATEREFFECTS_H
#define GAME_WATEREFFECTS_H

#include "Engine/Math.h"

/* What an explosion in the water makes. The small ones for steps (fn_7F1D0654, fn_7F1D1614) are in Game/Effects.h. */

enum { kWaterColumnSlots = 16 };

void* NewWaterColumn(Vec4* at, s32 shown, f32 radius, f32 height);              /* 7F1CFF2C  shown: bits, which of its two skins */
void* NewGasBurst(const Vec4* at, s32 frames, f32 size);                        /* 7F1D0E4C  puffs of smoke or spray */

/* The columns there are now, for whoever wants to know. */
extern s32 gWaterColumnUsed[kWaterColumnSlots];                                 /* 80575D6C */
extern Vec4 gWaterColumnPlaces[kWaterColumnSlots];                              /* 80575DAC */

#endif
