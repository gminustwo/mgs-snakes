#include "Game/JeepChase.h"

/* How the road of the jeep chase ends, for an actor of the stage. */

static s32 sWhat;                   /* 80561950  see JeepChase.h */

void fn_7F0DC234(void) {
    sWhat = 0;
}

void fn_7F0DC244(s32 what) {
    sWhat = what;
}

s32 fn_7F0DC250(void) {
    return sWhat;
}
