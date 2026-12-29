#include "Game/Status.h"

/* Takes bits out of Snake's status. The highest bit of the second word is never cleared. */
void SnakeStatusClear(u64 bits, u64 bits2) {
    gSnakeStatus &= ~bits;
    gSnakeStatus2 &= ~(bits2 & 0x7FFFFFFFFFFFFFFFULL);
}
