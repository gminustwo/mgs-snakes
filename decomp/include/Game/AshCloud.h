#ifndef GAME_ASHCLOUD_H
#define GAME_ASHCLOUD_H

#include "Engine/Math.h"

/* 7F1EA8D4  bits that come down around the camera for so many frames and three seconds more. There is one cloud only: if it is there
   already it starts again, and the result is NULL. */
void* NewAshCloud(Vec4* place, s32 frames);

#endif
