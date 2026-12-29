#ifndef GAME_SPECIALMENU_H
#define GAME_SPECIALMENU_H

#include "types.h"

/* The title's menu of extras: dog tags, the photo album, the times of the fight against all bosses. */
s32 fn_7F30B6A4(void);                                      /* the language from 0 to 4, 5: another one */
void* NewSpecialMenu(s32 name);                             /* 7F311E94  a script's command. Options 'd': three layouts, 'p': the function that is told
    what was chosen, 'c': the page to begin with and what is chosen there */
void BossTimesSet(char* at);                                /* 7F31209C  a script's command, before it: 'a' to 'j': each boss's frames, 'k' to 't': a flag */

#endif
