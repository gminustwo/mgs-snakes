#ifndef GAME_TEXTFILE_H
#define GAME_TEXTFILE_H

#include "types.h"

/* The files that all stages share: the font and the texts of the menus. */
void* NewFontFile(s32 name, s32 script);        /* 7F01EFB0  an actor's maker by its form: gives the font to Game/Font.c */
void* NewMenuFont(s32 name, s32 script);        /* 7F01EFF8  the same after 7F0B96B4 */

#endif
