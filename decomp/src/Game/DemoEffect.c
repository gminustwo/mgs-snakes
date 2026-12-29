#include "Engine/Actor.h"
#include "Game/DemoEffect.h"
#include "Game/PutTools.h"
#include "Game/Scene.h"

/* Cutscenes have hair and gear forget how they swung: for some frames after a message. One at a time. */

typedef struct DemoEffect {
    Actor mActor;                   /* 0x00 */
    s32 mName;                      /* 0x30 */
    s32 mTime;                      /* 0x34  frames left */
} DemoEffect;
CHECK_SIZEOF(DemoEffect, 0x38);

static s32 DemoEffectMessage(void* actor, s32 message, s32 value) {
    DemoEffect* self = actor;

    switch (message) {
    case 0:
        self->mTime = 5;
        lbl_805732E0 |= 1;
        break;
    default:
        return ActorDefaultMessage(self, message, value);
    }
    return 0;
}

static void DemoEffectUpdate(DemoEffect* self) {
    if (self->mTime > 0) {
        self->mTime--;
    } else {
        self->mTime = 0;
        lbl_805732E0 = 0;
    }
}

static void DemoEffectEnd(DemoEffect* self) {
    lbl_805732E8 = 0;
    lbl_805732E0 = 0;
}

static s32 DemoEffectInit(DemoEffect* self, s32 name) {
    if (lbl_805732E8 != 0) {
        return Complain("Second NewDemoEffectInitialize() maybe lanched.\n");
    }
    self->mName = name;
    self->mTime = 0;
    lbl_805732E8 = name;
    lbl_805732E0 = 0;
    return 0;
}

void* NewDemoEffect(s32 name) {
    DemoEffect* self = ActorNew(6, 0x2000, sizeof(DemoEffect), 0);

    if (self != NULL) {
        ActorSetFuncs(self, (ActorFunc)DemoEffectUpdate, (ActorFunc)DemoEffectEnd);
        self->mActor.mFlags |= 0x80;
        self->mActor.mSibling = NULL;
        self->mActor.mOwner = NULL;
        self->mActor.mChild = NULL;
        self->mActor.mMessage = ActorDefaultMessage;
        DemoEffectInit(self, name);
        ActorSetMessage(self, DemoEffectMessage);
    }
    return self;
}
