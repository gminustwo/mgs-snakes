#ifndef GAME_GLASSOBJECT_H
#define GAME_GLASSOBJECT_H

#include "Engine/Object.h"

/* An actor that makes an object one that is seen through (optical camouflage), until it is ended. x34 isn't used. */
void* fn_7F2D02B8(Object* object, s32 x34);
void* fn_7F2D03A0(Object* object, s32 x34);                 /* the same with 0 in place of 1 for RefractionSetXC */

#endif
