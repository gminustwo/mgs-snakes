#ifndef GAME_BLOODSCREEN_H
#define GAME_BLOODSCREEN_H

#include "Engine/Math.h"

/* Drops of blood on the first view's picture. fn_7F1E2AD8, which adds one, is in Game/Effects.h. */
void* NewBloodScreen(void);     /* 7F1E2D4C  the actor. 1, not a pointer: the game shows no blood */

#endif
