#ifndef GAME_BLOOD_H
#define GAME_BLOOD_H

#include "Engine/Math.h"

/* Blood that flies from a wound and what it leaves behind. fn_7F1E50F0, which starts it, is in Game/Effects.h. */

/* Game/BloodDrops.c: 32 drops that fall, for a quarter of a second. One that comes near the first view leaves a spot there. */
void* fn_7F1E579C(const Vec4* at, const Angles* angles, s32 map);

/* Game/BloodStains.c: the stains on the ground, 80 for the whole stage. place: for guards to find (Game/Spots.h), -1: they don't */
void fn_7F1E6358(Vec4* at, Angles* angles, s32 frames, f32 size, s32 place);
void* fn_7F1E65EC(s32 name, s32 script);                 /* the actor; neither is used */

/* Game/BloodTrails.c: rows of eight stains along a wall or on the ground, 64 rows. Looks for a surface that way. Game/SceneEffects.c calls
   it with other arguments (a matrix and two numbers) */
void fn_7F1E8728(const Vec4* at, Angles* angles, s32 map);
void* fn_7F1E8E44(s32 name, s32 script);                 /* the actor; neither is used */

void* NewBloodSpurt(Vec4* position, Angles* rotation, Vec* velocity);   /* 7F25D5C0  a piece that flies off with a trail behind it */

#endif
