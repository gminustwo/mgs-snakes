#ifndef GAME_PLACEDSPRITE_H
#define GAME_PLACEDSPRITE_H

#include "Engine/Math.h"

/* What the owner writes to *state: */
enum {
    kPlacedSpriteShow = 1,
    kPlacedSpriteHide = 2,
    kPlacedSpriteEnd = 0x10,
    kPlacedSpriteNew = (s32)0x80000000,     /* the bits above are looked at, then all are cleared */

    kPlacedSpriteAdd = 0x10000,             /* only when it is made: how it blends */
    kPlacedSpriteSubtract = 0x20000,
    kPlacedSpriteMix = 0x30000,
    kPlacedSpriteOneColor = 0x100000        /* *color is read only once */
};

/* A sprite that stays at *place, nearer to the camera by so much. color: the lowest byte is the red, NULL: gray. life in frames, 0: for as
   long as *state says; one of the two is needed. NULL: not made */
void* NewPlacedSprite(u32 texture, Vec4* place, u32* color, s32 width, s32 height, s32 life, s32* state, f32 nearer);   /* 7F21D188 */

#endif
