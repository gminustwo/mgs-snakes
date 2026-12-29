#include "Game/WhiteFlash.h"
#include "Engine/Actor.h"
#include "Game/ScreenFlash.h"

/* The picture turns white and back in ten frames. */

typedef struct WhiteFlash {
    Actor mActor;                   /* 0x00 */
    s32 mFrames;                    /* 0x30 */
    s32 mAge;                       /* 0x34 */
    s32 x38_;                       /* 0x38  not used here */
} WhiteFlash;
CHECK_SIZEOF(WhiteFlash, 0x3C);

extern WhiteFlash* lbl_8057F408;    /* the one there is, or NULL */

static void WhiteFlashUpdate(WhiteFlash* self) {
    if (self->mAge == 0) {
        NewScreenFlash(0xFF, 0xFF, 0xFF, 0x40, 0xFF, 0xFF, 0xFF, 0, 10);
        lbl_80575D60 = 0;
    } else if (self->mAge < self->mFrames) {
        lbl_80575D60 = 0;
    } else {
        lbl_80575D60 = 0;
        ActorEnd(self);
    }
    self->mAge++;
}

static void WhiteFlashEnd(WhiteFlash* self) {
    lbl_80575D60 = 0;
    lbl_8057F408 = NULL;
}

static s32 WhiteFlashInit(WhiteFlash* self, s32 frames, s32 r5) {
    self->mAge = 0;
    if (frames < 4) {
        frames = 4;
    }
    self->mFrames = frames;
    self->x38_ = r5;
    return 0;
}

void* NewWhiteFlash(s32 frames, s32 r4) {
    WhiteFlash* self;

    if (lbl_8057F408 == NULL) {
        if ((self = lbl_8057F408 = ActorNew(4, kActorNoLowMemory, sizeof(WhiteFlash), 0)) != NULL) {
            ActorSetFuncs(self, (ActorFunc)WhiteFlashUpdate, (ActorFunc)WhiteFlashEnd);
            self->mActor.mFlags |= 0x80;
            self->mActor.mSibling = NULL;
            self->mActor.mOwner = NULL;
            self->mActor.mChild = NULL;
            self->mActor.mMessage = ActorDefaultMessage;
            if (WhiteFlashInit(self, frames, r4) < 0) {
                ActorEnd(self);
                return NULL;
            }
        }
        return self;
    }
    return NULL;
}
