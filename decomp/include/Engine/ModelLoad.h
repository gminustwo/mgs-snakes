#ifndef ENGINE_MODELLOAD_H
#define ENGINE_MODELLOAD_H

#include "Engine/Object.h"

/* What the loaders of drawing files do: in a file, pointers are offsets from its beginning. A name with 0x80000000 means that this was
   done before. All return 1. */

s32 ModelLoad(Model* model, s32 name);          /* 'k' */
s32 MotionPlacesLoad(void* file, s32 name);     /* 'c' */
s32 LightsLoad(void* file, s32 name);           /* 'l' */
s32 LoadE(void* file, s32 name);                /* 'e' */
s32 ModelPackLoad(void* file, s32 name);        /* 'z' */

void ModelRelocate(Model* model);               /* and looks up its textures */
void ModelRelocateAgain(Model* model);          /* for a model that was partly done when its pack was made (a guess) */

#endif
