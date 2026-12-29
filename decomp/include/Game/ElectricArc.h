#ifndef GAME_ELECTRICARC_H
#define GAME_ELECTRICARC_H

#include "Engine/Math.h"

/* An electric arc for some frames. It ends on a wall within "reach" of "to", or in the air. width 0: a hundredth of its length; spreads: its
 * second and third strip part from the first. Both places are looked at in every frame. NULL: no memory */
void* fn_7F209DA0(Vec4* from, Vec4* to, s32 reach, s32 width, s32 spreads, s32 frames);

#endif
