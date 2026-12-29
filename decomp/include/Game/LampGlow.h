#ifndef GAME_LAMPGLOW_H
#define GAME_LAMPGLOW_H

#include "Engine/Math.h"

/* parent: at is relative to it, or NULL. color must stay where it is: it is read every frame when the glow doesn't flicker. */
void* NewLampGlow(Matrix* parent, Vec4* at, Vec4* color, s32 size, s32 flickers);   /* 7F17AAF8 */

#endif
