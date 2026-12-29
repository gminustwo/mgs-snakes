#ifndef ENGINE_SYSTEM_H
#define ENGINE_SYSTEM_H

#include "types.h"

/* Setting up the parts of the engine, and what they do once per frame. */

extern s32 gFrameTicks;                     /* 80573508  0 or 1 more than usual: the frames that passed are 1 + this (a guess) */
extern s32 gFrames;                         /* 805A9FB0  counted since the start */

void SystemMessagesClear(void);             /* 7F3C87CC */
void SystemReset(void);                     /* 7F3C87EC  before a stage: files and memory empty, the resident files back */
void SystemInit(void);                      /* 7F3C8864 */
void fn_7F275ECC(const char* message);      /* does nothing: it printed what went wrong (a guess) */
extern f32 lbl_7F47E5D0;            /* 1: how many frames an update stands for (a guess) */

#endif
