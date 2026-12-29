#include "Game/ScenePanel.h"

typedef struct PanelSource {
    Actor mActor;                   /* 0x00 */
    Matrix mStart;                  /* 0x30  not used again */
    Matrix mMatrix;                 /* 0x70 */
} PanelSource;
CHECK_SIZEOF(PanelSource, 0xB0);

static void PanelSourceUpdate(PanelSource* self) {
}

static void PanelSourceEnd(PanelSource* self) {
}

static s32 PanelSourceInit(PanelSource* self) {
    return 0;
}

/* 0: a panel, the words after the number are its width and height. 0x8000 moves the source. */
static s32 PanelSourceMessage(void* p, s32 message, s32 value) {
    PanelSource* self = p;

    switch (message) {
    case 0:
        NewScenePanel(&self->mMatrix, ((s32*)value)[1], ((s32*)value)[2], 0xAC866F);
        break;
    case 0x8000:
        self->mMatrix = *(Matrix*)value;
        break;
    default:
        return ActorDefaultMessage(self, message, value);
    }
    return 0;
}

void* NewPanelSource(const Matrix* at) {
    PanelSource* self = ActorNew(8, 0x2000, sizeof(PanelSource), 0);

    if (self != NULL) {
        ActorSetFuncs(self, (ActorFunc)PanelSourceUpdate, (ActorFunc)PanelSourceEnd);
        self->mActor.mFlags |= 0x80;
        self->mActor.mSibling = NULL;
        self->mActor.mOwner = NULL;
        self->mActor.mChild = NULL;
        self->mActor.mMessage = ActorDefaultMessage;
        self->mStart = *at;
        self->mMatrix = *at;
        if (PanelSourceInit(self) < 0) {
            ActorEnd(self);
            return NULL;
        }
        ActorSetMessage(self, PanelSourceMessage);
    }
    return self;
}
