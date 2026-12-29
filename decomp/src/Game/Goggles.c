#include "Engine/Actor.h"
#include "Engine/Channel.h"
#include "Engine/Object.h"
#include "Game/Body.h"
#include "Game/Control.h"
#include "Game/GasMaskDisplay.h"
#include "Game/ScreenTones.h"
#include "Game/Sights.h"
#include "Game/Situation.h"
#include "Game/ThermalGoggles.h"

/* What Snake wears on his face: the goggles for the night and for warmth, and the gas mask. The picture changes while he looks through them, and
   others see them on him in the usual view. */

enum { kItemGasMask = 11, kItemNightVision = 12, kItemThermal = 13 };       /* guesses: which is which */

typedef struct Goggles {
    Actor mActor;                   /* 0x00 */
    Body mBody;                     /* 0x30 */
    Control* mControl;              /* 0x5C */
    Body** mHolder;                 /* 0x60 */
    void* mView;                    /* 0x64  the actor that changes the picture */
    s32 mItem;                      /* 0x68 */
} Goggles;
CHECK_SIZEOF(Goggles, 0x6C);



static void GogglesUpdate(Goggles* self) {
    s32 stance;

    if (self->mView == NULL) {
        if (self->mItem == kItemThermal) {
            self->mView = fn_7F2CF4A0();
        } else if (self->mItem == kItemNightVision) {
            self->mView = fn_7F2CF58C();
        } else if (self->mItem == kItemGasMask) {
            self->mView = NULL;
        }
        if (self->mView != NULL) {
            ActorLink(self, self->mView);
        }
    }
    if (self->mItem != kItemGasMask) {
        s32 hidden = SnakeActorPtr->mObject->mFlags & 0x3000;

        self->mBody.mObject->mFlags &= ~0x3000;
        self->mBody.mObject->mFlags |= hidden;
    }
    if (SnakeActorPtr != NULL && SnakeActorPtr->mObject->mFlags & kObjectNotIn) {
        stance = SnakeStance();
        if (stance == 7 || stance == 6 && !SituationFlagsGet(2) || stance == 4 || stance == 0x13) {
            SituationFlagsSet(0xC);
        } else {
            SituationFlagsClear(0xC);
        }
    } else {
        SituationFlagsSet(0xC);
    }
}

static void GogglesEnd(Goggles* self) {
    if (SnakeActorPtr != NULL) {
        ObjectDetach(SnakeActorPtr->mObject, self->mBody.mObject);
    }
    fn_7F042AAC(&self->mBody);
}

static s32 GogglesInit(Goggles* self, Control* control, Body** holder, s32* part, s32 x68, s32 item) {
    Body* body = &self->mBody;
    s32 model;

    if (item == kItemThermal) {
        model = 0x1DD4C;
    }
    if (item == kItemNightVision) {
        model = 0x1C54C;
    }
    if (item != kItemGasMask) {
        fn_7F04272C(body, model, 0x12);
        if (body->mObject == NULL) {
            return -1;
        }
        fn_7F042B74(body, *holder, *part);
        ObjectAttach(SnakeActorPtr->mObject, body->mObject);
    }
    if (item == kItemThermal) {
        ActorLink(self, NewThermalDisplay(0));
    }
    if (item == kItemNightVision) {
        ActorLink(self, NewNightVision());
    }
    if (item == kItemGasMask) {
        ActorLink(self, NewGasMaskDisplay());
    }
    SituationFlagsSet(0xC);
    self->mControl = control;
    self->mHolder = holder;
    self->mItem = item;
    self->mView = NULL;
    return 0;
}

static void* NewGoggles(Control* control, Body** holder, s32* part, s32 x68, s32 item) {
    Goggles* self = ActorNew(5, 0x2000, sizeof(Goggles), 0x20);

    if (self != NULL) {
        ActorSetFuncs(self, (ActorFunc)GogglesUpdate, (ActorFunc)GogglesEnd);
        self->mActor.mFlags |= 0x80;
        self->mActor.mSibling = NULL;
        self->mActor.mOwner = NULL;
        self->mActor.mChild = NULL;
        self->mActor.mMessage = ActorDefaultMessage;
        if (GogglesInit(self, control, holder, part, x68, item) < 0) {
            ActorEnd(self);
            return NULL;
        }
    }
    return self;
}

void* NewThermalGoggles(Control* control, Body** holder, s32* part, s32 x68) {
    return NewGoggles(control, holder, part, x68, kItemThermal);
}

void* NewNightGoggles(Control* control, Body** holder, s32* part, s32 x68) {
    return NewGoggles(control, holder, part, x68, kItemNightVision);
}

void* NewGasMask(Control* control, Body** holder, s32* part, s32 x68) {
    return NewGoggles(control, holder, part, x68, kItemGasMask);
}
