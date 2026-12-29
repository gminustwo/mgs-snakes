#ifndef GAME_RAINSPRAY_H
#define GAME_RAINSPRAY_H

#include "Engine/Object.h"
#include "Game/Control.h"

void* fn_7F206A3C(Object* object, Control* control, s32 model);                 /* rain that splashes off a figure; model: the name of its points */
void* fn_7F206B10(Object* object, Control* control, s32 model, s32* state);     /* the same while *state isn't 0; -1: it ends */

#endif
