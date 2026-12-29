#ifndef GAME_WALLSHADOWS_H
#define GAME_WALLSHADOWS_H

#include "Game/Body.h"

/* A body's shadow on the walls of Game/ShadowWalls.h, and those of up to eight things that go with it: simple models, pressed flat. */

enum {
    kWallShadowsHide = 0,
    kWallShadowsShow = 1,
    kWallShadowsColor = 2,          /* red, green, blue, alpha */
    kWallShadowsSlant = 3,          /* degrees, up to 90: no light comes flatter than that; 0: it may */
    kWallShadowsAdd = 4,            /* a thing: the name of its control, its model, a number for the next two */
    kWallShadowsHideThing = 5,
    kWallShadowsShowThing = 6,
    kWallShadowsFlatness = 7,       /* how far apart they lie, in hundredths; how thick they are, in ten thousandths */
    kWallShadowsPlace = 0x8000      /* a matrix: the light is there */
};

void* NewWallShadows(Body* body, const Matrix* at, s32 model, s32 partCount);   /* 7F455018  partCount isn't used: the model says it */

#endif
