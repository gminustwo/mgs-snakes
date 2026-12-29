#ifndef GAME_BREAKLAMP_H
#define GAME_BREAKLAMP_H

#include "Engine/Actor.h"
#include "Game/Control.h"

/* A lamp that breaks when it is shot (Game/BreakLamp.c), and its glow (Game/BreakLampGlow.c), an actor of its own that is linked to it. */

enum {                              /* what the lamp tells its glow */
    kGlowBreaks = 2,                /* it flickers, flashes and goes out */
    kGlowEnds = 4
};

/* control: what the lamp is part of, with isAlone 0. */
void* NewBreakLampGlow(Control* control, Vec4* place, const Angles* turn, s32 isAlone, s32 part, s32 map);     /* 7F24777C */

#endif
