#ifndef GAME_SPINTRAIL_H
#define GAME_SPINTRAIL_H

#include "Engine/Math.h"
#include "Sdk/GX.h"

/* A ribbon (Game/TwinTrail.h) behind the two ends of a line that turns about a point, until its owner ends it. at: looked at every frame. */
void* NewSpinTrail(Vec4* at, GXColor color, f32 radius);             /* 7F1DEFA4 */

#endif
