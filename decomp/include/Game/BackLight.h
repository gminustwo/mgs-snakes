#ifndef GAME_BACKLIGHT_H
#define GAME_BACKLIGHT_H

#include "types.h"

/* The back light of the ball number 3 (LightSetBallBack) in cutscenes. */
void* NewBackLight(const s32* kind);            /* 7F1A2140  an actor that lets it change; there is only one. NULL: that is there already */
s32 BackLightSet(const s32* color);             /* 7F1A2218  red, green, blue, at once. Returns 0 */

#endif
