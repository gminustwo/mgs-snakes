#ifndef GAME_HOSTAGEMIX_H
#define GAME_HOSTAGEMIX_H

#include "Game/ModelMix.h"

/* A hostage's figure: one model for all, with two parts that differ. */
typedef struct HostageMix {
    ModelMix* mMix;                 /* 0x0 */
    s32 mKind;                      /* 0x4 */
} HostageMix;
CHECK_SIZEOF(HostageMix, 8);

s32 fn_7F305F40(Body* body, s32 flags, HostageMix* to, s32 kind);       /* 0: no such kind, or a model is missing */

#endif
