#ifndef GAME_BLINK_H
#define GAME_BLINK_H

#include "Game/Face.h"

/* Faces that play one motion again and again after pauses of random length. That they blink is a guess. */

typedef enum BlinkState {
    kBlinkBegins = 0,
    kBlinkMoves = 1,
    kBlinkWaits = 2,
    kBlinkRests = 3                 /* the last pose stays until there is a new motion */
} BlinkState;

typedef struct Blink {
    struct Blink* mPrev;            /* 0x000 */
    struct Blink* mNext;            /* 0x004 */
    BodyShadow* mFigure;            /* 0x008 */
    Face mFace;                     /* 0x00C */
    s32 mMotion;                    /* 0xC3C  -1: none */
    s32 mWait;                      /* 0xC40  between two times, below 0: it comes only once */
    s32 mWaitMore;                  /* 0xC44  up to that much longer */
    s32 mMore;                      /* 0xC48  this time */
    s32 mTime;                      /* 0xC4C  5 for each frame */
    s32 mState;                     /* 0xC50 */
} Blink;
CHECK_OFFSETOF(Blink, mMotion, 0xC3C);
CHECK_SIZEOF(Blink, 0xC54);

/* All of these fail while there is no actor for them. */
Blink* BlinkNew(BodyShadow* figure, s32 name, s32 r5);              /* 7F2EB170  name: the file 'f' of that name. r5 isn't used */
s32 BlinkFree(Blink* blink);                                        /* 7F2EB228 */
s32 BlinkSet(Blink* blink, s32 motion, s32 wait, s32 waitMore);     /* 7F2EB2C8 */
void* NewBlinker(void);                                             /* 7F2EB510  the actor that moves them; NULL: there is one already */

#endif
