#ifndef GAME_GLOWDROPS_H
#define GAME_GLOWDROPS_H

#include "Engine/Math.h"

/* The messages of the actor that lets drops fall. */
enum {
    kDropsAdd = 0,                  /* one more, where it is now */
    kDropsClear = 1,                /* all of them go */
    kDropsPlace = 0x8000            /* a matrix */
};

void* NewGlowDrops(Matrix* place, u32 color, f32 size, f32 floor);          /* 7F3F80B0  floor: the height at which they burst */

#endif
