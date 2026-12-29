#ifndef GAME_FADINGLIGHT_H
#define GAME_FADINGLIGHT_H

#include "Engine/Math.h"

/* A light at a place whose color and size can go over to others (told by messages). */

enum {
    kFadingLightOn = 0,
    kFadingLightOff = 1,
    kFadingLightTo = 2,             /* frames (0: at once), radius, reach, red, green, blue */
    kFadingLightShow = 3,           /* draws balls where it is; the function for that does nothing any more */
    kFadingLightPlace = 0x8000      /* a matrix */
};

void* NewFadingLight(const Vec4* at, s32 color, f32 radius, f32 reach);     /* 7F4516CC  color: red is the lowest byte */

#endif
