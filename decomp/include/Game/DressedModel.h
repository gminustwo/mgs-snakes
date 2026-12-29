#ifndef GAME_DRESSEDMODEL_H
#define GAME_DRESSEDMODEL_H

#include "Game/ModelMix.h"

/* A figure whose clothes come from a second model, in one of many combinations. */
typedef struct DressedModel {
    ModelMix* mMix;                 /* 0x0 */
    s32 mNumber;                    /* 0x4 */
} DressedModel;

s32 NewDressedModel(Body* body, s32 flags, DressedModel* to, s32 number);   /* 7F3036D8  number: 0 to 53; 0: there is no such one, or no memory */

#endif
