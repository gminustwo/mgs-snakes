#ifndef GAME_SCENEBULLET_H
#define GAME_SCENEBULLET_H

#include "Engine/Math.h"

/* The shots of cutscenes. The bullet is the game's (Game/Bullet.h), a little older. */

/* flags, side and the others: as NewBullet's */
void* NewSceneBullet(const Matrix* gun, s32 flags, s32 side, s32 size, s32 force, s32 range, s32 speed, s32 weapon, s32 ricochets);      /* 7F1A3DC8 */
void* SceneBulletFire(const Matrix* gun, s32 ricochets);            /* 7F1A3E90 */

/* Guns that shoot when the scene says so. */
void* NewSceneGun(const Matrix* at);                                /* 7F1A2F14 */
void fn_7F2666C8(s32 kind, Matrix* at, s32 r5, s32 r6);             /* the flash of one of fourteen guns (a guess: 7F260174 and others) */
void* NewScenePartGun(Matrix* part, s32 kind, s32 r5, s32 r6);      /* 7F1A3F80  the flash alone; kind 0 to 13, the other two are given to what makes it */

#endif
