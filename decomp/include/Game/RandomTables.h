#ifndef GAME_RANDOMTABLES_H
#define GAME_RANDOMTABLES_H

#include "Engine/Math.h"

/* Random numbers by the hundred: copied out of a table of 4096 that is made once, from a random place on. fn_7F1C77B0 (Game/Effects.h) does it
 * for -1 up to 1. */

void Vec4sScale(Vec4* to, const Vec4* from, s32 count, f32 scale);      /* 7F1C7530 */
void RandomFill01(f32* to, s32 count);                                  /* 7F1C76EC  0 up to 1; not more than 4096 */

#endif
