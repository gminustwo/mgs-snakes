#ifndef GAME_NYPMIX_H
#define GAME_NYPMIX_H

#include "Game/ModelMix.h"

typedef struct NypMix {
    ModelMix* mMix;                 /* 0x0 */
    s32 mKind;                      /* 0x4 */
} NypMix;

/* The model "nyp_def1" with two of its parts from "nyp_def_epa" (who that is isn't known). kind 0 to 2: which two, 3: none.
   0: no such kind, or no model. 7F2FF7E8 */
s32 NypMixInit(Body* body, s32 flags, NypMix* to, s32 kind);

#endif
