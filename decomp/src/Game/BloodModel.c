#include "Engine/Actor.h"
#include "Engine/Channel.h"
#include "Engine/GameState.h"
#include "Engine/Object.h"
#include "Engine/Resource.h"
#include "Game/Effects.h"

/* A model that hangs on a part of a guard who is held or lies there: blood, as it is left out with the flag that leaves out blood
   (a guess). */

enum { kWearerPart = 12 };

typedef struct BloodModel {
    Actor mActor;                   /* 0x00 */
    Object* mWearer;                /* 0x30 */
    Object* mObject;                /* 0x34 */
} BloodModel;
CHECK_SIZEOF(BloodModel, 0x38);

static void BloodModelUpdate(BloodModel* self) {
    self->mObject->mFlags &= ~0x3000;
    self->mObject->mGroups = self->mWearer->mGroups;
}

static void BloodModelEnd(BloodModel* self) {
    if (self->mObject != NULL) {
        ObjectHide(self->mObject);
        ObjectFree(self->mObject);
    }
}

static s32 BloodModelInit(BloodModel* self, Object* wearer) {
    self->mObject = ObjectNew(ResourceGet(ResourceId(0xAB985C, 'k')), 0x12, 0);
    if (self->mObject == NULL) {
        return -1;
    }
    ObjectShow(self->mObject);
    self->mWearer = wearer;
    self->mObject->mParent = &self->mWearer->mParts[kWearerPart].mMatrix;
    ObjectSetLighting(self->mObject, self->mWearer->mParts[kWearerPart].mLight);
    return 0;
}

void* fn_7F1CEC04(Object* wearer) {
    BloodModel* self;

    if (gState->mFlags & 8) {
        return NULL;
    }
    self = ActorNew(6, kActorNoLowMemory, sizeof(BloodModel), 0);
    if (self != NULL) {
        ActorSetFuncs(self, (ActorFunc)BloodModelUpdate, (ActorFunc)BloodModelEnd);
        self->mActor.mFlags |= 0x80;
        self->mActor.mSibling = NULL;
        self->mActor.mOwner = NULL;
        self->mActor.mChild = NULL;
        self->mActor.mMessage = ActorDefaultMessage;
        if (BloodModelInit(self, wearer) < 0) {
            ActorEnd(self);
            return NULL;
        }
    }
    return self;
}
