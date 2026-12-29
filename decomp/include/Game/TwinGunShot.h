#ifndef GAME_TWINGUNSHOT_H
#define GAME_TWINGUNSHOT_H

#include "Engine/Math.h"

/* The shots of a pair of guns with three barrels each, 1.7 m to both sides of a middle. Whose they are isn't known: Game/Bullet.h has the
 * same, for everybody's guns. */

/* side: Target.mSide, weapon: a target's kind, range and speed: millimeters (a frame) */
void* NewTwinGunShot(Matrix* gun, s32 flags, s32 side, u32 size, s32 force, u32 range, u32 speed, s32 weapon);     /* 7F2D76C8 */
void* fn_7F2D7790(const Matrix* at, s32 isRight, s32 barrel);
void* fn_7F2D78E4(const Matrix* at, s32 isRight, s32 barrel);        /* no HexTiles where it hits */

#endif
