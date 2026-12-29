#ifndef GAME_FIGUREPUSH_H
#define GAME_FIGUREPUSH_H

#include "Engine/Math.h"

/* Keeps a point that far away from everybody in the map; seen from above, for heights between a figure's feet and head. 1: it was moved. */
s32 FiguresPush(Vec4* to, Vec4* from, f32 distance);        /* 7F0F99F0 */

#endif
