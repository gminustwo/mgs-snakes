#ifndef GAME_LASERGUN_H
#define GAME_LASERGUN_H

#include "Game/Body.h"

/* A gun with a laser sight, held by a figure that owns it (Game/LaserGun.c). */
typedef struct LaserGun LaserGun;

/* muzzle: the part of its owner that the gun flashes at; model: its name. The rest is only kept. */
LaserGun* NewLaserGun(Matrix* muzzle, Matrix* r4, Matrix* r5, s32 r6, s32 r7, s32 r8, s32 model);       /* 7F068E34 */
void LaserGunShow(LaserGun* self, s32 on);                      /* 7F0695F8  its laser */
void LaserGunAttach(LaserGun* self, Body* owner);               /* 7F069648  hangs it on part 6 */

#endif
