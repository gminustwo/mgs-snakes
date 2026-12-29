#include "Game/DressedModel.h"

enum { kCombinations = 54, kParts = 21 };

extern const s32 lbl_7F487F08[kCombinations][kParts];   /* for each of the first model's parts: which of the second one's replaces it, -1: none */

s32 NewDressedModel(Body* body, s32 flags, DressedModel* to, s32 number) {
    if (number < 0 || number > kCombinations) {         /* one too many: the game's mistake */
        return 0;
    }
    if ((to->mMix = NewModelMix(body, 0x77E995, 0x983F99, lbl_7F487F08[number], flags)) == NULL) {
        return 0;
    }
    to->mNumber = number;
    return 1;
}
