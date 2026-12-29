#ifndef GAME_FALLINGFLOOR_H
#define GAME_FALLINGFLOOR_H

#include "Engine/Actor.h"
#include "Engine/Object.h"

/* A piece of a floor that sinks, hangs by an edge and falls; messages tell it when. thermal: the model's name for the thermal goggles, or 0. */
void* NewFallingFloor(s32 model, s32 thermal, Vec4* position, Angles* rotation);

enum {                              /* FallingFloor.mState, and the messages that begin the even ones */
    kFloorRests,
    kFloorReset,
    kFloorSinkStart,
    kFloorSinks,                    /* a bit lower than before, and dust comes from it */
    kFloorHangStart,
    kFloorHangs,                    /* by an edge or a corner */
    kFloorFallStart,
    kFloorFalls,
    kFloorLandStart,
    kFloorLands,                    /* turns until it lies flat */
    kFloorMessageA6 = 10,           /* other messages: sets xa6_ */
    kFloorMessageWay                /* sets mWay */
};

typedef struct Turn {
    s16 x, y, z;                    /* 65536 is a full turn */
} Turn;

typedef struct FallingFloor {
    Actor mActor;                   /* 0x00 */
    Vec4 mHinge;                    /* 0x30  the point it turns about, in the model */
    Vec4 x40_;                      /* 0x40 */
    Vec4 mPlace;                    /* 0x50  where that point is */
    Vec4 mStart;                    /* 0x60 */
    f32 mFall;                      /* 0x70 */
    Turn mTurn;                     /* 0x74 */
    Turn mSpin;                     /* 0x7A */
    Turn mEndTurn;                  /* 0x80  where it swings to */
    u8 x86_[2];
    Object* mObject;                /* 0x88 */
    Object* mThermal;               /* 0x8C  or NULL */
    f32 mGround;                    /* 0x90  the height of what is below */
    f32 mHeight;                    /* 0x94  above that when it began to fall */
    s32 mMap;                       /* 0x98 */
    s32 mCount;                     /* 0x9C  comes with the message: frames, or 0 to 7: the edge or corner it hangs by; for the fall 0: it spins */
    s32 mWay;                       /* 0xA0  the edge or corner after sinking */
    s16 mState;                     /* 0xA4  kFloor... */
    s16 xa6_;                       /* 0xA6 */
} FallingFloor;
CHECK_SIZEOF(FallingFloor, 0xA8);

/* Game/FallingFloorMove.c */
void FloorPlace(FallingFloor* self);
void FloorMove(FallingFloor* self);                             /* by its state */

#endif
