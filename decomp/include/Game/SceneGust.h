#ifndef GAME_SCENEGUST_H
#define GAME_SCENEGUST_H

#include "Engine/Math.h"

/* A gust of smoke over the ground in a cutscene. It blows along z of a matrix, but always level, and is made of two parts. Colors: red in
   the lowest byte, alpha in the highest. */

/* 7F3D5040  a row of puffs of fog that shoots along the ground. frames: the thing keeps frames / 5 */
void* NewGustFog(const Matrix* at, s32 count, s32 frames, s32 color, s32 fadeColor);

/* 7F3D5F18  a cloud of smoke, that far from the matrix */
void* NewGustSmoke(const Matrix* at, s32 count, s32 frames, s32 color, s32 fadeColor, f32 distance);
void GustSmokeRestart(void* gust, const Matrix* at);        /* 7F3D6114 */

/* 7F3D637C  both; message 0 begins it, each time again. The last number is passed, but not used */
void* NewSceneGust(const Matrix* at, s32 color, s32 fadeColor, s32 frames, f32 distance, f32 unused);

#endif
