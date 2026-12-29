#ifndef GAME_SMOKETHREAD_H
#define GAME_SMOKETHREAD_H

#include "Engine/Math.h"

/* A thin thread of smoke behind the matrix for life frames. count: points that it bends at, up to 16. Color: red is the lowest byte, alpha the
   highest. */
void* NewSmokeThread(Matrix* matrix, s32 life, s32 count, u32 color);   /* 7F408DDC */

#endif
