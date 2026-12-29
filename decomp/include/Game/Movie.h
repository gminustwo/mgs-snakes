#ifndef GAME_MOVIE_H
#define GAME_MOVIE_H

#include "types.h"

/* Movies in streams (Game/mpegGCN.c). */

s32 fn_7F2DE764(void);                      /* 1: a stream with a movie runs */
void fn_7F2DE7C0(s32 unused);               /* streams may have a movie from now on: adds their blocks of the kind 14 */
void fn_7F2DE808(void);                     /* and no longer */
void fn_7F2DF4A4(void);                     /* forgets what movies are shown on */

void* NewMovie(s32 name);                   /* 7F2DF1A0  the script's; there is one at a time */

#endif
