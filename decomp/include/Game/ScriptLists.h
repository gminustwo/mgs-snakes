#ifndef GAME_SCRIPTLISTS_H
#define GAME_SCRIPTLISTS_H

#include "types.h"

/* An option's numbers, up to the last one; returns how many there are. The first parameter isn't used. As ScriptReadBytes and ScriptReadInts
 * in Engine/Script.h, but these two are called from another file (7F0F4F28). */
s32 ScriptListShorts(char* at, s16* to);        /* 7F0E15F8 */
s32 ScriptListInts(char* at, s32* to);          /* 7F0E1648 */

#endif
