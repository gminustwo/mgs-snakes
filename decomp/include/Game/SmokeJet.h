#ifndef GAME_SMOKEJET_H
#define GAME_SMOKEJET_H

#include "Engine/Math.h"

/* Smoke that starts at a matrix for some frames, along its y. offset: in the matrix's directions; speed: y is how fast the puffs sink, z how
 * fast they start; spread: how far around the place. Each returns the actor. */
void* fn_7F2600FC(s32 count, Matrix* at, Vec4* offset, Vec4* speed, s32 frames, f32 size, Vec4* spread, f32 alpha);
/* This one gets darker. */
void* fn_7F260124(s32 count, Matrix* at, Vec4* offset, Vec4* speed, s32 frames, f32 size, Vec4* spread, f32 alpha);
/* The same, but NULL when there is much smoke already. */
void* fn_7F26014C(s32 count, Matrix* at, Vec4* offset, Vec4* speed, s32 frames, f32 size, Vec4* spread, f32 alpha);

#endif
