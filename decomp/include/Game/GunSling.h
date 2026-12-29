#ifndef GAME_GUNSLING_H
#define GAME_GUNSLING_H

#include "Game/Body.h"

/* 7F11DB0C  The sling between a figure's chest and his gun. onChest: 8 points seen from his chest: two pairs of ends, then two more for
   each pair, for its light. onGun: 4 points seen from the gun. straps: the model on his chest. */
void* NewGunSling(Body* wearer, Body* gun, const Vec4* onChest, const Vec4* onGun, Lighting* lighting, s32 straps);

#endif
