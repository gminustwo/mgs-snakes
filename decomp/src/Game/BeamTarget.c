#include "Engine/Actor.h"
#include "Game/BeamTarget.h"
#include "Game/SceneThings.h"

/* The places where the beams of a cutscene go (Game/ChargeBeam.c), by number. An actor sets one and is told by a message when it moves. */

#define TARGETS 32                  /* a guess; the memory behind it isn't known yet */

typedef struct BeamTarget {
    Actor mActor;                   /* 0x00 */
    s32 mNumber;                    /* 0x30 */
} BeamTarget;
CHECK_SIZEOF(BeamTarget, 0x34);

extern Matrix gBeamTargets[TARGETS];    /* 805B0C48 */

static u8 BeamTargetRun(BeamTarget* self);

static void BeamTargetUpdate(BeamTarget* self) {
    if (!BeamTargetRun(self)) {
        ActorEnd(self);
    }
}

static void BeamTargetEnd(BeamTarget* self) {
}

static u8 BeamTargetRun(BeamTarget* self) {
    return 1;
}

static void BeamTargetSet(s32 number, const Matrix* at) {
    gBeamTargets[number] = *at;
}

static void BeamTargetMove(BeamTarget* self, const Matrix* at) {
    BeamTargetSet(self->mNumber, at);
}

static s32 BeamTargetInit(BeamTarget* self, const Matrix* at, s32 number) {
    self->mNumber = number;
    BeamTargetSet(self->mNumber, at);
    return 0;
}

static s32 BeamTargetMessage(BeamTarget* self, s32 message, s32 value) {
    switch (message) {
    case 0x8000:
        BeamTargetMove(self, (const Matrix*)value);
        break;
    default:
        return ActorDefaultMessage(self, message, value);
    }
    return 0;
}

void* NewBeamTarget(const Matrix* at, s32 number) {
    BeamTarget* self = ActorNew(6, kActorNoLowMemory, sizeof(BeamTarget), 0);

    if (self != NULL) {
        ActorSetFuncs(self, (ActorFunc)BeamTargetUpdate, (ActorFunc)BeamTargetEnd);
        self->mActor.mFlags |= 0x80;
        self->mActor.mSibling = NULL;
        self->mActor.mOwner = NULL;
        self->mActor.mChild = NULL;
        self->mActor.mMessage = ActorDefaultMessage;
        if (BeamTargetInit(self, at, number) < 0) {
            ActorEnd(self);
            return NULL;
        }
        ActorSetMessage(self, (ActorMessageFunc)BeamTargetMessage);
    }
    return self;
}

void BeamTargetPlace(Vec4* to, s32 number) {
    Matrix* at = &gBeamTargets[number];

    *to = at->mRow[3];
}

void BeamTargetMatrix(Matrix* to, s32 number) {
    *to = gBeamTargets[number];
}
