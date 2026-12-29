#ifndef GAME_NEWGAMEMENU_H
#define GAME_NEWGAMEMENU_H

#include "Engine/Actor.h"

/* The title screen's menus for a new game: how hard it is, the radar and so on. "to" gets a message at its end as TitleMenu's
   does; "layout" stays open. isSpecial: it is opened after the script has done something (a guess). */
void* fn_7F309330(s32 to, s32 layout, s32 script, s32 r6, s32 isSpecial);

extern const s32 kTitleTexts[7];         /* 7F4682A8  the texts of this menu and of the options (Game/StageTexts.h) in each language */

#endif
