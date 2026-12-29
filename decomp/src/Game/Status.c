#include "Game/Status.h"

u64 SnakeStatus(u64 bits, u64 bits2) {
    return (gSnakeStatus & bits) | (gSnakeStatus2 & bits2);
}

s32 GameStatus(s32 bits) {
    return bits & (gGameStatus | gGameStatus2);
}
