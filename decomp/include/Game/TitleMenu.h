#ifndef GAME_TITLEMENU_H
#define GAME_TITLEMENU_H

#include "Engine/Actor.h"

/* What a menu of the title screen tells the actor that opened it, with the choice after it. */
enum {
    kMenuChosen = 1,
    kMenuBack = 2
};

/* The title screen's main menu, five choices. "to" gets a message {kMenu..., choice} at its end; "layout" stays open. isAgain: it comes
   back from another menu, to the choice it was left with. */
void* fn_7F307504(s32 to, s32 layout, s32 script, s32 isAgain, s32 choice);

#endif
