#ifndef GAME_SPARKSHOWER_H
#define GAME_SPARKSHOWER_H

#include "Engine/Math.h"

/* 512 sparks that fly off from a place for a second and bounce off the ground and off the walls near it. */
void* NewSparkShower(Vec4* at, const Vec4* way);       /* 7F1DDC54  way: the push of what hit there; it isn't used */

#endif
