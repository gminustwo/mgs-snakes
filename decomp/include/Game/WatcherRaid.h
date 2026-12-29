#ifndef GAME_WATCHERRAID_H
#define GAME_WATCHERRAID_H

#include "Game/Watcher.h"

/* The guards of Game/Watcher.h that storm a place together: each has to be as far as the others before the next step begins. Its owner is
 * the actor of SearchRun, which runs over a list of these. Most names are guesses. */

enum {                              /* WatcherGroup.xc_: what the guards of the group may read of the raid */
    kGroupRoutes = 0,               /* WatcherRaid.mRoutes */
    kGroupState = 1,
    kGroupLeast = 2                 /* the lowest mRaidStep of all */
};

enum {                              /* WatcherRaid.mState */
    kRaidRuns = 0,
    kRaidOver = 1
};

enum { kRaidEnds = 8 };             /* WatcherRaid.mFlags */

typedef struct WatcherRaid {
    WatcherGroup* mGroup;           /* 0x00 */
    s32 x04_;
    s16 x08_;                       /* 0x08 */
    s16 mState;                     /* 0x0A  kRaid.. */
    s16 mStep;                      /* 0x0C */
    s16 mTime;                      /* 0x0E  frames of the step; in step 1 it counts turns */
    s16 mRoutes;                    /* 0x10  the number of the MapRoutes (Game/Ground.h) that they take, -1: none */
    s16 mTurns;                     /* 0x12  MapRoutes.x24_ */
    s32 x14_;
    s32 mNoticed;                   /* 0x18  WatcherWork.x254_ of the one who noticed something, 0: nobody did */
    s32 mNoticedBy;                 /* 0x1C  his number */
    Vec4 mNoticedAt;                /* 0x20  and his goal */
    s32 x30_;
    s32 x34_;
    s32 mFlags;                     /* 0x38 */
    s32 mNoticedTimes;              /* 0x3C */
} WatcherRaid;
CHECK_SIZEOF(WatcherRaid, 0x40);

extern WatcherRaid* gWatcherRaid;   /* 805710E8  the one that began last */

s32 fn_7F14BA2C(void);                                                      /* it is to end; returns 1 */
void WatcherRaidRun(WatcherRaid* raid);                                     /* 7F14BFE0  a frame */
void WatcherRaidInit(WatcherRaid* raid);                                    /* 7F14C0A8  mGroup is set already */
s32 fn_7F14CF0C(WatcherActs* acts);                                         /* Game/WatcherRaidActs.c: WatcherActs.mObey for the raid */

/* Game/WatcherRaidWork.c */
void fn_7F150620(WatcherWork* work);                                        /* a frame */
void fn_7F150744(WatcherWork* work);                                        /* he begins with the raid */
void fn_7F150980(WatcherWork* work);                                        /* he goes on with it */
void fn_7F150B80(WatcherWork* work);                                        /* he comes to himself (a guess) */

#endif
