#ifndef GAME_WADING_H
#define GAME_WADING_H

#include "Engine/Math.h"

/* What is seen and heard where something goes into the water, comes out or lands in it. Only the place's x and z count, the height is
   the water's. The sounds of the first ones keep off each other for some frames. */
void WaterSplash(Vec4* at);                         /* 7F1D78C0 */
void WaterSplashLarge(Vec4* at);                    /* 7F1D7D04 */
void WaterSplashSized(Vec4* at, f32 f1, f32 f2);    /* 7F1D7DF4 */
void WaterSplashSmall(Vec4* at);                    /* 7F1D7EF8 */
void* NewWading(s32 name);                          /* 7F1D84E4  made by a script: watches who the option 'n' names */

#endif
