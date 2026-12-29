#ifndef GAME_VIEWRANGE_H
#define GAME_VIEWRANGE_H

#include "types.h"

/* How far the camera sees, and the fog's range, for a cutscene. Neither makes an actor: both return NULL. */
void* fn_7F19D144(f32 a, f32 b);
void* fn_7F19D160(f32 a, f32 b, f32 nearest, f32 farthest);     /* the same, and the range */

#endif
