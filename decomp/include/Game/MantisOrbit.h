#ifndef GAME_MANTISORBIT_H
#define GAME_MANTISORBIT_H

#include "types.h"

/* One of the things of Psycho Mantis's room circles around Snake. */
void* NewMantisOrbit(void);         /* 7F05CB58  NULL: it does already */
extern s32 gMantisOrbit;            /* 80558E28  1: it is there; below 0: it shall go */

#endif
