#ifndef GAME_BLOODSOURCE_H
#define GAME_BLOODSOURCE_H

#include "Engine/Math.h"

/* 7F4103B8  Blood on a flat thing at a place, as its messages say; NULL when the game shows no blood. Messages:
 *   0 {.., length, spread}: spots (Game/BloodSpatter.h), more of them for a larger place, 1 {.., width, length, time}: streaks
 *   (Game/BloodStreak.h), 2 {.., width, height, time, kind}: one picture (Game/BloodSplat.h); time: 1/300 s
 *   3 {.., r, g, b, half of alpha}: the color of the next ones, 4, 5: they do, don't follow the place, 6, 7: they darken, they shine,
 *   0x8000 a matrix: another place */
void* NewBloodSource(const Matrix* at);

#endif
