#ifndef GAME_DIZZYSTARS_H
#define GAME_DIZZYSTARS_H

#include "Engine/Math.h"

/* Three stars that go round over the head of somebody who is unconscious. Message 0 with 0, 1, 2 says that he is about to wake up: they
 * fly off one after the other, 2 the first. at: the head, maps: where they are drawn; both are looked at in every frame. */
void* NewDizzyStars(Matrix* at, s32* maps);
void* NewDizzyStarsAbove(Matrix* at, s32* maps);    /* not in front of the head, but right above it */
void* NewDizzyStarsAt(s32 name, s32 map);           /* a script's, option p: the place */

#endif
