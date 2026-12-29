#ifndef GAME_GRENADE_H
#define GAME_GRENADE_H

#include "Engine/Math.h"

/* What Snake and the guards throw: grenades, stun and chaff grenades, empty magazines. fuse: frames until it goes off, 0: at once. */
void* fn_7F23E814(Matrix* at, Vec4* velocity, s32 side, s32 weapon, s32 model, s32 fuse);

#endif
