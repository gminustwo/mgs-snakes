#ifndef GAME_SHADOWGROUND_H
#define GAME_SHADOWGROUND_H

#include "Engine/Math.h"

/* What shadows fall on. group: a shadow that has this number (Shadow.mGroups) falls on it. model: the name of a model of the ground,
   isThere: not a new one but the object in the stage that has that model. */
void* NewShadowGround(s32 group, s32 map);                                              /* 7F2CB6B8  from a script */
void* NewSceneShadowGround(s32 group, const Vec4* offset, s32 model, s32 isThere);      /* 7F2CB774  for a cutscene */

void* NewShadowGroundOld(s32 group, Matrix* parent, s32 model);                         /* 7F2CBA28  hangs on something; for ShadowPassOld */

#endif
