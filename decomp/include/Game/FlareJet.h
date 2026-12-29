#ifndef GAME_FLAREJET_H
#define GAME_FLAREJET_H

#include "Engine/Math.h"

/* The messages of the actor that NewFlareJet makes; 0x8000 is taken, but does nothing. */
enum {
    kJetOn = 0,                     /* s32[2]: ?, twice its strength */
    kJetOff = 1,
    kJetOff2 = 2                    /* the same */
};

/* 7F3EE168. state is its owner's: 0 while the jet is on, 1 when it is off. The colors have red in the lowest byte; near is the one at its
   beginning. */
void* NewFlareJet(Matrix* place, s8* state, u32 near, u32 far);

#endif
