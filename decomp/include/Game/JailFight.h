#ifndef GAME_JAILFIGHT_H
#define GAME_JAILFIGHT_H

#include "types.h"

/* What the script of a fight gives its actor: the numbers of an option, up to the last one; returns how many. at isn't used. */
s32 ScriptReadTexts(char* at, s32* to);
s32 ScriptReadVoices(char* at, s32* to);             /* the same again */

void FightNextState(void);                      /* 7F0ACF9C  the script's command 0xD4717C: the scene goes on */
void* NewJailFight(s32 name, s32 maps);         /* 7F0AE2BC  the script's actor 0x38E51B */

#endif
