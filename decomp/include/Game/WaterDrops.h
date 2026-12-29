#ifndef GAME_WATERDROPS_H
#define GAME_WATERDROPS_H

#include "types.h"

/* Drops of water on the camera's glass: they bend the picture behind them. (The game's own name: SnowWaterDropsOnCamera.) */

void* NewWaterDrops(s32 name, s32 script);              /* 7F1A5D44  20 drops; neither is used. NULL: no memory */
void* NewWaterDropsFromScript(s32 name, s32 script);    /* 7F1A5E04  option 'n': how many */
/* 7F1A55B8  one there, in pixels, if one is free. width and height (the callers give 1.5) are not looked at; their names are guesses */
void WaterDropAdd(s32 x, s32 y, s32 life, f32 width, f32 height);

#endif
