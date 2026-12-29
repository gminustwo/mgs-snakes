#ifndef GAME_SNAKERESET_H
#define GAME_SNAKERESET_H

#include "Engine/Math.h"
#include "Engine/Object.h"

/* What of Snake begins anew with each stage. */
typedef s32 (*SnakePlaceFunc)(Vec4* to, s32 map, Vec4* at, s32 r6, s32 r7);

extern SnakePlaceFunc lbl_80580964;                 /* what fn_7F2BBB00 asks, NULL: nothing does */

extern s8 lbl_7F4860E0;                             /* what becomes mLastWeapon in the next frame, -1: nothing */
extern s8 lbl_7F4860E1;                             /* and mLastItem */

/* What a mirror shows of him (Game/FigureMirror.c): */
extern Object* lbl_805809A0;                        /* Snake with all his parts (a guess), */
extern Object* lbl_805809A4;                        /* three parts of him: his head (a guess), */
extern Object* lbl_805809A8;                        /* and which of his objects that takes the place of */
extern s32 lbl_805809B0;                            /* 1: Game/SnakeModelChange.c has given him other models */
extern void* lbl_805809B4;                          /* the actor that its after-images belong to (Game/SnakeBlur.c), NULL: none */
extern Object* lbl_805809B8;                        /* the new one, not the first person's */

void SnakeStageReset(void);                             /* all of it; before the stage's scripts run */
void SnakeKeepStatus(void);                             /* keeps a bit of his status in gState->x138_ for the next stage, */
void SnakeTakeStatus(void);                             /* and takes it from there */
s32 fn_7F2BBB00(Vec4* to, s32 map, Vec4* at, s32 r6, s32 r7);       /* where a place goes with something that moves (a guess), 0: nowhere */

#endif
