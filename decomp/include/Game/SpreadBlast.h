#ifndef GAME_SPREADBLAST_H
#define GAME_SPREADBLAST_H

#include "Engine/Math.h"

/* The messages of the actor that NewSpreadBlast makes. */
enum {
    kBlastStart = 0,                /* s32[6]: ?, how long (300 a second), how big (100 is usual), how wide (degrees), streaks, how fast */
    kBlastStop = 1,
    kBlastPlace = 0x8000            /* a matrix */
};

void* NewSpreadBlast(const Matrix* place, u32 color);       /* 7F3EF0D0  red in the lowest byte, then green, blue, how solid (0x80: fully) */

#endif
