#ifndef GAME_RISINGPUFFS_H
#define GAME_RISINGPUFFS_H

#include "Engine/Math.h"

/* Six puffs of smoke that rise from a place one after the other, sway and drift with the wind, until their owner turns them off. Color: red is
   the lowest byte, alpha the highest. size: 1 for 500 mm. spread: how far from the place they may begin. isDark: they darken what is behind. */
void* NewRisingPuffs(const Matrix* place, u32 color, s32 isDark, f32 size, f32 spread);     /* 7F404954 */

s32 fn_7F403CD8(void);              /* does nothing, returns 0; Game/SceneStarts.c calls it */

enum {                              /* its messages */
    kPuffsColor = 3,                /* a list of numbers; from the second one on red, green, blue and half the alpha */
    kPuffsOn = 4,
    kPuffsOff = 5                   /* no new ones */
};

#endif
