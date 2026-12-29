#ifndef GAME_BLASTPUFFS_H
#define GAME_BLASTPUFFS_H

#include "Engine/Math.h"

/* A jet of puffs that a blast or a shot throws out: 16 * count of them. from: where they begin, speed: how they fly, both seen from the matrix;
 * frames: how long new ones begin; fade: the greater, the longer one lasts; size, alpha: the most a new one may have. spread is only kept.
 * NULL: no memory. The kinds are named in the claymore's messages: "clay normal", "clay gray", "clay fire", "clay fire2". */
void* fn_7F26DC24(s32 count, Matrix* at, Vec4* from, Vec4* speed, s32 frames, f32 size, Vec4* spread, f32 alpha, s32 fade, s32 kind);
void* fn_7F26DDB0(s32 count, Matrix* at, Vec4* from, Vec4* speed, s32 frames, f32 size, Vec4* spread, f32 alpha, s32 fade);  /* brown, darkens */
void* fn_7F26DDD4(s32 count, Matrix* at, Vec4* from, Vec4* speed, s32 frames, f32 size, Vec4* spread, f32 alpha, s32 fade);  /* gray smoke */
void* fn_7F26DDF8(s32 count, Matrix* at, Vec4* from, Vec4* speed, s32 frames, f32 size, Vec4* spread, f32 alpha, s32 fade);  /* fire */
void* fn_7F26DE1C(s32 count, Matrix* at, Vec4* from, Vec4* speed, s32 frames, f32 size, Vec4* spread, f32 alpha, s32 fade);  /* another fire */
void* fn_7F26DE40(s32 count, Matrix* at, Vec4* from, Vec4* speed, s32 frames, f32 size, Vec4* spread, f32 alpha, s32 fade);  /* darker smoke */

#endif
