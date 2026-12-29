#include "Engine/Actor.h"
#include "Game/Stream.h"

/* Throws a stream's blocks of one kind away when their time has come. */

typedef struct StreamSkip {
    Actor mActor;                   /* 0x00 */
    s32 mKind;                      /* 0x30 */
    Stream* mStream;                /* 0x34 */
} StreamSkip;
CHECK_SIZEOF(StreamSkip, 0x38);

void StreamSkipUpdate(StreamSkip* self) {
    StreamBlockHead* block;

    do {
        block = fn_7F0FEA64(self->mStream->mBuffer, self->mKind);
        if (block != NULL) {
            fn_7F0FEBD4(self->mStream->mBuffer, block);
        } else {
            if (self->mStream->mState >= 2) {
                ActorEnd(self);
            }
            return;
        }
    } while (block[-1].mTime < self->mStream->mTime);
}

void* NewStreamSkip(Stream* stream, s32 kind) {
    StreamSkip* self = ActorNew(1, 0x8000, sizeof(StreamSkip), 0xF2);

    if (self != NULL) {
        ActorSetFuncs(self, (ActorFunc)StreamSkipUpdate, NULL);
        self->mActor.mFlags |= 0x80;
        self->mActor.mSibling = NULL;
        self->mActor.mOwner = NULL;
        self->mActor.mChild = NULL;
        self->mActor.mMessage = ActorDefaultMessage;
        self->mKind = kind;
        self->mStream = stream;
    }
    return self;
}
