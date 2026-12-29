#ifndef GAME_TITLE_H
#define GAME_TITLE_H

#include "Engine/Actor.h"

/* What runs the title screen's menus one after the other, by a stage's script: "d" the layout, "p" the script's function that opens the
   other screens, "b" a function for the new game's menu, "s" which one comes first. Messages for "name" say what a menu ended with. */
void* fn_7F307CF8(s32 name);

#endif
