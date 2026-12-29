#ifndef GAME_HEADLIGHT_H
#define GAME_HEADLIGHT_H

#include "Engine/Actor.h"
#include "Engine/Math.h"

/* Messages of the actors in Game/Headlight.c. The first value of a message is not looked at. */
enum {
    kHeadlightShow = 0,             /* size, size of the trail's pieces (1/100 mm) */
    kHeadlightHide = 1,
    kHeadlightFade = 2,             /* to this alpha, in this time (5 a frame) */
    kHeadlightSpot = 3,             /* 1: its spot (Game/HotSpot.h) is shown with it */
    kHeadlightSpotStops = 4,        /* 1: the spot stops at walls */
    kHeadlightPlace = 0x8000        /* a matrix: it shines along its z */
};

/* color: alpha is the highest byte, red the lowest; points: how many pieces the trail has at least */
void* NewHeadlight(Matrix* matrix, s32 points, s32 color, s32 hasSpot);         /* 7F3E417C */

#endif
