#ifndef GAME_MARKLIST_H
#define GAME_MARKLIST_H

#include "Engine/Math.h"

/* Two short lists. Nothing that is left in the game adds a box. */
void MarksClear(void);                      /* 7F0FB994 */
s32 MarkRemove(void* key);                  /* 7F0FB9AC  how many are left, -1: it isn't there */
s32 MarkAdd(void* mark, void* key);         /* 7F0FBA64  how many there are now, -1: no room, or the key is there already */
s32 MarkBoxAt(const Vec4* at);              /* 7F0FBAE0  number of the last box with that point in it, -1: none */

#endif
