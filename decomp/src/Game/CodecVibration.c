#include "Engine/Actor.h"
#include "Game/CodecParts.h"
#include "Game/CodecTools.h"
#include "Game/GameTask.h"

/* Makes the first pad vibrate while the codec's screen is on. */

typedef struct CodecVibration {
    Actor mActor;                   /* 0x00 */
    s32 mStrength;                  /* 0x30 */
    s32 mLength;                    /* 0x34  0: only one frame */
    s32 mTime;                      /* 0x38 */
    s8 mEnds : 1;                   /* 0x3C */
} CodecVibration;
CHECK_SIZEOF(CodecVibration, 0x40);

static s32 CodecVibrationMessage(void* actor, s32 message, s32 value) {
    CodecVibration* self = actor;
    s32 result;

    switch (message) {
    case kCodecStopVibration:
        self->mEnds = 1;
        result = 0;
        break;
    default:
        result = ActorDefaultMessage(self, message, value);
        break;
    }
    return result;
}

static void CodecVibrationUpdate(CodecVibration* self) {
    gPadMotors[0] = 1;
    gPadMotors2[0] = self->mStrength;
    if (self->mLength > 0) {
        self->mTime += 5;
    }
    if (self->mTime >= self->mLength) {
        self->mEnds = 1;
    }
    if (self->mEnds) {
        ActorEnd(self);
    }
}

static void CodecVibrationEnd(CodecVibration* self) {
}

static s32 CodecVibrationInit(CodecVibration* self, s32 strength, s32 length) {
    self->mLength = length;
    self->mTime = 0;
    self->mStrength = strength;
    self->mEnds = 0;
    ActorSetMessage(self, CodecVibrationMessage);
    return 0;
}

void* NewCodecVibration(s32 strength, s32 length) {
    CodecVibration* self = CodecActorNew(1, sizeof(CodecVibration), 0xF0);

    if (self == NULL) {
        return NULL;
    }
    ActorSetFuncs(self, (ActorFunc)CodecVibrationUpdate, (ActorFunc)CodecVibrationEnd);
    self->mActor.mFlags |= 0x80;
    self->mActor.mSibling = NULL;
    self->mActor.mOwner = NULL;
    self->mActor.mChild = NULL;
    self->mActor.mMessage = ActorDefaultMessage;
    if (CodecVibrationInit(self, strength, length) != 0) {
        ActorEnd(self);
        return NULL;
    }
    return self;
}
