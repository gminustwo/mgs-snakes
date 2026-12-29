#ifndef GAME_WATERFALL_H
#define GAME_WATERFALL_H

#include "Engine/Math.h"

/* Water that falls from a height: up to a few hundred drops on their way down, puffs of spray, and splashes where they hit the ground. */

/* For cutscenes (Game/SceneWaterfall.c). at isn't used: the water always comes from the world's origin, or from the matrix that message
   0x8000 brings. angles: how far the drops spread, 4096 is a full turn. color: red is the highest byte. */
void* NewSceneWaterfall(Matrix* at, s32 drops, const Vec4* angles, s32 color, f32 slowest, f32 fastest, f32 smallest, f32 largest,
                        f32 fall);                          /* 7F35F5F0 */

/* From a stage's script (Game/Waterfall.c). */
void* NewWaterfallScript(s32 name, s32 maps);               /* 7F361660 */
void WaterfallSoundUpdate(s32 voice, const Vec4* place, u8 volume, u8 less);       /* 7F36016C  how loud it is from the camera; percent */

#endif
