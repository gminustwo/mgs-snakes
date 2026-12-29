#ifndef GAME_GUARDSHIELD_H
#define GAME_GUARDSHIELD_H

#include "Game/Watcher.h"

/* The clear shield that a guard of Game/StormSquad.h holds in front of himself. Bullets leave marks and cracks on it, stronger things break
   it. It goes by work->mFace.x20_: */
enum {
    kShieldPutAway = -2,            /* these are done once, then it is 0, */
    kShieldBreaks = -1,
    kShieldGone = 0,
    kShieldHeld = 1,
    kShieldNew = 2                  /* or 1: a whole one */
};

enum { kShieldWithLamp = 2 };       /* work->mStorm->x38_: a lamp hangs on it, which can be shot out */

/* *shield: where it can be found (for Game/ShieldMarks.h). NULL: not made */
void* NewGuardShield(Body* holder, WatcherWork* work, void** shield);           /* 7F383FB8 */

#endif
