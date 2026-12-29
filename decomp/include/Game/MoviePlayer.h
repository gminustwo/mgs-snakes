#ifndef GAME_MOVIEPLAYER_H
#define GAME_MOVIEPLAYER_H

#include "types.h"

/* Movies before a stage begins (a guess). */

extern s32 gMovieState;                     /* 80556D10  0: one plays, -1: they are over */

void* NewMoviePlayer(const char* name);     /* 7F03AFD4  the stage's arguments name more */

#endif
