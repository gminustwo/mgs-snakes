#ifndef GAME_TWINTRAIL_H
#define GAME_TWINTRAIL_H

#include "Engine/Math.h"

/* 7F208AA0  a ribbon that two points draw behind them, until its owner ends it. fade: how many of its 16 pieces fade out, 1 to 16;
   color: red, green, blue, alpha */
void* NewTwinTrail(const Vec4* first, const Vec4* second, s32 fade, const s16* color);

#endif
