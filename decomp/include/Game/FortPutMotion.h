#ifndef GAME_FORTPUTMOTION_H
#define GAME_FORTPUTMOTION_H

#include "Engine/Math.h"

enum {                              /* flags */
    kPutStaysThere = 1,             /* the motion's steps don't move it */
    kPutNoEnd = 2,                  /* nothing is done when the motion is over */
    kPutEnded = 4                   /* it is over, or was stopped */
};

/* 7F33ECD4  an object that plays its motions where it was put: doors, an elevator. Messages to the name: 0 its angles, 1 its place, 2 it
   stops, 3 a motion (number, frames to get there), 4 the same without an end, 5 the same always heard, 6 the second motion.
   map isn't used, r6 isn't said to anybody who listens. ended: called with the motion's number,
   which also gives it its sounds, or NULL. NULL: there is no such model or motion. */
void* NewFortPutMotion(s32 name, s32 map, s32 model, s32 r6, s32 motions, s32 number, Vec4* place, const Angles* angles, s32 flags,
    void (*ended)(s32 number));

#endif
