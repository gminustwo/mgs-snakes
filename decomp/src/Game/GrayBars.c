#include "Engine/Actor.h"
#include "Engine/DrawCall.h"
#include "Engine/Message.h"
#include "Engine/ViewClear.h"
#include "Engine/gcn_dgd.h"
#include "Game/Monitor.h"
#include "Sdk/GX.h"

/* A test picture: eight upright bars, each brighter than the last. A message ends it. */

typedef struct GrayBars {
    Actor mActor;                   /* 0x00 */
    DrawCall* mDraw;                /* 0x30 */
    s32 mName;                      /* 0x34  for messages */
    s32 mFlags;                     /* 0x38  kDrawCallNotIn while it is hidden */
} GrayBars;
CHECK_SIZEOF(GrayBars, 0x3C);

/* pixels to sixteenths of them */
#define SCREEN_X(x) ((x) * (512 * 16) / 512)
#define SCREEN_Y(y) ((y) * (448 * 16) / 448)

static void GrayBarsDraw(void* data) {
    GrayBars* self = data;
    s32 i;

    if (self != NULL) {
        GXSetZMode(1, 3, 0);
        fn_7F2EA944();
        for (i = 0; i < 8; i++) {
            u8 gray = (s32)(255.0f * (i / 8.0f));

            fn_7F2EAEA0(SCREEN_X(i * 64), SCREEN_Y(0), SCREEN_X(i * 64 + 64), SCREEN_Y(448),
                        (GXColor){gray, gray, gray, 255});
        }
        GXSetZMode(1, 3, 1);
    }
}

static void GrayBarsReadMessages(GrayBars* self) {
    Message* message;
    s32 count = MessagesFor(self->mName, &message);

    while (--count >= 0) {
        switch (message->mWords[0]) {
        case 0:
            ActorEnd(self);
            break;
        }
        message++;
    }
}

static void GrayBarsUpdate(void* self) {
    GrayBarsReadMessages(self);
}

static void GrayBarsEnd(void* actor) {
    GrayBars* self = actor;

    if (self->mDraw != NULL) {
        DrawCallHide(self->mDraw);
        DrawCallFree(self->mDraw);
    }
}

static s32 GrayBarsMessage(void* actor, s32 message, s32 value) {
    GrayBars* self = actor;

    switch (message) {
    case 0:
        self->mDraw->mFlags &= ~kDrawCallNotIn;
        self->mFlags &= ~kDrawCallNotIn;
        break;
    case 1:
        self->mDraw->mFlags |= kDrawCallNotIn;
        self->mFlags |= kDrawCallNotIn;
        break;
    default:
        return ActorDefaultMessage(self, message, value);
    }
    return 0;
}

static s32 GrayBarsInit(GrayBars* self, s32 kind) {
    self->mDraw = NULL;
    self->mDraw = DrawCallNew(kDrawCallWorld, 4, fn_7F234510(kind));
    if (self->mDraw == NULL) {
        return -1;
    }
    DrawCallShow(self->mDraw);
    DrawCallSet(self->mDraw, GrayBarsDraw, self);
    return 0;
}

void* NewGrayBars(s32 name, s32 kind) {
    GrayBars* self = ActorNew(10, 0x2000, sizeof(GrayBars), 0);

    if (self != NULL) {
        ActorSetFuncs(self, GrayBarsUpdate, GrayBarsEnd);
        self->mActor.mFlags |= 0x80;
        self->mActor.mSibling = NULL;
        self->mActor.mOwner = NULL;
        self->mActor.mChild = NULL;
        self->mActor.mMessage = ActorDefaultMessage;
        self->mName = name;
        if (GrayBarsInit(self, kind) < 0) {
            ActorEnd(self);
            return NULL;
        }
        ActorSetMessage(self, GrayBarsMessage);
    }
    return self;
}
