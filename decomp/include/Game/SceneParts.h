#ifndef GAME_SCENEPARTS_H
#define GAME_SCENEPARTS_H

#include "Engine/Actor.h"
#include "Engine/Matrix.h"
#include "Game/Body.h"

/* Things for cutscenes (Game/SceneThings.h makes them): what hangs on somebody's body and moves by itself, a second picture, a scope.
   name: a number of the scene's that isn't used. */

enum { kScenePartsFirst = 1, kScenePartsSecond = 2 };       /* which of a person's models it is for (a guess) */

void* NewSceneTie(s32 name, Body* body, s32 flags);         /* 7F1B889C  a tie, "dpa_tie" */
void* NewSceneTail(s32 name, Body* body, s32 flags);        /* 7F1B8D28  hair and a swinging part (a guess) */
void* NewSceneHair(s32 name, Body* body, s32 flags);        /* 7F1B8FB8  the same with other models */
/* 7F1B975C  the second channel with a camera of its own, in a part of the screen: from left, top to right, bottom */
void* NewSceneView(s32 name, const Matrix* pose, s32 left, s32 top, s32 right, s32 bottom);

#endif
