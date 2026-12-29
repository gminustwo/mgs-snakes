#ifndef GAME_SHOTTRACERS_H
#define GAME_SHOTTRACERS_H

#include "Engine/Math.h"

/* Up to 32 tracers that fly from one place, one more with each message 2. */
void* NewShotTracers(Matrix* at, s32 color);       /* 7F457AC8  at is read again for each */

#endif
