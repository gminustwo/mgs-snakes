#ifndef GAME_RIBBONTRAIL_H
#define GAME_RIBBONTRAIL_H

#include "Engine/Math.h"

/* The messages of a ribbon that something draws behind itself. */
enum {
    kRibbonShow = 0,
    kRibbonHide = 1,
    kRibbonPlace = 0x8000           /* a matrix */
};

void* NewRibbonTrail(const Matrix* place, u32 color, f32 width, s32 count); /* 7F3F9E18  count: frames until it is gone */

#endif
