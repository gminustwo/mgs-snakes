#ifndef GAME_DROPSTREAM_H
#define GAME_DROPSTREAM_H

#include "Game/Body.h"

/* An actor: a stream of drops from the body, see Game/DropStream.c. *state: 1 on, 4 comes to an end, set to 0 when it is over. at is kept, but
   not used; kind 2: from another part. fn_7F176E10 (Game/Effects.h) is the same. */
void* fn_7F18578C(Body* body, const Vec4* at, s32* state, s32 kind);

#endif
