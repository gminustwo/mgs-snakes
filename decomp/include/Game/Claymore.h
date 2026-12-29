#ifndef GAME_CLAYMORE_H
#define GAME_CLAYMORE_H

#include "Engine/Math.h"
#include "Game/Walls.h"

struct Claymore;
extern u8 gClaymores;                       /* 80580947  how many there are */
extern struct Claymore* gClaymoreBlasts;    /* 8057F948  those that were hit by an explosion in this frame */

/* One that Snake lays, and one that a stage's script has from the start: seen only with the thermal goggles. */
void* NewClaymore(Matrix* at, s32 r4, ControlWall* floor, s32 r6);      /* 7F23C890  floor: what it stands on; r4 and r6 aren't used */
void* NewStageClaymore(s32 name, s32 maps);                             /* 7F23CC14  a script command's */

#endif
