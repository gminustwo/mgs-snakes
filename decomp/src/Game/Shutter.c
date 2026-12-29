#include "Engine/Actor.h"
#include "Game/Layout.h"
#include "Game/Shutter.h"

/* What is seen when a picture is taken: a file of pictures shown frame by frame. The camera hears of each one, and of the end. */

typedef struct Shutter {
    Actor mActor;                   /* 0x00 */
    s32 mLayout;                    /* 0x30 */
    s32 mFrames;                    /* 0x34 */
    s32 mFrame;                     /* 0x38 */
    u8 x3c_[8];
    u8 mIsStopped;                  /* 0x44  nobody here sets it */
    s32 (*mUpdate)(struct Shutter* self);       /* 0x48 */
} Shutter;
CHECK_SIZEOF(Shutter, 0x4C);

enum { kShutterMoves = 0x10, kShutterIsDone = 0x20 };       /* messages to HeldCamera */

static s32 ShutterMessage(void* self, s32 message, s32 value) {
    switch (message) {
    case 0xFF01:
        ((Actor*)self)->mFlags |= kActorEndedByOwner;
        ActorEnd(self);
        return 1;
    }
    return 0;
}

static s32 ShutterClose(Shutter* self) {
    ActorEnd(self);
    return 0;
}

static s32 ShutterRun(Shutter* self) {
    if (self->mFrame < self->mFrames) {
        if (fn_7F2E50A0(self->mLayout) == 0) {
            fn_7F2E4DE4(self->mLayout, self->mFrame);
            self->mFrame++;
            ActorSendToOwner(self, kShutterMoves, 0);
        }
    } else if (fn_7F2E50A0(self->mLayout) == 0) {
        ActorSendToOwner(self, kShutterIsDone, 0);
        self->mUpdate = ShutterClose;
    }
    return 0;
}

static void ShutterUpdate(Shutter* self) {
    if ((self->mIsStopped & 0xFF) != 1) {
        self->mUpdate(self);
    }
}

static void ShutterEnd(Shutter* self) {
    if (self->mLayout >= 0) {
        fn_7F2E4F04(self->mLayout);
    }
}

static s32 ShutterInit(Shutter* self) {
    s32 layout;

    ActorSetMessage(self, ShutterMessage);
    self->mLayout = -1;
    layout = fn_7F2E4A7C(0x2E6634, 0, 0, 0, 1);
    if (layout < 0) {
        ActorSendToOwner(self, kShutterMoves, 0);
        return -1;
    }
    self->mLayout = layout;
    self->mFrames = fn_7F2E4BD0(self->mLayout);
    self->mFrame = 0;
    self->mUpdate = ShutterRun;
    return 0;
}

void* fn_7F257868(void) {
    Shutter* self = ActorNew(10, 0x2000, sizeof(Shutter), 0x20);

    if (self == NULL) {
        return NULL;
    }
    ActorSetFuncs(self, (ActorFunc)ShutterUpdate, (ActorFunc)ShutterEnd);
    self->mActor.mFlags |= 0x80;
    self->mActor.mSibling = NULL;
    self->mActor.mOwner = NULL;
    self->mActor.mChild = NULL;
    self->mActor.mMessage = ActorDefaultMessage;
    if (ShutterInit(self) < 0) {
        ActorEnd(self);
        return NULL;
    }
    return self;
}
