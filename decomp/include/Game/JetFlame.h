#ifndef GAME_JETFLAME_H
#define GAME_JETFLAME_H

#include "Engine/Math.h"

/* An actor: the flame behind a missile, from one color to another (red in the highest byte). *state: below 2 it is small, when it goes from 1 to
   2 it flares up, 3: the end. */
void* fn_7F182B74(const Matrix* at, u8* state, u32 from, u32 to);

#endif
