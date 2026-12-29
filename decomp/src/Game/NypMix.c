#include "Game/NypMix.h"
#include "Engine/NameHash.h"

enum { kParts = 21, kKinds = 4 };

#define SAME -1

static s32 sParts[kKinds][kParts] = {
    {SAME, SAME, SAME, SAME, SAME, SAME, SAME, SAME, SAME, SAME, SAME, 0, 1, SAME, SAME, SAME, SAME, SAME, SAME, SAME, SAME},
    {SAME, SAME, SAME, SAME, SAME, SAME, SAME, SAME, SAME, SAME, SAME, 2, 3, SAME, SAME, SAME, SAME, SAME, SAME, SAME, SAME},
    {SAME, SAME, SAME, SAME, SAME, SAME, SAME, SAME, SAME, SAME, SAME, 4, 5, SAME, SAME, SAME, SAME, SAME, SAME, SAME, SAME},
    {SAME, SAME, SAME, SAME, SAME, SAME, SAME, SAME, SAME, SAME, SAME, SAME, SAME, SAME, SAME, SAME, SAME, SAME, SAME, SAME, SAME},
};

s32 NypMixInit(Body* body, s32 flags, NypMix* to, s32 kind) {
    if (kind < 0 || kind > kKinds) {    /* the game lets one too many pass */
        return 0;
    }
    if ((to->mMix = NewModelMix(body, NameHash("nyp_def1"), NameHash("nyp_def_epa"), sParts[kind], flags)) == NULL) {
        return 0;
    }
    to->mKind = kind;
    return 1;
}
