#ifndef GAME_TANKGRENADE_H
#define GAME_TANKGRENADE_H

#include "Engine/Prim.h"
#include "Game/Walls.h"

/* What a grenade does in the fight with the tank, called by the grenade's file. */

typedef struct Thrown {
    Vec4 mPlace;                    /* 0x00 */
    Vec4 mStep;                     /* 0x10  added every frame */
} Thrown;

enum {                              /* what is known about a throw, kept by the grenade */
    kThrownSeen = 1,                /* decided whether it is helped */
    kThrownHelped = 2,              /* it flies into the hatch */
    kThrownHitMan = 4,
    kThrownIn = 8                   /* it goes with the hatch */
};

s32 TankGrenadeGravity(void);                                               /* 7F02BDB8 */
/* 1: it lies on the tank. part: 0 or on which one, local: where on it */
s32 TankGrenadeUpdate(Thrown* at, s32 unused, s16* flags, s32* part, Vec4* local);      /* 7F02BDD8 */
s32 TankGrenadeHitMan(Vec4* at, s16* flags);                                /* 7F02CA5C */

/* A trail of four strips behind something that flies. */
Prim* GrenadeTrailNew(Matrix* at);                                          /* 7F02CBEC */
void GrenadeTrailUpdate(Prim* prim, Matrix* matrix, Vec4* offsets, f32 grows);          /* 7F02CCF4  0: it only gets shorter */

#endif
