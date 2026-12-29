#ifndef GAME_SHIELDMARKS_H
#define GAME_SHIELDMARKS_H

#include "Game/Body.h"

/* What bullets and blood leave on the clear shields that some guards carry ("shl_acr"), and how such a shield breaks. A shield's x points
   away from its bearer, y up. */

void* NewShieldMarks(void);                                 /* 7F1FD430  there is only one, for all shields */
void ShieldMarksClear(Body* shield, s32 isWhole);           /* 7F1FCB24  takes all its marks away; isWhole 0: and it breaks */
void ShieldStain(Body* shield, s32 part);                   /* 7F1FCD70  blood; part: where the man was hit, some have their own stain */
void ShieldStainAll(Body* shield);                          /* 7F1FCFC0  blood in eight places */
void ShieldHit(Body* shield, Vec4* at);                     /* 7F1FD004  a bullet's mark, with its sound */

void* NewShieldBreak(Body* shield);                         /* 7F1FBD20  Game/ShieldBreak.c */

#endif
