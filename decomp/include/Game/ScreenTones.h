#ifndef GAME_SCREENTONES_H
#define GAME_SCREENTONES_H

#include "types.h"

/* The whole picture in other colors: its brightness alone, by way of a palette. Actors; end them to have the picture back. */
void* fn_7F2CF3B4(void);                        /* gray with dark lines: while somebody can't be seen (a guess) */
void* fn_7F2CF4A0(void);                        /* the thermal goggles: blue for cold, red for warm */
void* fn_7F2CF58C(void);                        /* the night vision goggles: green */
/* those of the cutscenes */
void* fn_7F2CF678(s32 hasLines, const s32* rgb);        /* gray, times that color */
void* fn_7F2CF788(s32 hasLines);                /* an old photograph's brown */
void* fn_7F2CF874(void);                        /* gray, times orange */
void* fn_7F2CF960(s32 hasLines, u32 color);     /* red to violet, times a color (red is the lowest byte), and a line that runs down */

#endif
