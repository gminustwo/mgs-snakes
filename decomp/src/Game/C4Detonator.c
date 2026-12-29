#include "Engine/Actor.h"
#include "Engine/Message.h"
#include "Engine/NameHash.h"
#include "Engine/Pad.h"
#include "Game/C4.h"
#include "Game/Claymore.h"
#include "Game/Control.h"
#include "Game/Items.h"
#include "Game/SoundPlace.h"
#include "Game/Status.h"

/* Waits for the button that sets off the C4, or for any message to the name C4 (written in wide letters). One charge goes with each press. */

static void C4DetonatorUpdate(C4List* self) {
    Message* message;
    C4* charge;
    C4* next;

    lbl_8057F944 = NULL;
    gClaymoreBlasts = NULL;
    if (lbl_80580946 == 0) {
        return;
    }
    if (!(gPads[0].mPressed & kPadCircle) && MessagesFor(NameHash("\xA3\xC3\xA3\xB4"), &message) <= 0) {
        return;
    }
    if (fn_7F2BBBE0()) {
        return;
    }
    if (SnakeStatus(0x20000002000LL, 0)) {
        return;
    }
    if (gItemFlags[SnakeItemInUse()] & 4) {
        return;
    }
    if (gPads[0].mFlags & (kPadOff | kPadOffByScript | kPadOffInPause)) {
        return;
    }
    next = self->mHead.mNext;
    while (next != NULL) {
        charge = next;
        next = next->mNext;
        if ((charge->mFlags & 1) && !(charge->mFlags & (kC4IsHit | kC4GoesOff | kC4OnSignal))) {
            charge->mFlags |= kC4OnSignal;
            charge->mDelay = 15;
            SoundPlayAt(0x32, &charge->mMatrix.mRow[3], 1);
            return;
        }
    }
}

static void C4DetonatorEnd(C4List* self) {
    lbl_8057F940 = NULL;
}

void* NewC4Detonator(void) {
    C4List* self = ActorNew(5, 0x2000, sizeof(C4List), 0x18);

    ActorSetFuncs(self, (ActorFunc)C4DetonatorUpdate, (ActorFunc)C4DetonatorEnd);
    self->mCount = 0;
    self->mNextNumber = 0;
    self->mHead.mNext = NULL;
    lbl_8057F940 = self;
    return self;
}
