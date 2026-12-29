#ifndef GAME_REXMISSILETRAIL_H
#define GAME_REXMISSILETRAIL_H

#include "Engine/Math.h"

/* The smoke and the flame behind one of Rex's missiles. It follows at, whose z axis points ahead; message 0x4665DC01 puts it out. */
void* NewRexMissileTrail(Matrix* at);           /* 7F2D44C0 */

#endif
