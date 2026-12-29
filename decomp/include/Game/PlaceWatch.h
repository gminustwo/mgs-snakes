#ifndef GAME_PLACEWATCH_H
#define GAME_PLACEWATCH_H

#include "types.h"

/* What Game/PlaceWatch.c finds out about Snake's place. */

extern s32 lbl_80555F78;            /* 1, 2: he came from below or above (a guess); nobody sets that any more */
extern s32 lbl_80555F7C;            /* which of the maps it is; 0: none */
extern u16 lbl_80555F80[4];         /* the maps */

#endif
