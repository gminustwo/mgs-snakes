#include "Game/Scene.h"

/* Things that others find by a number, in lists by its last digit. */

enum { kSceneLists = 16 };

static SceneListed* sLists[kSceneLists];        /* 80573510 */

void SceneListClear(void) {
    s32 i;

    for (i = 0; i < kSceneLists; i++) {
        sLists[i] = NULL;
    }
}

void fn_7F1998EC(s32 number, SceneListed* thing) {
    thing->mNumber = number;
    thing->mNext = NULL;
    thing->mNext = sLists[number & 0xF];
    sLists[number & 0xF] = thing;
}

void fn_7F199914(SceneListed* thing) {
    SceneListed* next = sLists[thing->mNumber & 0xF];
    SceneListed* at;

    if (next == thing) {
        sLists[thing->mNumber & 0xF] = thing->mNext;
        return;
    }
    for (at = next; (next = at->mNext) != NULL; at = next) {
        if (next == thing) {
            at->mNext = thing->mNext;
            return;
        }
    }
}
