#include "Engine/Math.h"
#include "Engine/Message.h"
#include "Engine/Script.h"
#include "Game/Bottles.h"

/* Bottles that are broken from the start, or when a message comes. */

static void BottlesBreak(Bottles* self, s32 whole);

void BottlesReadBreak(Bottles* self) {
    if (ScriptFind('B') != NULL) {
        s32 whole = -1;

        if (ScriptNextNumber() != 0) {
            whole = 16;
        }
        if (ScriptNextNumber() != 0) {
            whole = 0;
        }
        if (whole >= 0) {
            BottlesBreak(self, whole);
        }
    }
}

/* One in two of them, by chance. The lowest slice is left of them. whole: 0: the others are gone altogether. */
static void BottlesBreak(Bottles* self, s32 whole) {
    s32 i, count;
    BottleSlice* slice;
    Bottle* bottle = self->mBottles;

    self->mCount &= ~kBottlesBit;
    for (count = self->mCount; --count >= 0; bottle++) {
        if (Random() & 0x1000) {
            if (whole == 0) {
                BottleUseMap(self, bottle);
                BottleEnd(bottle);
            }
        } else if (BottleUseModel(bottle, self->mMap, bottle->mBroken, 0x21) >= 0) {
            BottleUseMap(self, bottle);
            bottle->mAct = BottleRests;
            slice = bottle->mSlices;
            for (i = 0; i < bottle->mObject->mPartCount / 2; i++, slice++) {
                if (i != 0) {
                    SLICE_HIDE(slice);
                    slice->mAct = NULL;
                } else {
                    slice->mAct = SliceSlides;
                    slice->mSpeed = lbl_7F493220;
                    slice->mSpin.y = slice->mSpin.z = 0;
                    slice->mRotation.y = Random() & 0xFFF;
                    SlicePlace(slice, self->mMap);
                }
            }
        }
    }
    self->mCount |= kBottlesBit;
}

void BottlesReadMessages(Bottles* self) {
    Message* message;
    s32 whole = -1;
    s32 count;

    for (count = MessagesFor(self->mName, &message); count > 0; count--) {
        switch (message->mWords[0]) {
        case 1:
            if (whole < 0) {
                whole = 16;
            }
            break;
        case 2:
            whole = 0;
            break;
        }
        message++;
    }
    if (whole >= 0) {
        BottlesBreak(self, whole);
    }
}
