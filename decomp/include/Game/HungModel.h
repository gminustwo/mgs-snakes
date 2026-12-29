#ifndef GAME_HUNGMODEL_H
#define GAME_HUNGMODEL_H

#include "Game/Body.h"

/* An actor for a model that hangs on a part of somebody: what Snake has in his hand (a guess). offset and turn may be NULL: none. */
void* NewHungModel(Body* holder, s32 part, const Vec4* offset, const Angles* turn, s32 model);     /* 7F11849C */

#endif
