#ifndef GAME_SNAKEHANDS_H
#define GAME_SNAKEHANDS_H

#include "types.h"

/* What Snake holds, once a frame: which weapon was fired, and in which views it is seen. fn_7F2568E4 (Game/Bullet.h) says that one was. */

void* fn_7F256880(void);            /* the actor; NULL: no memory */
void fn_7F2568F0(void);             /* no weapon was fired */

#endif
