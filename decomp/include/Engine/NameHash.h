#ifndef ENGINE_NAMEHASH_H
#define ENGINE_NAMEHASH_H

#include "types.h"

/* Files, textures, scripts and actors are known by 24 bits made from their names. Never 0. */
s32 NameHash(const char* name);                         /* 7F3CA75C */

#endif
