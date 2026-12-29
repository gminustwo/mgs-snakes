#ifndef GAME_THROWNSMOKE_H
#define GAME_THROWNSMOKE_H

#include "Engine/Math.h"

/* Four puffs thrown up from a place, one behind the other, that the wind takes along. */
void* NewThrownSmoke(Vec4* place, Angles* turn);                    /* 7F1EB510 */
void* NewThrownSmokeSized(Vec4* place, Angles* turn, s32 size);     /* 7F1EB5C4  the other one's size is 10 */

#endif
