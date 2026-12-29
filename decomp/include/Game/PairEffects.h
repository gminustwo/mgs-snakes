#ifndef GAME_PAIREFFECTS_H
#define GAME_PAIREFFECTS_H

#include "Engine/Math.h"

/* Effects of the cutscenes and the smaller ones they are made of. Lives and times count 300 to a second, like the scenes' messages (a guess
   from the 5 that each frame adds). A color has red in its lowest byte and the alpha in its highest. */

/* the scene's own: each does what its messages say and makes the others */
void* NewShockTrail(const Matrix* at, const Vec4* offset, f32 life, f32 step);                  /* 7F44E0D0  Game/ShockTrail.c */
void* NewSceneBolt(const Matrix* at, const Vec4* offset);                                       /* 7F44FFE8  Game/SceneBolt.c */

/* the parts; NULL: no memory */
void* NewSpiralPuffs(const Matrix* at, s32 life, f32 size, u32 color);                          /* 7F44D24C */
void* NewRingPuffs(const Matrix* at, s32 life, f32 size, f32 height, u32 color);                /* 7F44D980 */
void* NewDustBlast(const Matrix* at, s32 life, f32 size, f32 height, u32 color);                /* 7F44E8B0 */
void* NewBolt(const Matrix* at, const Vec4* to, s32 count, f32 bend, f32 width, f32 wait, f32 life, u32 color);     /* 7F44F470 */
void* NewBoltFlash(const Matrix* at, f32 size, f32 life, u32 color);                            /* 7F44F858 */
void* NewBoltSparks(const Matrix* at, s32 count, s32 texture, f32 reach, f32 size, f32 life, u32 color);            /* 7F4504B4 */

#endif
