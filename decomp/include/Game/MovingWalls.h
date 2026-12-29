#ifndef GAME_MOVINGWALLS_H
#define GAME_MOVINGWALLS_H

#include "Game/Ground.h"

/* Walls and floors that things bring along (Game/MovingWalls.c). They hang on lists of the ground they are on. What stands or sticks on
 * one is a rider: it is told when its wall moves or goes. The functions that others use are in Game/Walls.h. */

/* what: 0 a wall moved, 1 a floor moved; with 0x1000 it goes */
typedef void (*RiderFunc)(void* thing, void* self, s32 value, s32 what);

typedef struct Rider {
    RiderFunc mFunc;                /* 0x0 */
    void* mSelf;                    /* 0x4 */
    s32 mValue;                     /* 0x8 */
    struct Rider* mNext;            /* 0xC */
} Rider;
CHECK_SIZEOF(Rider, 0x10);

enum {
    kFloorIsBox = 1,               /* mFlags: four corners, sides along x and z */
    kFloorIsLevel = 2,
    kMovingThing = 0x1000000         /* not one of the map's */
};

Rider* RiderAdd(void* thing, Rider* rider, RiderFunc func, void* self, s32 value);     /* 7F10B808 */
void RiderRemove(void* thing, Rider* rider);                                            /* 7F10B854 */
void WallTellRiders(MovingWall* wall, s32 what);                                         /* 7F10B948 */
void FloorTellRiders(MovingFloor* floor, s32 what);                                      /* 7F10B970 */
void WallTurn(MovingWall* wall, s32* middle, Angles* angles);                /* 7F10BDCC  only its y counts */
void FloorTurn(MovingFloor* floor, s32* middle, Angles* angles);             /* 7F10CDF4 */
void* FloorNewAt(s32 map, const f32* corners, s32 count, s32 flags);                    /* 7F10D4AC  four Vec4s */
struct ControlWall;
s32 WallIsMoving(const struct ControlWall* wall);                                        /* 7F10D680 */
void RiderMovePoint(void* thing, const Vec4* from, Vec4* to);                           /* 7F10D6C4  as the thing last moved */
void RiderMoveMatrix(void* thing, Matrix* from, Matrix* to);                      /* 7F10D7DC */

/* Both store the flags twice, as the game does. */
INLINE void WallSetFlags(MovingWall* wall, s32 flags) {
    wall->mFlags = wall->mFlags = flags | kMovingThing;
}

INLINE void WallOff(MovingWall* wall) {             /* while it has 8 it isn't in the way */
    wall->mFlags = wall->mFlags |= 8;
}

#endif
