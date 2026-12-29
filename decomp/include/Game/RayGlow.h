#ifndef GAME_RAYGLOW_H
#define GAME_RAYGLOW_H

#include "types.h"

/* The messages of the actor that draws Rex's ray. */
enum {
    kRayShow = 0,                   /* s32[2]: ?, how wide it is */
    kRayHide = 1,
    kRayNext = 2,                   /* the place it has is one end, the next one the other */
    kRayPlace = 0x8000              /* a matrix */
};

void* NewRayGlow(u32 color);        /* 7F0E6998  blue, green, red from the top */
f32 FrameTime(void);                /* 7F0E6ABC  lbl_7F47E5D0 (Engine/System.h), but 0.05 to 10. The effects behind 7F3EE000 call it */

#endif
