#ifndef GAME_SCENETHINGS_H
#define GAME_SCENETHINGS_H

#include "Engine/Matrix.h"
#include "Game/SceneArgs.h"

/* The things that a cutscene makes (a guess: a table of numbers and functions at 7F46F3xx-7F46F8xx has them). Each function gets the
   thing's values: sixteen bytes for each of them, however few it uses. The usual ones begin with an unknown one, a place and angles in
   radians. */
typedef union SceneValue {
    s32 i[4];
    f32 f[4];
} SceneValue;
CHECK_SIZEOF(SceneValue, 0x10);

/* A matrix turned by the angles. The place isn't put into it. */
#define SCENE_TURN(matrix, values)                      \
    PSMTX44Identity(&matrix);                           \
    MatrixTurnX(&matrix, &matrix, (values)[2].f[0]);    \
    MatrixTurnY(&matrix, &matrix, (values)[2].f[1]);    \
    MatrixTurnZ(&matrix, &matrix, (values)[2].f[2])

/* What they make; most of the files aren't written yet. */
void* fn_7F1B9358(s32 r3, void* body, s16 r5, s16 r6);
void* fn_7F1BAC10(void);
void* fn_7F250D68(s32 r3);
/* Its third parameter is an s32 (Game/ScenePrints.h), but here it is passed as a float: the game's mistake, it reads what is left in r5. */
void* NewScenePrints(const Matrix* at, s32 color, f32 onFloor);
void* NewChargeBeam(const Matrix* at, s32 color);
void* NewBeamTarget(const Matrix* at, s32 number);
void* NewArcSparks(const Matrix* at, s32 color, f32 reach, f32 depth, f32 speed, f32 height, f32 rate);
void* NewSceneBodyDouble(s32 name, void* from, s32 model);
void* NewSceneDust(const Matrix* at);
void* NewSceneGlitter(const Matrix* at, s32 color, s32 speed);
void* NewSceneRibbon(const Matrix* at);
void* NewSceneFlame(const Matrix* at);

#endif
