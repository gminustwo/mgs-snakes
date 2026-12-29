#ifndef GAME_DROPPEDMAGAZINE_H
#define GAME_DROPPEDMAGAZINE_H

#include "Engine/Light.h"

/* A gun's empty magazine falls to the ground. 32 at a time at most. kind: 0 to 11, which model; set: the maps it is in. */
void* NewDroppedMagazine(Matrix* at, s32 kind, Lighting* lighting, s32 set);        /* 7F26BA7C */

#endif
