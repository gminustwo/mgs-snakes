#ifndef GAME_ROUTE_H
#define GAME_ROUTE_H

#include "Engine/Math.h"

struct Control;

typedef struct RoutePoint {
    Vec4 mPosition;                 /* 0x00 */
    s32 mPlace;                     /* 0x10  see Game/Ground.h */
} RoutePoint;
CHECK_SIZEOF(RoutePoint, 0x14);

/* The way of a figure to a point, from one zone of the ground to the next. */
typedef struct Route {
    struct Control* mControl;       /* 0x00 */
    s32 mGoal;                      /* 0x04  the place it was made for, -1: none yet */
    s32 mNext;                      /* 0x08  the place it is going to first */
    Vec4 mTarget;                   /* 0x0C  that one's middle, or the goal itself */
    s16 mDirection;                 /* 0x1C  4096 a turn */
    s16 mLength;                    /* 0x1E  what is left from mNext on, 0: it goes straight to the goal */
} Route;
CHECK_SIZEOF(Route, 0x20);

s32 RouteUpdate(Route* route, RoutePoint* to, s32 range);     /* 7F019E14  -1: it is there */
s32 RouteArrive(Route* route, RoutePoint* to, s32 range);     /* 7F019E5C */
void RouteFollow(Route* route, const RoutePoint* to);               /* 7F019F20 */
void RoutePointSet(RoutePoint* point, const Vec4* at, s32 r5);      /* 7F01A098  r5 isn't used */
void RouteInit(Route* route, struct Control* control);              /* 7F01A108 */

#endif
