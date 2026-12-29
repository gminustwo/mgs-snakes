#ifndef GAME_GAMEOVER_H
#define GAME_GAMEOVER_H

#include "types.h"

void* NewGameOver(s32 kind);        /* 7F235D54  0: the picture gets dark, and the last words over the radio are heard; 1: the question
                                       whether to go on. NULL: there is no memory for it */

extern s32 lbl_8057F918;            /* 0: the question; 1: under torture, the only answer is the title; 2: no question, back to the title */

#endif
