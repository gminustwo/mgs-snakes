#include "Game/StatusSet.h"

/* The script's command 0x74CD43. What the bit stands for isn't known. */
s32 PlayStatusCommand(void) {
    GameStatusSet(0x1000000);
    return 0;
}
