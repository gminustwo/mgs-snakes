#ifndef GAME_BOUNCINGPIECE_H
#define GAME_BOUNCINGPIECE_H

#include "Engine/Math.h"

/* A model that is thrown, bounces off walls and floors and stays where it comes to rest. bounce: the part of its speed that is left after
 * each; life: in frames, -1: forever. */
void* NewBouncingPiece(const Vec4* position, const Angles* rotation, const Vec4* velocity, s32 model, s32 life, f32 bounce);     /* 7F1F83C4 */

#endif
