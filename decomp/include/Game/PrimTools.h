#ifndef GAME_PRIMTOOLS_H
#define GAME_PRIMTOOLS_H

#include "Engine/Prim.h"

Prim* PrimEnd(Prim* prim);                      /* 7F350270  hides and frees it, or NULL; returns NULL */
u32 ColorPack(u8 r, u8 g, u8 b, u8 a);          /* 7F3502B0 */

#endif
