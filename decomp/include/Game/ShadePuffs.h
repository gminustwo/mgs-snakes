#ifndef GAME_SHADEPUFFS_H
#define GAME_SHADEPUFFS_H

#include "Engine/Actor.h"
#include "Engine/Prim.h"

/* Messages of the actors in Game/ShadePuffs.c and Game/ShadeBeam.c. The first value is not looked at. */
enum {
    kShadeShow = 0,                 /* puffs: how many, size, last size (1/100 mm), life. Beam: width, length (1/100 mm), life */
    kShadeHide = 1,
    kShadePlace = 0x8000            /* a matrix */
};

/* color: alpha is the highest byte, red the lowest; points: how many vertices at least */
void* NewShadePuffs(Matrix* matrix, s32 points, s32 color);         /* 7F3E20CC */
void* NewShadeBeam(Matrix* matrix, s32 points, s32 color);          /* 7F3E2E00 */

#endif
