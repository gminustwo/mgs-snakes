#include "Engine/Actor.h"
#include "Engine/Channel.h"
#include "Game/Effects.h"
#include "Game/SceneParts.h"

/* What hangs on somebody in a cutscene: hair, which moves by itself, and a part of the body that swings. */

typedef struct SceneTail {
    Actor mActor;                   /* 0x00 */
    s32 mName;                      /* 0x30 */
    Body* mBody;                    /* 0x34 */
    void* mSwing;                   /* 0x38 */
} SceneTail;
CHECK_SIZEOF(SceneTail, 0x3C);

static void SceneTailUpdate(void* actor) {
    SceneTail* self = actor;

    if (self->mSwing != NULL) {
        fn_7F306938(self->mSwing);
    }
}

static void SceneTailEnd(void* actor) {
    SceneTail* self = actor;

    if (self->mSwing != NULL) {
        fn_7F306768(self->mSwing);
    }
}

static s32 SceneTailInit(SceneTail* self, s32 name, Body* body, s32 flags) {
    self->mName = name;
    self->mBody = body;
    if (flags & kScenePartsFirst) {
        ActorLink(self, HairNew(0x3BF8E, 0x2916F0, 14, body, &lbl_7F493220, &gNoAngles, 0, 0, 0xF6172D, 1.5f));
        ChannelFindObject(gChannels, 0x2916F0);
    } else if (flags & kScenePartsSecond) {
        ActorLink(self, HairNew(0x3BF8E, 0x79F80D, 14, body, &lbl_7F493220, &gNoAngles, 0, 0, 0xF6172D, 1.5f));
        ChannelFindObject(gChannels, 0x79F80D);
    }
    self->mSwing = fn_7F306788(body->mObject, 0x57, 13, 17, 2);
    fn_7F306920(self->mSwing, 0.3f, 0.3f, 80.0f, 200.0f, 60.0f);
    return 0;
}

void* NewSceneTail(s32 name, Body* body, s32 flags) {
    SceneTail* self = ActorNew(8, 0x2000, sizeof(SceneTail), 0);

    if (self != NULL) {
        ActorSetFuncs(self, SceneTailUpdate, SceneTailEnd);
        self->mActor.mFlags |= 0x80;
        self->mActor.mSibling = NULL;
        self->mActor.mOwner = NULL;
        self->mActor.mChild = NULL;
        self->mActor.mMessage = ActorDefaultMessage;
        if (SceneTailInit(self, name, body, flags) < 0) {
            ActorEnd(self);
            return NULL;
        }
    }
    return self;
}
