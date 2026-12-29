#include "Engine/Actor.h"
#include "Engine/System.h"

/* An actor that only takes some memory, 0x20 to 0x11F bytes by the frame it is made in: what is allocated after it lies elsewhere each
   time (a guess at what it is for). */

extern s32 lbl_80580E70;            /* its size once more, scrambled. Nobody reads it */

static void HeapSpacerUpdate(Actor* self) {
    ActorWait(self, 0);
}

static void HeapSpacerEnd(Actor* self) {
}

/* a script's command (a guess): it stands in their table */
s32 fn_7F2D2E70(void) {
    s32 size = gFrames & 0xFF;
    Actor* self;

    lbl_80580E70 = size ^ 0x55;
    self = ActorNew(6, 0x2000, size + 0x20, 0);
    if (self != NULL) {
        ActorSetFuncs(self, (ActorFunc)HeapSpacerUpdate, (ActorFunc)HeapSpacerEnd);
    }
    return 0;
}
