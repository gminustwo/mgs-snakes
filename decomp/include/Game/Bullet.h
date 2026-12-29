#ifndef GAME_BULLET_H
#define GAME_BULLET_H

#include "Engine/Math.h"

/* Shots: a line that goes on every frame until it meets something. */

/* What a wall is made of, for HitEffect (Game/HitEffects.h): the top 4 bits of its kinds. */
s32 WallMaterial(s32 kinds);                                                                    /* 7F0910B8 */
struct ControlWall;
void WallNormal(Vec4* to, const struct ControlWall* wall);                                      /* 7F0910C0  not of length 1 */

/* side: Target.mSide, weapon: a target's kind, range and speed: millimeters (a frame), ricochets: how often it goes on from a wall */
void* NewBullet(Matrix* gun, s32 flags, s32 side, u32 size, s32 force, u32 range, u32 speed, s32 weapon, s32 ricochets);    /* 7F090F84 */
void* fn_7F09104C(Matrix* gun, s32 ricochets, s32 force, s32 speed);                            /* Ocelot's */

void fn_7F2568E4(s32 weapon);                                                                   /* keeps it as a byte */

extern s32 lbl_8055779C;            /* counted for Ocelot: misses since the last hit, */
extern s32 lbl_805577A0;            /* hits, */
extern s32 lbl_805577A4;            /* and misses */

/* Game/SceneBullet.c, whose bullet is the same as far as these look, uses them too. */
struct Bullet;
void BulletHitEffect(struct Bullet* bullet);                                                    /* 7F08FF4C */
void BulletHitEffect2(struct Bullet* bullet);                                                   /* 7F08FE84 */

#endif
