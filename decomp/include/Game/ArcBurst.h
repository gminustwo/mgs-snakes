#ifndef GAME_ARCBURST_H
#define GAME_ARCBURST_H

#include "Engine/Math.h"

/* Electric arcs around a place, "count" times one after the other. points: three corners of what was hit, for the way away from it;
   they are looked at again each time. NULL: count is 0, or no memory */
void* NewArcBurst(Vec4* at, Vec4* points, s32 count);           /* 7F325BA8 */

#endif
