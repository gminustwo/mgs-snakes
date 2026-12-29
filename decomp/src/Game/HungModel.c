#include "Game/HungModel.h"
#include "Engine/Actor.h"
#include "Engine/Transform.h"

/* A model that hangs on a part of somebody. */

typedef struct HungModel {
    Actor mActor;                   /* 0x00 */
    Body mBody;                     /* 0x30 */
    Body* mHolder;                  /* 0x5C */
    s32 mPart;                      /* 0x60 */
    Vec4 mOffset;                   /* 0x64  from there */
    Angles mTurn;                   /* 0x74 */
} HungModel;
CHECK_SIZEOF(HungModel, 0x7C);

static void HungModelUpdate(HungModel* self) {
    TransformSet(&self->mHolder->mObject->mParts[self->mPart].mMatrix);
    TransformMove(&self->mOffset);
    TransformTurnYXZ(&self->mTurn);
    TransformToObject(self->mBody.mObject);
    ObjectSetLighting(self->mBody.mObject, self->mHolder->mObject->mLight);
}

static void HungModelEnd(HungModel* self) {
    fn_7F042AAC(&self->mBody);
}

static s32 HungModelInit(HungModel* self, Body* holder, s32 part, const Vec4* offset, const Angles* turn, s32 model) {
    Body* body;

    self->mHolder = holder;
    self->mPart = part;
    self->mOffset = *(offset != NULL ? offset : &lbl_7F493220);
    self->mTurn = *(turn != NULL ? turn : &gNoAngles);
    body = &self->mBody;
    fn_7F04272C(body, model, 0x10);
    if (body->mObject == NULL) {
        return -1;
    }
    return 0;
}

void* NewHungModel(Body* holder, s32 part, const Vec4* offset, const Angles* turn, s32 model) {
    HungModel* self = ActorNew(6, 0x4000, sizeof(HungModel), 0x40);

    if (self != NULL) {
        ActorSetFuncs(self, (ActorFunc)HungModelUpdate, (ActorFunc)HungModelEnd);
        self->mActor.mFlags |= 0x80;
        self->mActor.mSibling = NULL;
        self->mActor.mOwner = NULL;
        self->mActor.mChild = NULL;
        self->mActor.mMessage = ActorDefaultMessage;
        if (HungModelInit(self, holder, part, offset, turn, model) < 0) {
            ActorEnd(self);
            return NULL;
        }
    }
    return self;
}
