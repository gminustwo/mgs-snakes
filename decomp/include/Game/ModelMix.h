#ifndef GAME_MODELMIX_H
#define GAME_MODELMIX_H

#include "Game/Body.h"
#include "Game/MeshLag.h"

/* An object with parts of two models: one's own, some of them replaced by the other's. Its memory goes on with mMixed, mMixedFile and
   mNumbers. */
typedef struct ModelMix {
    Object* mObject;                /* 0x00 */
    Model* mModel;                  /* 0x04 */
    Model* mOther;                  /* 0x08 */
    LagFile* mFile;                 /* 0x0C  the models' files of kind 'c', or NULL */
    LagFile* mOtherFile;            /* 0x10 */
    Model* mMixed;                  /* 0x14  a copy of mModel's head. Its mLevel is still mModel's own */
    LagFile* mMixedFile;            /* 0x18  NULL unless both have a file */
    s16* mNumbers;                  /* 0x1C  for each part, which of mOther's it is, or -1 */
} ModelMix;
CHECK_SIZEOF(ModelMix, 0x20);

/* "numbers": for each part, which of the other's comes in its place, -1: none; NULL: none at all. The object goes to "body".
   NULL: a model or memory is missing. */
ModelMix* NewModelMix(Body* body, s32 name, s32 otherName, const s32* numbers, s32 flags);         /* 7F0FAF74 */

#endif
