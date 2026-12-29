#ifndef GAME_GUNSPOT_H
#define GAME_GUNSPOT_H

#include "Engine/Math.h"

/* The light of a gun's lamp, an actor. at: the gun's matrix, followed from then on; color: red in the lowest byte; the cosines of two
   angles, and how far it goes (guesses). NULL: no memory */
void* fn_7F2D0694(Matrix* at, u32 color, f32 inner, f32 outer, f32 range);

#endif
