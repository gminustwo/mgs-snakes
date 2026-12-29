#ifndef GAME_HEATTRAIL_H
#define GAME_HEATTRAIL_H

#include "Engine/Math.h"

/* What flies very hot leaves this behind: three streams of sparks that turn about its way, and patches through which the picture behind is
   seen shifted. color: red is the lowest byte; the highest is the alpha, 128 for full. It does nothing before kHeatStart. */
void* NewHeatTrail(const Matrix* at, u32 color);                /* 7F403654 */

enum {                              /* its messages; value: a list of numbers, used from the second one on */
    kHeatStart = 0,                 /* how long (300 to a second, 0: until kHeatStop), how much the sparks' colors differ (percent), size (mm),
                                       the sparks' speed (percent), how long they and the patches last (300 to a second), spin (percent) */
    kHeatStop = 1,
    kHeatHidePatches = 3,
    kHeatShowPatches = 2,
    kHeatSparks = 4,                /* as many at most (before kHeatStart), and mm between them */
    kHeatPlace = 0x8000             /* value: a Matrix, where it is now */
};

#endif
