#include "Engine/Actor.h"
#include "Engine/NameHash.h"
#include "Game/AfterImage.h"
#include "Game/SnakeBlur.h"
#include "Game/SnakeReset.h"

/* Snake's after-images: makes them anew when a script has given him another model (Game/SnakeModelChange.c). */

typedef struct SnakeBlur {
    Actor mActor;                   /* 0x00 */
    Body mBody;                     /* 0x30  only the first two are set */
    u64 mParts;                     /* 0x60  bits */
    s32* mState;                    /* 0x68  see Game/AfterImage.h */
    Object* mLast;                  /* 0x6C  whose images they are */
    void* mImage;                   /* 0x70  their actor, or NULL */
} SnakeBlur;
CHECK_SIZEOF(SnakeBlur, 0x78);

static void SnakeBlurUpdate(SnakeBlur* self) {
    Actor* image;

    if ((lbl_805809B8 != NULL && self->mLast != lbl_805809B8) || lbl_805809B0 != 0) {
        if (self->mImage != NULL) {
            image = ActorFind(self->mImage);
            if (image != NULL && (u32)image->mWait == NameHash("actblurwork")) {
                ActorEndNowIfAlive(image);
            }
            self->mImage = NULL;
        }
        self->mBody.mObject = lbl_805809B8;
        self->mImage = fn_7F2CE9A0(&self->mBody, self->mParts, self->mState);
        if (self->mImage != NULL) {
            ((Actor*)self->mImage)->mWait = NameHash("actblurwork");
            ActorLink(lbl_805809B4, self->mImage);
            self->mLast = lbl_805809B8;
        }
    }
    lbl_805809B8 = NULL;
    lbl_805809B4 = NULL;
    lbl_805809B0 = 0;
}

static void SnakeBlurEnd(SnakeBlur* self) {
}

void* fn_7F2BB3F4(Body* body, u64 parts, s32* state) {
    SnakeBlur* self = ActorNew(10, 0x2000, sizeof(SnakeBlur), 0xFB);

    if (self == NULL) {
        return NULL;
    }
    ActorSetFuncs(self, (ActorFunc)SnakeBlurUpdate, (ActorFunc)SnakeBlurEnd);
    self->mActor.mFlags |= 0x80;
    self->mActor.mSibling = NULL;
    self->mActor.mOwner = NULL;
    self->mActor.mChild = NULL;
    self->mActor.mMessage = ActorDefaultMessage;
    self->mParts = parts;
    self->mState = state;
    self->mBody.mMotion = body->mMotion;
    return self;
}
