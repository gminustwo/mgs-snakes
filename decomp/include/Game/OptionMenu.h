#ifndef GAME_OPTIONMENU_H
#define GAME_OPTIONMENU_H

#include "Engine/Actor.h"

/* The options, by a stage's script: "d" the layout, "p" the script's function at the end, "b" not 0: its owner gets a message when the
   options were changed. A message for "name" ends it. */
void* fn_7F30B5B0(s32 name);

void fn_7F30ADE8(s32 layout, s32 from, s32 to);             /* gives one picture of a layout another one's color */

#endif
