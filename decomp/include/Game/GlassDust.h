#ifndef GAME_GLASSDUST_H
#define GAME_GLASSDUST_H

#include "Engine/Actor.h"
#include "Game/BoxSweep.h"

/* The splinters of a piece of glass: "count" of them within the triangle a, b, c (seen from the matrix) fly away from "at", to the side
 * that way->z says, and bounce on the boxes. sound: when the first one lands, 0 or less: none. NULL: not enough memory */
void* fn_7F329E34(CollideBox* boxes, Matrix* matrix, Vec4* a, Vec4* b, Vec4* c, Vec4* at, Vec4* way, s32 count, s32 texture, s32 sound);

#endif
