#ifndef GAME_PIPESTEAM_H
#define GAME_PIPESTEAM_H

#include "Engine/Math.h"

/* Steam that shoots out of a pipe where a bullet made a hole. at: the hole, its last row the place; way: where it goes, and it is changed.
   The first, third to sixth are for a stage's table of hit effects (Game/HitEffects.h). All return an actor, NULL: no memory. */

void* NewPipeSteam(const Matrix* at, Vec4* way);                            /* 7F1FF098  harmless */
void* PipeSteamTable(void);                                                 /* 7F1FF174  script: for the target or ground "n" */
void* NewPipeSteamHurts(const Matrix* at, Vec4* way);                       /* 7F1FF1B4  these go toward Snake and hurt him */
void* NewPipeSteamLong(const Matrix* at, Vec4* way);                        /* 7F1FF2C4  8 seconds, and hurts at once */
void* PipeSteamHurtsTable(void);                                            /* 7F1FF3D4 */
void* PipeSteamLongTable(void);                                             /* 7F1FF414 */
void* NewPipeSteamColored(const Matrix* at, Vec4* way, const Vec4* color, s32 r6);  /* 7F1FF454  for a scene; color's w: 0 to 127; r6 isn't looked at */
void* PipeSteam1Table(void);                                                /* 7F1FF554 */
void* NewPipeSteam1(const Matrix* at, Vec4* way);                           /* 7F1FF594  these two call a function of the stage's script */
void* PipeSteam2Table(void);                                                /* 7F1FF6B8     when they reach Snake with the item 42 */
void* NewPipeSteam2(const Matrix* at, Vec4* way);                           /* 7F1FF6F8 */

#endif
