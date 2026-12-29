#ifndef GAME_AFTERIMAGE_H
#define GAME_AFTERIMAGE_H

#include "Game/Body.h"

/* Copies of a figure where it just was. parts: bits, those of its parts that are drawn. *state: 0: none, 1: as the figure, 2: shown even
   if it isn't. more: how many more groups of three follow, each a frame behind. */
void* fn_7F2CE9A0(Body* body, u64 parts, s32* state);
void* fn_7F2CE9D0(Object* object, Vec4* pose, u64 parts, s32* state, s32 more);

#endif
