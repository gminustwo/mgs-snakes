#ifndef GAME_GEARKINDS_H
#define GAME_GEARKINDS_H

#include "Game/Body.h"

/* 7F115F20  puts gear of a ready set on a figure. pieces: bits 0 to 15 for its fixed pieces, 16 to 31 for the others. The pieces belong to
   the owner; NULL: to the actor that is returned. */
void* NewGearSet(void* owner, Body* body, s32 kind, u32 pieces);

#endif
