#include "Game/StatusSet.h"
#include "Game/Status.h"
#include "Sdk/DVD.h"


/* Something the original build left empty. */
void fn_7F0208B8(void) {
}

/* 'E' in the American game. */
s32 DiskRegion(void) {
    return fn_8004DB8C()->mGame[3];
}

void GameStatusSet(s32 bits) {
    gGameStatus |= bits;
}

void GameStatusClear(s32 bits) {
    gGameStatus &= ~bits;
}

void GameStatus2Set(s32 bits) {
    gGameStatus2 |= bits;
}

void GameStatus2Clear(s32 bits) {
    gGameStatus2 &= ~bits;
}

void HudFlags2Set(s32 bits) {
    gHudFlags2 |= bits;
}

void HudFlags2Clear(s32 bits) {
    gHudFlags2 &= ~bits;
}
