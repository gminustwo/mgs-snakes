#ifndef GAME_WATCHERLIST_H
#define GAME_WATCHERLIST_H

#include "Game/Control.h"

struct WatcherWork;                 /* Game/Watcher.h */

/* The guards that lie on the ground (Game/WatcherDown.c), and the things that lie there without waking up (the actor of 7F132FBC). */

enum {                              /* WatcherLies.mFlags; the names are guesses */
    kLiesIsHeld = 1,                /* Snake carries or drags it */
    kLiesFades = 2,
    kLiesIsGone = 8,                /* ends */
    kLiesEnds = 0x100,              /* it is to end at once: others need the place */
    kLiesIsSeen = 0x200,
    kLiesIsFound = 0x400            /* fn_7F1217EC doesn't look at it any more */
};

typedef struct WatcherLies {
    Control* mControl;              /* 0x00 */
    s32* mPlace;                    /* 0x04  the control's */
    s32 mName;                      /* 0x08  the guard's that it was */
    s32 mSerial;                    /* 0x0C */
    s32 mTime;                      /* 0x10  frames until it fades */
    s32 mFlags;                     /* 0x14 */
    struct WatcherWork* mWork;      /* 0x18 */
    struct WatcherLies* mPrev;      /* 0x1C */
    struct WatcherLies* mNext;      /* 0x20 */
} WatcherLies;
CHECK_SIZEOF(WatcherLies, 0x24);

typedef struct WatcherRemains {
    Vec4 mPosition;                 /* 0x00 */
    s32 mSerial;                    /* 0x10 */
    s32 x14_;
    struct WatcherRemains* mPrev;   /* 0x18 */
    struct WatcherRemains* mNext;   /* 0x1C */
} WatcherRemains;
CHECK_SIZEOF(WatcherRemains, 0x20);

void WatcherListsInit(void);                                    /* 7F12155C */
s32 WatcherNumberTake(void);                                    /* 7F121590  the first free one of 64; 64: none */
void WatcherNumberFree(s32 number);                             /* 7F121624 */
s32 WatcherLiesCount(void);                                     /* 7F121678 */
s32 WatcherRemainsCount(void);                                  /* 7F121688 */
WatcherLies* WatcherLiesFirst(void);                            /* 7F121698 */
void WatcherLiesSet(WatcherLies* lies, Control* control, s32* place, s32 name, struct WatcherWork* work);    /* 7F1216A8 */
void WatcherLiesAdd(WatcherLies* lies);                         /* 7F1216E8 */
void WatcherLiesRemove(WatcherLies* lies);                      /* 7F1217A4  if it is on the list */
s32 fn_7F1217EC(struct WatcherWork* work);                      /* the name of one that this guard sees, -1: none */
WatcherLies* WatcherLiesFind(s32 name);                         /* 7F1218A4 */
s32 WatcherLiesCountAgain(void);                                /* 7F1218DC  by going through the list */
s32 WatcherLiesEndOne(void);                                    /* 7F121904  1: one of those that are seen will end */
struct WatcherWork* WatcherLiesSeen(void);                      /* 7F121940 */
void WatcherRemainsSet(WatcherRemains* remains, Vec4* position);    /* 7F121978 */
void WatcherRemainsAdd(WatcherRemains* remains);                /* 7F1219C0 */
void WatcherRemainsRemove(WatcherRemains* remains);             /* 7F121A84  if it is on the list */

#endif
