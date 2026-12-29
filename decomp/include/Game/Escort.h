#ifndef GAME_ESCORT_H
#define GAME_ESCORT_H

#include "Game/Control.h"

/* Somebody (Meryl or Otacon) who walks a patrol of the map while the player looks after him: he can be hurt and die (Game/Escort.c). One of
 * them is the one that enemies go for: the script says which. */

void* NewEscort(s32 name, s32 map);         /* 7F380B88 */
Vec4* fn_7F37E8A4(void);                    /* where he is, NULL: there is none */
Control* fn_7F37E8C8(void);                 /* the same as his control */

extern Vec4 lbl_805816FC;                   /* where his hips are, or were when he went; Game/JeepGarageDriver.c begins from it */

#endif
