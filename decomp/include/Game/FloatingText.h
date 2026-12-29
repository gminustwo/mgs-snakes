#ifndef GAME_FLOATINGTEXT_H
#define GAME_FLOATINGTEXT_H

#include "Engine/Math.h"
#include "Sdk/GX.h"

/* A text at a place in the world for about two and a half seconds, like the name of what was picked up. NULL: 64 letters or more. */
void* NewFloatingText(const Vec4* at, const char* text, GXColor color);         /* 7F1DCFCC */

#endif
