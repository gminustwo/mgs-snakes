#ifndef GAME_GUNFUME_H
#define GAME_GUNFUME_H

#include "Engine/Math.h"

enum { kGunFumeLong = 0, kGunFumeShort = 1 };                   /* 16 and 8 frames */

void* NewGunFume(const Matrix* at, s32 kind);                   /* 7F1E1410  a wisp of smoke that way */
void* NewGunFumes(const Matrix* gun);                           /* 7F1E0BD0  three of them each frame, for 15 frames */

#endif
