#ifndef ENGINE_OBJECTPLACE_H
#define ENGINE_OBJECTPLACE_H

#include "Engine/Channel.h"

/* A pass of the channels, before anything is drawn: every object on the list gets the matrices of its parts, whether it is in the
   picture (Object.x60_, ObjectPart.mOutside) and how far away it is (ObjectPart.mDepth). Its shadow's model gets the same matrices. */
void ObjectsPlace(Channel* channel, s32 buffer);    /* 7F3C58B4 */

#endif
