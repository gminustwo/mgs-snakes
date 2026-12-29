#include "Engine/Actor.h"
#include "Engine/GameState.h"
#include "Engine/System.h"
#include "Engine/gcn_dgd.h"
#include "Game/Camera.h"
#include "Game/GasMaskDisplay.h"
#include "Game/Layout.h"
#include "Game/Situation.h"
#include "Game/Status.h"
#include "Game/StingerSight.h"

/* What is seen on the screen through the gas mask: a layout that runs once and stays. */

/* GasMaskDisplay.mFlags */
enum { kDisplayHidden = 8 };

typedef struct GasMaskDisplay {
    Actor mActor;                   /* 0x00 */
    s32 mLayout;                    /* 0x30 */
    s32 mFrames;                    /* 0x34  of the layout's beginning */
    s32 mFrame;                     /* 0x38 */
    u8 x3c_[4];
    s32 mFlags;                     /* 0x40 */
    s32 mIsHidden;                  /* 0x44  1: SnakeStatus hides it (a guess) */
    Angles mBefore;                 /* 0x48  the camera's; nothing reads them */
    s32 (*mUpdate)(struct GasMaskDisplay* self);        /* 0x50 */
} GasMaskDisplay;
CHECK_SIZEOF(GasMaskDisplay, 0x54);

static s32 GasMaskOpen(GasMaskDisplay* self);

static s32 GasMaskMessage(void* data, s32 message, s32 value) {
    Actor* self = data;

    switch (message) {
    case 2:
    case 0xFF01:
        self->mFlags |= kActorEndedByOwner;
        ActorEnd(self);
        return 1;
    }
    return 0;
}

static s32 GasMaskStart(GasMaskDisplay* self) {
    self->mBefore = ViewCamera(0)->mAngles;
    return 0;
}

/* Hides it, to begin anew. */
static void GasMaskClose(GasMaskDisplay* self) {
    fn_7F2E57A0(self->mLayout, 0);
    self->mFrame = 0;
    self->mUpdate = GasMaskOpen;
}

static s32 GasMaskRun(GasMaskDisplay* self) {
    self->mBefore = ViewCamera(0)->mAngles;
    return 0;
}

static s32 GasMaskOpen(GasMaskDisplay* self) {
    if (gPause & 6) {
        return -1;
    }
    if (self->mFrame < self->mFrames) {
        fn_7F2E4DE4(self->mLayout, self->mFrame);
        self->mFrame++;
    } else if (fn_7F2E50A0(self->mLayout) == 0) {
        if (GasMaskStart(self) < 0) {
            return -1;
        }
        self->mUpdate = GasMaskRun;
    }
    return 0;
}

static s32 GasMaskUpdate(GasMaskDisplay* self) {
    if (lbl_805732DC == 0) {
        if (fn_7F2509BC(self->mLayout, 0) > 0) {
            self->mFlags &= ~kDisplayHidden;
        } else {
            self->mFlags |= kDisplayHidden;
        }
    }
    if (SituationFlagsGet(8) || PlayHasStopped() == 1) {
        GasMaskClose(self);
    } else if (SnakeStatus(1, 0) == 0) {
        GasMaskClose(self);
    }
    if (SnakeStatus(1, 0)) {
        if (self->mIsHidden == 0) {
            fn_7F2E4A0C(self->mLayout, 0x2000);
            self->mIsHidden = 1;
        }
    } else {
        if (self->mIsHidden == 1) {
            fn_7F2E4A44(self->mLayout, 0x2000);
            self->mIsHidden = 0;
        }
    }
    self->mUpdate(self);
    return 0;
}

static void GasMaskEnd(GasMaskDisplay* self) {
    if (self->mLayout >= 0) {
        fn_7F2E4F04(self->mLayout);
    }
}

static s32 GasMaskInit(GasMaskDisplay* self) {
    s32 layout;

    ActorSetMessage(self, GasMaskMessage);
    self->mLayout = -1;
    layout = fn_7F2E4AE4(0xD4D, 0, 0, 0);
    if (layout < 0) {
        return -1;
    }
    self->mLayout = layout;
    self->mFrames = fn_7F2E4BD0(self->mLayout);
    self->mFrame = 0;
    self->mUpdate = GasMaskOpen;
    self->mFlags = 4;
    self->mIsHidden = 0;
    return 0;
}

/* In the place of GasMaskMessage: the owner shows and hides it. */
static s32 GasMaskShowMessage(void* data, s32 message, s32 value) {
    GasMaskDisplay* self = data;

    switch (message) {
    case 0:
        self->mFlags &= ~kDisplayHidden;
        fn_7F2E57A0(self->mLayout, 1);
        break;
    case 1:
        self->mFlags |= kDisplayHidden;
        fn_7F2E57A0(self->mLayout, 0);
        break;
    default:
        return ActorDefaultMessage(self, message, value);
    }
    return 0;
}

void* NewGasMaskDisplay(void) {
    GasMaskDisplay* self = ActorNew(10, 0x2000, sizeof(GasMaskDisplay), 0x20);

    if (self == NULL) {
        return NULL;
    }
    ActorSetFuncs(self, (ActorFunc)GasMaskUpdate, (ActorFunc)GasMaskEnd);
    self->mActor.mFlags |= 0x80;
    self->mActor.mSibling = NULL;
    self->mActor.mOwner = NULL;
    self->mActor.mChild = NULL;
    self->mActor.mMessage = ActorDefaultMessage;
    if (GasMaskInit(self) < 0) {
        ActorEnd(self);
        return NULL;
    }
    if (lbl_805732DC) {
        ActorSetMessage(self, GasMaskShowMessage);
    }
    return self;
}
