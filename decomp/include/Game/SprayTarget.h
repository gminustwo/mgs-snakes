#ifndef GAME_SPRAYTARGET_H
#define GAME_SPRAYTARGET_H

#include "Game/Target.h"

/* A box that hits for so many frames, after a wait. place and size are looked at every frame. owner: the target of the one it comes from;
   kind: the spray's (0 to 15), 0 for one that only makes sparks (a guess). */
void* NewSprayTarget(Target* owner, Vec4* place, Vec4* size, s32 wait, s32 frames, s32 kind);     /* 7F22FD8C */

#endif
