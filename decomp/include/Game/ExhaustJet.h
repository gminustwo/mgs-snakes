#ifndef GAME_EXHAUSTJET_H
#define GAME_EXHAUSTJET_H

#include "Engine/Math.h"

/* The messages of a jet of hot gas. */
enum {
    kJetBegin = 0,
    kJetHide = 1,
    kJetLook = 2,                   /* an ExhaustLook */
    kJetBurst = 3,                  /* half a second of more and larger puffs, with fire in them */
    kJetPlace = 0x8000              /* a matrix: it blows along its z */
};

typedef struct ExhaustLook {
    s32 x0_;                        /* 0x00  not looked at */
    s32 mSize;                      /* 0x04  percent */
    s32 r, g, b;                    /* 0x08 */
    s32 a;                          /* 0x14  128 is all of it */
} ExhaustLook;
CHECK_SIZEOF(ExhaustLook, 0x18);

void* NewExhaustJet(const Matrix* place);                                   /* 7F3F93A4 */

#endif
