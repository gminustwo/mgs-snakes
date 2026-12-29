#ifndef GAME_WISP_H
#define GAME_WISP_H

#include "Engine/Math.h"

/* A string of sprites that creeps about on a disc like a worm of light. It is told by messages when to show and where the disc is. */

enum {
    kWispHide = 0,
    kWispShow = 1,
    kWispColor1 = 2,                /* red, green, blue: of the sprites of one kind */
    kWispColor2 = 3,                /*                   and of the other */
    kWispPlace = 0x8000             /* a matrix */
};

void* NewWisp(const Matrix* at, f32 radius, f32 size);              /* 7F451228 */

#endif
