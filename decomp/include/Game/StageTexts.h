#ifndef GAME_STAGETEXTS_H
#define GAME_STAGETEXTS_H

#include "types.h"

/* The texts of the stage's script file, found by a name instead of their number. */
void* NewStageTexts(s32 name);                  /* 7F2FFB80  the script's command, in the table of actors. Options 's' and 'b': pairs of a name
    and the number of its first text. There is only one; used again it forgets the names it had */
char* StageText(s32 name, s32 number);          /* 7F2FFA44  the text so many after that name's first one, NULL: no such name */

#endif
