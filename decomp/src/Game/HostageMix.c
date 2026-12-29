#include "Game/HostageMix.h"
#include "Engine/NameHash.h"

enum { kParts = 21, kKinds = 11 };

#define SAME -1

/* the first two keep what "hos_malea_def" has */
static s32 sParts[kKinds][kParts] = {
    {SAME, SAME, SAME, SAME, SAME, SAME, SAME, SAME, SAME, SAME, SAME, SAME, SAME, SAME, SAME, SAME, SAME, SAME, SAME, SAME, SAME},
    {SAME, SAME, SAME, SAME, SAME, SAME, SAME, SAME, SAME, SAME, SAME, SAME, SAME, SAME, SAME, SAME, SAME, SAME, SAME, SAME, SAME},
    {SAME, SAME, SAME, SAME, SAME, SAME, SAME, SAME, SAME, SAME, SAME, 0, 1, SAME, SAME, SAME, SAME, SAME, SAME, SAME, SAME},
    {SAME, SAME, SAME, SAME, SAME, SAME, SAME, SAME, SAME, SAME, SAME, 2, 3, SAME, SAME, SAME, SAME, SAME, SAME, SAME, SAME},
    {SAME, SAME, SAME, SAME, SAME, SAME, SAME, SAME, SAME, SAME, SAME, 4, 5, SAME, SAME, SAME, SAME, SAME, SAME, SAME, SAME},
    {SAME, SAME, SAME, SAME, SAME, SAME, SAME, SAME, SAME, SAME, SAME, 6, 7, SAME, SAME, SAME, SAME, SAME, SAME, SAME, SAME},
    {SAME, SAME, SAME, SAME, SAME, SAME, SAME, SAME, SAME, SAME, SAME, 8, 9, SAME, SAME, SAME, SAME, SAME, SAME, SAME, SAME},
    {SAME, SAME, SAME, SAME, SAME, SAME, SAME, SAME, SAME, SAME, SAME, 10, 11, SAME, SAME, SAME, SAME, SAME, SAME, SAME, SAME},
    {SAME, SAME, SAME, SAME, SAME, SAME, SAME, SAME, SAME, SAME, SAME, 12, 13, SAME, SAME, SAME, SAME, SAME, SAME, SAME, SAME},
    {SAME, SAME, SAME, SAME, SAME, SAME, SAME, SAME, SAME, SAME, SAME, 14, 15, SAME, SAME, SAME, SAME, SAME, SAME, SAME, SAME},
    {SAME, SAME, SAME, SAME, SAME, SAME, SAME, SAME, SAME, SAME, SAME, 16, 17, SAME, SAME, SAME, SAME, SAME, SAME, SAME, SAME},
};

s32 fn_7F305F40(Body* body, s32 flags, HostageMix* to, s32 kind) {
    if (kind < 0 || kind > kKinds) {    /* the game lets one too many pass */
        return 0;
    }
    if ((to->mMix = NewModelMix(body, NameHash("hos_malea_def"), NameHash("hos_all_def"), sParts[kind], flags)) == NULL) {
        return 0;
    }
    to->mKind = kind;
    return 1;
}
