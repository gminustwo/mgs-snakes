#ifndef GAME_OBJECTWALLS_H
#define GAME_OBJECTWALLS_H

#include "Engine/Object.h"

/* Walls around an object, with a floor and a ceiling: what moves (a box, an elevator's door) and is to stand in Snake's way. An actor. */

struct ObjectWalls;

/* grounds: bits of the maps. flags: of the walls, 4: the box is that of the object's first part, not the whole model's; floorFlags: of the
   floors. isMarked: the walls get their flags again, with 0x1000000. NULL: no memory */
struct ObjectWalls* fn_7F27F810(s32 grounds, Object* object, s32 flags, s32 floorFlags);
struct ObjectWalls* fn_7F27F838(s32 grounds, Object* object, s32 flags, s32 floorFlags, u32 isMarked);
void fn_7F27F85C(struct ObjectWalls* self, Matrix* matrix);    /* moves them; the object's matrix */
void fn_7F27F87C(struct ObjectWalls* self, void* owner);       /* whose they are: see MovingWall.xc_ */

#endif
