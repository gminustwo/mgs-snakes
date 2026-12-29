#include "Engine/Actor.h"
#include "Engine/Pad.h"
#include "Game/MantisThing.h"

/* Takes buttons away from the pads after they were read, every frame. */

typedef struct ButtonsOff {
    struct Actor* mNext;            /* 0x00  an Actor's first fields */
    u8 mActor[0x1C];
} ButtonsOff;
CHECK_SIZEOF(ButtonsOff, 0x20);

static s32 sIsOn;
static u16 sButtons;

#define TAKE_BUTTONS(mask)          \
    for (i = 0; i < kPads; i++) {   \
        gPads[i].mReleased &= mask; \
        gPads[i].mPressed &= mask;  \
        gPads[i].mButtons &= mask;  \
    }

static void ButtonsOffUpdate(ButtonsOff* self) {
    s32 i;
    u32 on = sButtons;

    TAKE_BUTTONS(~on)
}

static void ButtonsOffEnd(ButtonsOff* self) {
    sIsOn = 0;
}

static s32 ButtonsOffInit(ButtonsOff* self) {
    sButtons = 0;
    sIsOn = 1;
    return 0;
}

void* NewButtonsOff(void) {
    ButtonsOff* self;

    if (sIsOn) {
        return NULL;
    }
    self = ActorNew(4, 0x2000, sizeof(ButtonsOff), 0);
    if (self != NULL) {
        ActorSetFuncs(self, (ActorFunc)ButtonsOffUpdate, (ActorFunc)ButtonsOffEnd);
        if (ButtonsOffInit(self) < 0) {
            ActorEnd(self);
            return NULL;
        }
    }
    return self;
}

void ButtonsTake(s32 buttons) {
    s32 i;
    u32 on;

    sButtons |= buttons;
    on = sButtons;
    TAKE_BUTTONS(~on)
}

void ButtonsGive(s32 buttons) {
    s32 i;
    u32 on;

    sButtons &= ~buttons;
    on = sButtons;
    TAKE_BUTTONS(~on)
}
