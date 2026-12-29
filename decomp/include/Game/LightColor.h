#ifndef GAME_LIGHTCOLOR_H
#define GAME_LIGHTCOLOR_H

#include "Engine/Light.h"

/* Red, green and blue (0 to 255) of something with that normal; NULL: it has none. */
void LitColor(u8* color, Lighting* light, const Vec4* normal);        /* 7F0F97AC */

#endif
