#ifndef GAME_BODYTIE_H
#define GAME_BODYTIE_H

#include "Game/Body.h"

/* Ties a part of one figure to a part of another, as when a guard drags a comrade (a guess: from who makes one). What moves them is elsewhere. */
typedef struct BodyTie {
    Body* mBody;                    /* 0x00 */
    s32 mPart;                      /* 0x04 */
    Body* mOther;                   /* 0x08 */
    s32 mOtherPart;                 /* 0x0C */
    Vec4* mOffset;                  /* 0x10  not copied */
    u8 x14_[0x30];
    s32 mTime;                      /* 0x44  a guess: begins again with every change */
} BodyTie;
CHECK_SIZEOF(BodyTie, 0x48);

void BodyTieFree(BodyTie* self);                                                            /* 7F2FDBAC */
BodyTie* NewBodyTie(Body* body, s32 part, Body* other, s32 otherPart, Vec4* offset);        /* 7F2FDBCC */
void BodyTieSet(BodyTie* self, Body* other, s32 otherPart, Vec4* offset);                   /* 7F2FDC3C  NULL, -1, NULL: stays as it is */

#endif
