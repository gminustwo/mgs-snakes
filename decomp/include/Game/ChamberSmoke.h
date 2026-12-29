#ifndef GAME_CHAMBERSMOKE_H
#define GAME_CHAMBERSMOKE_H

#include "Engine/Math.h"

/* The smoke that comes out of a gun with a case. velocity: mm a frame, at first. */
void* NewChamberSmoke(Vec4* at, Vec4* velocity, s32 kind, f32 size);                        /* 7F268764  one puff; kind 1: it grows more slowly, 2: it stays */
void* NewChamberSmokes(Matrix* at, Vec4* velocity, s32 frames, f32 size, f32 alpha);        /* 7F269300  three; frames: until they fade */

#endif
