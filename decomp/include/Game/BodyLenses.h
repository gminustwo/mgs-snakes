#ifndef GAME_BODYLENSES_H
#define GAME_BODYLENSES_H

#include "Game/Body.h"

/* The picture bends where a body goes through a level plane (a water surface: a guess). NULL: no body or no memory.
   Messages: 0 turns it on, 1 off, 2 the plane's height in mm, 3 the size in percent. */
void* NewBodyLenses(Body* body);                        /* 7F41ABE0 */

#endif
