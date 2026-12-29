#include "Engine/Actor.h"
#include "Game/BeamSources.h"

typedef struct BeamSources {
    Actor mActor;                   /* 0x00 */
} BeamSources;
CHECK_SIZEOF(BeamSources, 0x30);

static BeamSources* sBeamSources;   /* 8057F428 */

static void BeamSourcesUpdate(BeamSources* self) {
    s32 i;

    for (i = 0; i < kBeamSources; i++) {
        lbl_80575A4C[i] = NULL;
    }
    lbl_80575D4C = 0;
    for (i = 0; i < kBeamSources; i++) {
        if (lbl_80575C4C[i] != NULL) {
            lbl_80575A4C[lbl_80575D4C] = lbl_80575C4C[i];
            lbl_8057594C[lbl_80575D4C] = lbl_80575B4C[i];
            lbl_80575D4C++;
        }
    }
    for (i = lbl_80575D4C; i < kBeamSources; i++) {
        lbl_80575A4C[i] = NULL;
        lbl_8057594C[i] = NULL;
    }
}

static void BeamSourcesEnd(BeamSources* self) {
    sBeamSources = NULL;
}

static s32 BeamSourcesInit(BeamSources* self) {
    s32 i;

    lbl_80575D4C = 0;
    for (i = 0; i < kBeamSources; i++) {
        lbl_80575C4C[i] = NULL;
        lbl_80575B4C[i] = NULL;
        lbl_80575A4C[i] = NULL;
        lbl_8057594C[i] = NULL;
    }
    return 0;
}

/* There is one at most; 1: there was one. */
static void* NewBeamSources(void) {
    BeamSources* self;

    if (sBeamSources != NULL) {
        return (void*)1;
    }
    self = ActorNew(4, kActorNoLowMemory, sizeof(BeamSources), 0);
    if (self != NULL) {
        ActorSetFuncs(self, (ActorFunc)BeamSourcesUpdate, (ActorFunc)BeamSourcesEnd);
        self->mActor.mFlags |= 0x80;
        self->mActor.mSibling = NULL;
        self->mActor.mOwner = NULL;
        self->mActor.mChild = NULL;
        self->mActor.mMessage = ActorDefaultMessage;
        if (BeamSourcesInit(self) < 0) {
            ActorEnd(self);
            return NULL;
        }
    }
    sBeamSources = self;
    return self;
}

void BeamSourceRemove(const Vec4* place) {
    s32 i;

    for (i = 0; i < kBeamSources; i++) {
        if (lbl_80575C4C[i] == place) {
            lbl_80575C4C[i] = NULL;
            lbl_80575B4C[i] = NULL;
            return;
        }
    }
}

void BeamSourceAdd(const Vec4* place, const Angles* angles) {
    s32 i;

    if (sBeamSources == NULL) {
        NewBeamSources();
    }
    for (i = 0; i < kBeamSources; i++) {
        if (lbl_80575C4C[i] == place) {
            return;
        }
    }
    for (i = 0; i < kBeamSources; i++) {
        if (lbl_80575C4C[i] == NULL) {
            lbl_80575C4C[i] = place;
            lbl_80575B4C[i] = angles;
            return;
        }
    }
}
