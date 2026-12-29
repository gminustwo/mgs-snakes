#include "Engine/Actor.h"
#include "Engine/Resource.h"
#include "Engine/Transform.h"
#include "Game/Body.h"
#include "Game/Effects.h"

/* What hangs on a guard's leg (a guess: his holster). It has two models, one with the thing in it and one without: the owner's word says
   which is seen. */

enum { kHolsterHidden = 0, kHolsterFirst = 1, kHolsterSecond = 2 };     /* below 0: the actor ends */

typedef struct Holster {
    Actor mActor;                   /* 0x00 */
    Body* mOwner;                   /* 0x30 */
    Body mBody;                     /* 0x34 */
    Model* mModels[2];              /* 0x60 */
    s32* mWanted;                   /* 0x68 */
    s32 mSeen;                      /* 0x6C  mWanted, or 0 while the owner isn't drawn */
    s32 mModel;                     /* 0x70  which it has now: 1, 2 */
    s32 x74_;
} Holster;
CHECK_SIZEOF(Holster, 0x78);

enum { kLegPart = 12 };

/* 1: it can be seen */
static s32 HolsterShow(Holster* self) {
    if (self->mOwner->mObject->mFlags & 0x3000) {
        self->mBody.mObject->mFlags |= 0x3000;
        self->mSeen = 0;
        return 0;
    }
    self->mBody.mObject->mFlags &= ~0x3000;
    self->mSeen = *self->mWanted;
    switch (self->mSeen) {
    case kHolsterHidden:
        self->mBody.mObject->mFlags |= 0x3000;
        return 0;
    case kHolsterFirst:
        if (self->mModel == kHolsterSecond) {
            ObjectSetPart(self->mBody.mObject, self->mModels[0], 0, 0);
            self->mBody.mObject->mMin = self->mBody.mObject->mParts[0].mMin;
            self->mBody.mObject->mMax = self->mBody.mObject->mParts[0].mMax;
            self->mModel = kHolsterFirst;
        }
        break;
    case kHolsterSecond:
        if (self->mModel == kHolsterFirst) {
            ObjectSetPart(self->mBody.mObject, self->mModels[1], 0, 0);
            self->mBody.mObject->mMin = self->mBody.mObject->mParts[0].mMin;
            self->mBody.mObject->mMax = self->mBody.mObject->mParts[0].mMax;
            self->mModel = kHolsterSecond;
        }
        break;
    }
    return 1;
}

static void HolsterUpdate(Holster* self) {
    if (*self->mWanted < 0) {
        ActorEnd(self);
        return;
    }
    if (HolsterShow(self)) {
        TransformSet(&self->mOwner->mObject->mParts[kLegPart].mMatrix);
        TransformToObject(self->mBody.mObject);
    }
}

static void HolsterEnd(Holster* self) {
    if (!ActorIsEndedByLevel(self)) {
        ObjectDetach(self->mOwner->mObject, self->mBody.mObject);
    }
    fn_7F042AAC(&self->mBody);
}

static s32 HolsterInit(Holster* self, Body* owner, s32 first, s32 second, s32* wanted) {
    Matrix* leg;

    self->mOwner = owner;
    self->mWanted = wanted;
    leg = &self->mOwner->mObject->mParts[kLegPart].mMatrix;
    fn_7F04272C(&self->mBody, first, 0x12);
    self->mModels[0] = self->mBody.mObject->mModel;
    self->mModels[1] = ResourceGet(ResourceId(second, 'k'));
    TransformSet(leg);
    TransformToObject(self->mBody.mObject);
    ObjectSetLighting(self->mBody.mObject, owner->mObject->mLight);
    ObjectAttach(owner->mObject, self->mBody.mObject);
    self->mModel = kHolsterFirst;
    self->x74_ = 0;
    HolsterShow(self);
    ActorLink(self, fn_7F1D32AC(leg, &self->mSeen, &self->mOwner->mTextureSet));
    if (owner->mObject->mFlags & 0x4000080) {
        ActorLink(self, fn_7F2D02B8(self->mBody.mObject, 0));
    }
    return 0;
}

void* NewHolster(Body* owner, s32 first, s32 second, s32* wanted) {
    Holster* self = ActorNew(6, 0x4000, sizeof(Holster), 0x40);

    if (self != NULL) {
        ActorSetFuncs(self, (ActorFunc)HolsterUpdate, (ActorFunc)HolsterEnd);
        self->mActor.mFlags |= 0x80;
        self->mActor.mSibling = NULL;
        self->mActor.mOwner = NULL;
        self->mActor.mChild = NULL;
        self->mActor.mMessage = ActorDefaultMessage;
        if (HolsterInit(self, owner, first, second, wanted) < 0) {
            ActorEnd(self);
            return NULL;
        }
    }
    return self;
}
