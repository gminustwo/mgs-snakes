#ifndef GAME_GROUNDPRINTS_H
#define GAME_GROUNDPRINTS_H

#include "Game/Body.h"
#include "Game/Control.h"

/* Prints on the ground behind somebody who walks or a tank that drives (Game/GroundPrints.c). fn_7F1F5448 makes them; it is declared with the
   other effects, in Game/Effects.h, as fn_7F1F5544 and fn_7F1F5558 are. */

typedef struct GroundPrints GroundPrints;

void fn_7F1F541C(GroundPrints* self, Vec4* offset);         /* where a print lies, seen from the part that makes it */
void fn_7F1F5440(GroundPrints* self, s32 always);           /* 1: whatever the ground is */

#endif
