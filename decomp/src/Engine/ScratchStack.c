#include "Engine/ScratchStack.h"
#include "Engine/Scratchpad.h"

enum { kPieces = 16 };

static u8* sTops[kPieces];                  /* where the top was before each piece */
static u8* sTop;
static s32 sCount;
static s32 sUnused;
static u8* sBottom;

void ScratchReset(void) {
    sBottom = gScratchpad;
    sTop = gScratchpad + sizeof(gScratchpad);
    sUnused = 0;
    sCount = 0;
}

void* ScratchTake(s32 size) {
    u8* piece;

    size = (size + 15) & ~15;
    if (sBottom > (piece = sTop - size)) {
        return NULL;
    }
    if (sCount >= kPieces) {
        return NULL;
    }
    sTops[sCount] = sTop;
    sTop = piece;
    sCount++;
    return piece;
}

void ScratchGiveBack(void) {
    if (sCount > 0) {
        sTop = sTops[--sCount];
    }
}
