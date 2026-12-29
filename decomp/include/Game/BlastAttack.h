#ifndef GAME_BLASTATTACK_H
#define GAME_BLASTATTACK_H

#include "Engine/Math.h"

enum {                              /* what NewBlastAttack leaves out */
    kBlastNoNoise = 1,              /* nobody hears it */
    kBlastNoWater = 2,              /* no NewWaterBlast */
    kBlastSmall = 4,                /* only the first box, with all of the force */
    kBlastNoSound = 8
};

/* An explosion that hits for one frame: in a box of size, and in one of size2 that also adds x16 (see TargetDamage). kind: the number of
 * a bit of Target.mKind. */
void* NewBlastAttack(Vec4* place, s32 side, s32 size, s32 size2, s32 force, s32 x16, s32 kind, s32 flags);

#endif
