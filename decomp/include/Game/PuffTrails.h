#ifndef GAME_PUFFTRAILS_H
#define GAME_PUFFTRAILS_H

#include "Engine/Math.h"

/* What moves with a matrix and leaves clouds of puffs behind (Game/FirePuffTrail.c, Game/SmokePuffTrail.c). Off until message 0. */
void* NewFirePuffTrail(Matrix* at);                         /* 7F413350 */
void* NewSmokePuffTrail(Matrix* at);                        /* 7F413AF0 */

#endif
