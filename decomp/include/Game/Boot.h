#ifndef GAME_BOOT_H
#define GAME_BOOT_H

#include "types.h"

/* The main program: what happens before the game's module runs, and what the module calls of it. */

s32 BootMain(void);                             /* 80006958 */

/* GameBoot.c */
void GameBoot(void);                            /* 800064A0  memory, language, the first screens */
void fn_800065BC(const char* format, ...);      /* prints nothing (any more) */

/* rel_loader.c */
void fn_800066EC(void);                         /* empty */
s32 LoadGameModule(void);                       /* 80006814  the module's own result */

/* BootMemory.c */
void fn_80006954(void);                         /* empty; the module takes the code from here on for noise */
s32 fn_8000697C(void* pixels, void* (*get)(u32 size), void (*release)(void* memory));     /* 0: does nothing (any more) when a frame begins */
void fn_80006984(void);                         /* writes the pages that changed to the sound memory */
void* fn_800069A4(u32 size);                    /* the start of the paged memory */
void fn_800069AC(void);                         /* sets it up */
void fn_800069FC(void);                         /* empty */
s32* fn_80006A00(s32* x);                       /* empty: gives back what it gets */
void fn_80006A04(void);                         /* empty */

/* DiskWatch.c: stops the game and shows a text while the disk is missing or wrong */
void BootStartGame(void* pictures);             /* 800070E4  starts the thread that watches */
void fn_80006A08(s32 on);                       /* no reset now: a memory card is written */
void (*fn_80006A14(void (*function)(void)))(void);              /* called before the text is drawn; returns the one before */
void (*fn_80006A2C(void (*function)(s32 goesOn)))(s32 goesOn);  /* called when the game stops and goes on */
void fn_80006A50(s32 status);                   /* the drive may have this status, */
void fn_80006A70(s32 status);                   /* or no longer */
void fn_80006B08(void);                         /* notes which disk is in the drive */
void fn_80007180(void);
void fn_80007190(void);                         /* notes the thread that is running */

#endif
