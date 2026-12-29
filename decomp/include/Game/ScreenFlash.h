#ifndef GAME_SCREENFLASH_H
#define GAME_SCREENFLASH_H

#include "types.h"

/* A color over the whole picture that changes to another one. Up to 255 each. */
void* NewScreenFlash(s32 red, s32 green, s32 blue, s32 alpha, s32 toRed, s32 toGreen, s32 toBlue, s32 toAlpha, s32 frames);     /* 7F1DE6E4 */

#endif
