#ifndef GAME_LAMPFLARE_H
#define GAME_LAMPFLARE_H

#include "Engine/Math.h"

/* The spots that a lamp makes in the camera's lens while it shines towards it (what holds the lamp isn't known: 7F349558).
   from: only seen from less than 1.5 m away from there, or NULL. offset: the lamp's place on its matrix. size: half of the square that is
   looked at to know how much of the lamp is covered, 0: a point. zone: with hasZone, Snake has to be in the zone of that name. hidesAll:
   what goes when Snake isn't in his first view (a guess): 0: only the spots at and beyond the picture's middle. isOff: or NULL. */
void* fn_7F341278(Matrix* lamp, Vec4* from, Vec4* offset, s32 alpha, f32 size, s32 zone, s32 hasZone, s32 hidesAll, s32* isOff);

#endif
