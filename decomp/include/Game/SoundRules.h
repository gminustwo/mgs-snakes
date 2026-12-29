#ifndef GAME_SOUNDRULES_H
#define GAME_SOUNDRULES_H

#include "types.h"

/* What the sound driver asks the game about. */

s32 fn_7F39B184(void);              /* 0xC800: a size (a guess) */
void SoundRulesInit(void);          /* 7F39B190  gives the driver the functions */

#endif
