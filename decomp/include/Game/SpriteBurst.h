#ifndef GAME_SPRITEBURST_H
#define GAME_SPRITEBURST_H

#include "Engine/Math.h"

enum {                                  /* NewSpriteBurst's flags */
    kBurstAdds = 1,                     /* how it blends: Prim.mAlpha 0x44 (also with none of the three), */
    kBurstAdds2 = 2,                    /* 0x48, */
    kBurstSubtracts = 4,                /* or 0x42 (the names are guesses) */
    kBurstOptional = 0x10               /* half as strong, and left out while gState->mFlags has 8 */
};

/* 7F359560  a texture's pictures fly off from a place, along z of the matrix within spread of it (4096 is a full turn), and grow, fade
   and fall on the way: from the first to the last of a speed, a size and a color (alpha in the lowest byte).
   At most 32 groups of 16. vary: 0 to 1, how much speeds and lives differ. least, most: frames. NULL: none is made */
void* NewSpriteBurst(s32 seed, Matrix* at, s32 groups, s32 count, s32 least, s32 most, s32 spread, f32 speed0, f32 speed1, f32 gravity,
                     f32 size0, f32 size1, f32 vary, s32 texture, s32 color0, s32 color1, s32 flags);

#endif
