#ifndef GAME_SCENEFX_H
#define GAME_SCENEFX_H

#include "Engine/Actor.h"
#include "Game/Body.h"

/* Actors that cutscenes make (the functions that make them are in the Game/SceneThings... files). All listen to the scene's messages: a
   number, and the address of a list of numbers or of a matrix. */
void* NewSceneGunSling(Body* body, Body* gun);              /* 7F1B2630 */
void* NewSceneJet(Matrix* at, s32 xb0);                     /* 7F1B2934  shoots something out along z on message 0 */
void* NewSceneGrains(Matrix* at);                           /* 7F1B39BC  grains that fly out on message 0, fall and bounce once */
void* NewSceneBodyFade(Body* body);                         /* 7F1B3D70  message 2: its alpha changes */
void* NewSceneBodyCopy(s32 name, Body* from, s32 model);    /* 7F1B4280  another model that takes somebody's pose */
void* NewSceneSpeed(Matrix* at);                            /* 7F1B45C0  a number of its matrix sets how fast the effects run */
void* NewSceneStealth(Object* object);                      /* 7F1B4BE4 */
void* NewSceneFocus(void);                                  /* 7F1B5B0C  there is only one */
void* NewSceneStreaks(const Matrix* at, u32 color);         /* 7F3F2630  a flash with streaks to both sides. NULL also when effects are forbidden */
void* NewSceneStarter(const Matrix* at);                    /* 7F3F288C  starts the effect NewBlastCloud */
void* NewSceneStarterB(const Matrix* at);                   /* 7F3F44E4  starts NewFireball (Game/Fireball.h) */
void* NewSceneFountain(const Matrix* at, u32 color);        /* 7F3F5488  starts a NewSparkFountain */
void* NewSceneCharge(Matrix* at, u32 color);                /* 7F3F42C0  light gathers and shoots off (a guess) */
void* NewSceneRings(const Matrix* at, f32 size);            /* 7F3F689C  bands of electricity (a guess) */

/* A burst of 16 short lines, each of three points. direction: NULL: any. speed 0: a usual one. frames: how long they stay. */
void* NewLineBurst(const Vec4* at, const Vec4* direction, s32 alpha, s32 frames, f32 speed);      /* 7F1B53D8 */

/* The value after that time on its way from first to last. */
INLINE void FadeValue(s32* to, s32 first, s32 last, f32 time, f32 length) {
    f32 part = length == 0.0f ? 0.0f : time / length;

    *to = first + (s32)(part * (last - first));
}

/* What Game/SceneFocus.c makes of the picture's two depths: how far away it begins and ends to be sharp (a guess). */
f32 SceneFocusFarBegin(void);                               /* 7F1B555C */
f32 SceneFocusFarEnd(void);                                 /* 7F1B5598 */
f32 SceneFocusNearBegin(void);                              /* 7F1B55D4 */
f32 SceneFocusNearEnd(void);                                /* 7F1B5610 */

#endif
