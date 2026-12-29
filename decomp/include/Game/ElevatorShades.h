#ifndef GAME_ELEVATORSHADES_H
#define GAME_ELEVATORSHADES_H

#include "Engine/Actor.h"
#include "Engine/ObjectDraw.h"

/* Three flat pictures far below an open elevator's platform (its shades on the ground, a guess), which come and go with the height that is
   left to top. matrix: the platform's. NULL: no memory */
void* fn_7F3444BC(Matrix* matrix, Vec4* top);

#endif
