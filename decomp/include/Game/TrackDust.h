#ifndef GAME_TRACKDUST_H
#define GAME_TRACKDUST_H

#include "Engine/Math.h"

/* Dust behind the tank's tracks. */

void* NewTrackDust(Vec4* at, f32 size);     /* 7F034794  size: how far around the place, to one side */
void ExplodeAt(Vec4* at);                   /* 7F03484C  an explosion as the tank's (a guess) */

#endif
