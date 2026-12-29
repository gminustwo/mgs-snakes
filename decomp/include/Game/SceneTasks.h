#ifndef GAME_SCENETASKS_H
#define GAME_SCENETASKS_H

#include "Engine/Actor.h"
#include "Engine/Math.h"

/* More things that a cutscene makes through its table (Game/SceneEffects.c), each a source file of its own: 7F230E64-7F2343CC. All listen
   to the scene's messages: a number, and the address of a list of numbers whose first is the message again, or of a matrix (0x8000). */

void* NewSceneFrameWait(void);                              /* 7F230ED8 */
void* NewSceneMotor(s32 which);                             /* 7F23108C  which isn't used */
void* NewSceneExplosion(const Matrix* at);                  /* 7F231A00 */
void* NewSceneEyes(void* body, const Matrix* at, s32 kind, f32 least, f32 most, f32 out, f32 in);   /* 7F2316DC */
void* NewSceneSparkle(const Matrix* at, s32 count, u32 color, f32 width, f32 height, f32 depth, f32 sizeLeast, f32 sizeMost,
                      f32 growthLeast, f32 growthMost, s32 blend, f32 fall, s32 r7);                /* 7F23265C */
void* NewSceneFog(void);                                    /* 7F232D94 */
void* NewSceneDepths(void);                                 /* 7F2331CC */
void SceneScriptsRead(void);                                /* 7F2332B4  the script's "p": what NewSceneScripts runs */
void* NewSceneScripts(void);                                /* 7F2333C8 */
void* NewSceneBlurFar(s32 layers, s32 kind, f32 f1, f32 f2);    /* 7F233B68 */
void* NewSceneBlurNear(s32 layers, s32 kind, f32 f1, f32 f2);   /* 7F2343CC */

#endif
