#include "Game/Wolf.h"

/* Between Sniper Wolf's thinking (WolfThink.c) and the file that moves her. */

static void WolfSetTouch(Wolf* self) {
    if (self->mScene == 2) {
        self->mTouch.mFlags = 0x2050015;
    } else {
        self->mTouch.mFlags = 0x2250215;
    }
    self->mControl.mHeight = self->mBody.mHeight;
    if (self->mHeight < 0 && self->mControl.mOnGround) {
        self->mHeight = 0;
    }
    self->mHeight -= 16;
    self->mControl.mStep.y = self->mHeight;
}

void WolfInitThink(Wolf* self) {
    WolfThinkInit(self);
}

void WolfAct(Wolf* self) {
    WolfThink(self);
    WolfSetTouch(self);
}
