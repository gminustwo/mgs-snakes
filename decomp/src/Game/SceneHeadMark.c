#include "Engine/Actor.h"
#include "Game/Body.h"
#include "Game/Effects.h"
#include "Game/SceneArgs.h"

/* What goes along with the head of a figure in a cut scene, as fn_7F22DD68 makes it for those that can be hit. */

typedef struct SceneHeadMark {
    Actor mActor;                   /* 0x00 */
    Body* mBody;                    /* 0x30 */
    Control* mControl;              /* 0x34 */
    void* mMark;                    /* 0x38 */
} SceneHeadMark;
CHECK_SIZEOF(SceneHeadMark, 0x3C);

static s32 SceneHeadMarkInit(SceneHeadMark* self) {
    ActorLink(self, self->mMark = fn_7F22DD68(&self->mBody->mObject->mParts[12], NULL, self->mControl));
    fn_7F22DA88(self->mMark, 0xA0000001);
    return 0;
}

static void* NewSceneHeadMark(Body* body, Control* control) {
    SceneHeadMark* self = ActorNew(6, 0x2000, sizeof(SceneHeadMark), 0);

    if (self != NULL) {
        ActorSetFuncs(self, NULL, NULL);
        self->mActor.mFlags |= 0x80;
        self->mActor.mSibling = NULL;
        self->mActor.mOwner = NULL;
        self->mActor.mChild = NULL;
        self->mActor.mMessage = ActorDefaultMessage;
        self->mBody = body;
        self->mControl = control;
        if (SceneHeadMarkInit(self) < 0) {
            ActorEnd(self);
            return NULL;
        }
    }
    return self;
}

void SceneHeadMarkStart(s32 name, SceneArgs* args) {
    void* figure;
    void* body;

    body = figure = fn_7F19943C(args->mWhat);
    body = fn_7F199494(body);
    NewSceneHeadMark(body, fn_7F19945C(figure));
}
