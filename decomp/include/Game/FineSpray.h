#ifndef GAME_FINESPRAY_H
#define GAME_FINESPRAY_H

#include "Engine/Math.h"

/* 48 fine puffs that a PuffSpray blows out backwards. */
void* NewFineSpray(const Matrix* at, f32 size, s32 color, Vec4* wind, f32 life);       /* 7F45905C  wind is read again with message 0 */

#endif
