#ifndef GAME_DROPFOUNTAIN_H
#define GAME_DROPFOUNTAIN_H

#include "Engine/Math.h"

/* Drops of water thrown up in a ring around a place, until a message ends it.
 * matrix: the place, looked at every frame; pieces: groups of eight drops; perFrame: how many are thrown at most;
 * from inner to outer: the ring; then a size and what is added to it at random, the same for the speed outwards and up;
 * gravity: 1 is the earth's; color: 0xRRGGBB.. */
void* NewDropFountain(s32 name, Matrix* matrix, s32 pieces, s32 perFrame, f32 inner, f32 outer, s32 r7, s32 r8, f32 size, f32 moreSize,
                      f32 gravity, s32 color, f32 speed, f32 moreSpeed, f32 rise, f32 moreRise);     /* 7F36342C */

#endif
