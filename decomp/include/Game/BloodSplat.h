#ifndef GAME_BLOODSPLAT_H
#define GAME_BLOODSPLAT_H

#include "Engine/Math.h"

/* 7F40E144  One picture that shows up from one corner to the opposite one, flat (z) before the place, along its x. color, follows, shines: as in
 * Game/BloodStreak.h; kind: 0 to 7, which picture. It is a kite with its tip at the place, height mm across where it is width mm away, and
 * ends height / 2 behind that; frames: until all of it is seen. */
void* NewBloodSplat(Matrix* matrix, u32 color, s32 kind, s32 follows, s32 shines, f32 width, f32 height, f32 frames);

#endif
