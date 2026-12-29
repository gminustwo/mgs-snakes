#ifndef GAME_BIGEXPLOSION_H
#define GAME_BIGEXPLOSION_H

#include "Engine/Math.h"

extern s32 lbl_8057EFF0;                        /* how many big explosions there are now */
extern s32 lbl_80556E24;                        /* 1024 down to 0 while the newest one lasts */

void* NewBigExplosion(Vec4* place, s32 r4);     /* 7F1E9D34  ten seconds long; r4 isn't used */

#endif
