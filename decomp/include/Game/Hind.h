#ifndef GAME_HIND_H
#define GAME_HIND_H

#include "Game/Body.h"
#include "Game/Control.h"

/* The Hind, the helicopter Liquid flies. It has several actors, one for each place where it is met (HindAttack, HindPatrol). */

enum { kHindBones = 41 };

/* Something it owns that is told every frame to do its work (a guess). */
typedef struct HindThing {
    u8 x00_[0x44];
    s32 mFlags;                     /* 0x44  0x10000 is set each frame */
} HindThing;

/* Turns the gun, half of what is left each frame, and shoots. yawBone and pitchBone: the entries of turns and the parts that turn. pitchBone's
   part also is the muzzle, whose place goes to muzzle unless that is NULL. Spread: more in harder play. 1: it didn't shoot. */
s32 HindGunAim(Body* body, Control* control, Vec4* target, Angles* turns, f32 scale, f32 r6, f32 speed, f32 r9, s32 isShooting, Vec4* muzzle,
               s32 yawBone, s32 pitchBone, s32 spread);           /* 7F0761B0 */
void HindBoneAngles(Vec4* to, const Angles* from, s32 count);               /* 7F076A74  4096 a turn to radians */
void* NewHindAttack(s32 name, s32 map);                                     /* 7F074C40 */
void* NewHindPatrol(s32 name, s32 map);                                     /* 7F0772A4 */

#endif
