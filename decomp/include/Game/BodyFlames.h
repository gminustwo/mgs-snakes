#ifndef GAME_BODYFLAMES_H
#define GAME_BODYFLAMES_H

#include "Game/Body.h"

/* Flames on a body (a guess, from their colors and the way they rise): sprites that begin at random places along its limbs. */

enum {
    kBodyFlamesSpread = 0,          /* frames: they begin at the head (a guess: part 2) and spread */
    kBodyFlamesHide = 1,
    kBodyFlamesShow = 2,
    kBodyFlamesStop = 3,            /* no new ones */
    kBodyFlamesColor = 4,           /* two colors, red first; the sprites get something between them */
    kBodyFlamesSize = 5             /* least width and height, greatest width and height */
};

/* What they are given is overwritten at once by a table of the file's (a mistake, it seems). */
void* NewBodyFlames(Body* body, f32 rate, f32 life);                    /* 7F452A04 */

#endif
