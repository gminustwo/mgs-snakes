#ifndef GAME_BLOODPOOL_H
#define GAME_BLOODPOOL_H

#include "Engine/Math.h"

/* A round stain that spreads on the ground. fn_7F1E1F58, the pool of blood below somebody who falls, is in Game/Effects.h. */
void* NewBloodPoolAtSnake(s32 name, s32 script);        /* 7F1E2090  a script's: "l": frames; stays dark to the end */
/* Flat, wherever that is, in all maps. color: red the highest byte, how dark the lowest; 0: a yellow one */
void* fn_7F1E21D0(Vec4* at, s32 frames, s32 color, s32 steams, f32 size);

#endif
