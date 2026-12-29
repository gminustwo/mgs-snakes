#ifndef GAME_PUFFSPRAY_H
#define GAME_PUFFSPRAY_H

#include "Engine/Math.h"

/* A burst of 64 puffs from a place, with 48 finer ones the other way (Game/FineSpray.c); for the cutscenes. */
void* NewPuffSpray(const Matrix* at, s32 color, f32 size, f32 life);       /* 7F45861C  alpha in the highest byte; life: 0 to 1. Begins when it gets its place (message 0x8000) */

#endif
