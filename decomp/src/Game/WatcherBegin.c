#include "Game/Status.h"
#include "Game/Watcher.h"
#include "Game/WatcherHurt.h"

/* A guard who was hurt, asleep or stunned takes up again what he did (guesses): both leave him in x304_ = 4 without orders. */

enum { kGetsUp = 4 };               /* WatcherWork.x304_ */

/* Which of the states follows depends on what was done to him. */
void fn_7F163D8C(WatcherWork* work) {
    work->mActs->mObey = fn_7F1602E0;
    work->mActs->mWantedYaw = -1;
    work->mActs->mOrders = 0;
    work->mActs->xfd8_ = -1;
    work->x304_ = kGetsUp;
    switch (work->mActs->xef8_) {
    case 1:
        work->x308_ = 0;
        break;
    case 3:
        work->x308_ = 1;
        work->x324_ = 0;
        break;
    case 5:
        work->x308_ = 2;
        break;
    case 6:
        work->x308_ = 3;
        if (work->x186_ == 3) {
            work->x324_ |= 1;
        }
        break;
    case 7:
        work->x308_ = 6;
        work->x324_ = 0;
        break;
    case 9:
        work->x308_ = 6;
        break;
    case 11:
        work->x308_ = 7;
        break;
    default:
        work->x308_ = 0;
        break;
    }
    work->x30c_ = 0;
    work->x258_ = 0;
    work->x324_ &= ~0x8000;
    if (gGameStatus & 2) {
        work->x324_ |= 0x20000;
    } else {
        work->x324_ &= ~0x20000;
    }
    work->x314_ = 0;
    work->x25e_ = 0;
    fn_7F16DC0C(work);
}

void fn_7F163ED4(WatcherWork* work) {
    work->mActs->mObey = fn_7F1602E0;
    work->mActs->mWantedYaw = -1;
    work->mActs->mOrders = 0;
    work->mActs->xfd8_ = -1;
    work->x304_ = kGetsUp;
    work->x308_ = 5;
    work->x30c_ = 3;
    work->x314_ = 0;
    work->x258_ = 0;
    work->x25e_ = 0;
    work->x324_ &= ~0x8000;
    fn_7F16DC0C(work);
}
