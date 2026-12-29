#include "Engine/Actor.h"
#include "Engine/GameState.h"
#include "Engine/NameHash.h"
#include "Engine/Transform.h"
#include "Game/Body.h"
#include "Game/Control.h"
#include "Game/Effects.h"
#include "Game/Watcher.h"
#include "Game/WatcherList.h"

/* A copy of a guard's body that stays where he lay when his actor ends: it blinks for half a second and is gone. */

typedef struct RemainsBody {
    Actor mActor;                   /* 0x000 */
    Body mBody;                     /* 0x030 */
    Lighting mLighting;             /* 0x05C  a copy */
    s32 mTime;                      /* 0x0DC  frames */
    Vec4 mPosition;                 /* 0x0E0 */
    Angles mRotation;               /* 0x0F0 */
    WatcherRemains mRemains;        /* 0x0F8 */
    void* mScars;                   /* 0x118  fn_7F2D8CF0's actor, or NULL */
} RemainsBody;
CHECK_SIZEOF(RemainsBody, 0x11C);

static void RemainsBodyUpdate(RemainsBody* self) {
    if (self->mTime & 2) {
        self->mBody.mObject->mFlags |= 0x3000;
    } else {
        self->mBody.mObject->mFlags &= ~0x3000;
    }
    if (self->mTime > 32) {
        ActorEnd(self);
    }
    self->mTime++;
}

static void RemainsBodyEnd(RemainsBody* self) {
    fn_7F042AAC(&self->mBody);
    WatcherRemainsRemove(&self->mRemains);
    if (self->mScars != NULL) {
        ActorEndNow(self->mScars);
    }
}

static s32 RemainsBodyInit(RemainsBody* self, s32 model, Control* control, Body* body, Lighting* lighting, s32 gun) {
    void* marks = body->mObject->mParts[0].xf0_;

    self->mPosition = control->mPosition;
    self->mRotation = control->mRotation;
    fn_7F04272C(&self->mBody, model, 0x22);
    if (marks != NULL) {
        self->mScars = fn_7F2D8CF0(self->mBody.mObject, self->mBody.mObject->mModel->mResource);
    }
    ObjectUseTextures(self->mBody.mObject, body->mTextureSet);
    TransformMake(&control->mPosition, &control->mRotation);
    TransformToObject(self->mBody.mObject);
    fn_7F173CD0(body->mObject, self->mBody.mObject);
    self->mLighting.mPlaces = lighting->mPlaces;
    self->mLighting.mColorRows = lighting->mColorRows;
    ObjectSetLighting(self->mBody.mObject, &self->mLighting);
    WatcherRemainsSet(&self->mRemains, &control->mPosition);
    WatcherRemainsAdd(&self->mRemains);
    if (model == NameHash("gbs_def") && gState->mFlags & 0x1000) {
        ActorLink(self, fn_7F175E30(0, self, &self->mBody, 0x13B, gun, 0));
    }
    self->mTime = 0;
    return 0;
}

/* gun: the model of what he had in his hands. */
void* fn_7F133180(s32 model, Control* control, Body* body, Lighting* lighting, s32 gun) {
    RemainsBody* self = ActorNew(6, 0x4000, sizeof(RemainsBody), 0x30);

    if (self != NULL) {
        ActorSetFuncs(self, (ActorFunc)RemainsBodyUpdate, (ActorFunc)RemainsBodyEnd);
        self->mActor.mFlags |= 0x80;
        self->mActor.mSibling = NULL;
        self->mActor.mOwner = NULL;
        self->mActor.mChild = NULL;
        self->mActor.mMessage = ActorDefaultMessage;
        if (RemainsBodyInit(self, model, control, body, lighting, gun) < 0) {
            ActorEnd(self);
            return NULL;
        }
    }
    return self;
}
