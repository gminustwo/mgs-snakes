#ifndef GAME_GUNFLASH_H
#define GAME_GUNFLASH_H

#include "Engine/Math.h"

/* The pictures that a shot's flash is made of. The guns' own functions (7F2600FC to 7F2666C8) put them together. */

/* A row of sprites with one of four pictures, for one frame. points: seen from the matrix; a size and a gray for each */
void* NewGunFlash(s32 count, Matrix* at, Vec4* points, f32* sizes, u8* grays);                          /* 7F266B20 */
/* Red and brown puffs all around the muzzle, for four frames. */
void* NewGunFlashPuffs(Matrix* at);                                                                     /* 7F2670A0 */
/* The bigger flash, for two frames. */
void* NewMuzzleFlash(Matrix* at);                                                                       /* 7F2675F8 */
/* The row of sprites again, but it fades and goes with the time that scenes slow down. step: each one is that much farther up than the last */
void* NewGunFlashSlow(s32 count, Matrix* at, Vec4* point, f32* sizes, u8* grays, f32 step);              /* 7F267BD4 */

#endif
