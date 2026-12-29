#ifndef GAME_SCENECAMERA_H
#define GAME_SCENECAMERA_H

#include "Game/Camera.h"

/* The camera of a cutscene, which the player may turn and zoom while it runs. */

void* NewSceneCamera(s32 r3, s32 name, s32 r5);             /* 7F1A0E00  an actor; name: the camera's. The other two aren't used */
Camera* SceneCamera(void);                                  /* 7F1A049C  NULL: there is none */
/* A view from the camera, turned by these angles; its mTarget may lie in front of it, then it goes around that. */
void SceneCameraLook(Camera* camera, Matrix* view, Angles turn);    /* 7F1A04C0 */

#endif
