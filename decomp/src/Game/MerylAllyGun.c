#include "Engine/Transform.h"
#include "Game/Effects.h"
#include "Game/MerylAlly.h"
#include "Game/SoundPlace.h"

/* The gun in Meryl's hand: an actor of its own that shoots when she says so. */

typedef struct AllyGun {
    ActorListEnd mActor;            /* 0x00  as much as an actor that has no owner needs */
    Body mBody;                     /* 0x20 */
    Control* mControl;              /* 0x4C  hers */
    Body* mOwner;                   /* 0x50 */
    s32 mPart;                      /* 0x54  her hand */
    u64* mBits;                     /* 0x58  2: a shot, 0x10: a strong one */
    s32 x5c_;
} AllyGun;
CHECK_SIZEOF(AllyGun, 0x60);

/* She shot at the camera (a guess): the picture flashes. */
void fn_7F07A678(MerylAlly* self) {
    SoundPlay(0, 63, 0x886);
    fn_7F1F3158(1, 255, 255, 255, 0, 0, 20, -1, &self->mControl.mPosition);
    ActorLink(self, fn_7F21E1A0(-1, 0));
    self->x123c_ &= ~2;
    self->mShotWait = 0;
}

static Vec4 sMuzzle = {20.0f, -370.0f, 60.0f, 0.0f};

static void AllyGunUpdate(AllyGun* self) {
    u64 bits;
    Matrix at;
    Angles turn;
    Object* object;

    MapSetCurrent(self->mControl->mMapBit);
    ObjectUseTextures(self->mBody.mObject, self->mControl->mMap);
    bits = *self->mBits;
    if (self->mOwner->mObject->mFlags & 0x3000) {
        self->mBody.mObject->mFlags |= 0x3000;
    } else {
        self->mBody.mObject->mFlags &= ~0x3000;
    }
    if ((bits & 2) || (bits & 0x10)) {
        object = self->mBody.mObject;
        turn.y = turn.z = turn.x = 0;
        TransformSet(&object->mMatrix);
        TransformMove(&sMuzzle);
        TransformTurn(&turn);
        TransformGet(&at);
        if (bits & 0x10) {
            fn_7F27727C(&at, 0x111, 1, 500, gAllyAim, 20000, 500, 3);
        } else {
            fn_7F27727C(&at, 0x123, 1, 100, gAllyAim, 10000, 750, 3);
        }
        SoundPlayFull(&self->mControl->mPosition, 0x83F);
    }
}

static void AllyGunEnd(AllyGun* self) {
    fn_7F042AAC(&self->mBody);
}

static s32 AllyGunInit(AllyGun* self, Body* owner, s32 part, Control* control) {
    Body* body = &self->mBody;

    fn_7F04272C(body, 0x806C4F, 0x12);
    ObjectUseTextures(body->mObject, control->mMap);
    fn_7F042B74(body, owner, part);
    return 0;
}

void* NewMerylAllyGun(Control* control, Body* body, s32 part, u64* bits, s32 r7) {
    AllyGun* self = ActorNew(8, 0x2000, sizeof(AllyGun), 0);

    if (self != NULL) {
        ActorSetFuncs(self, (ActorFunc)AllyGunUpdate, (ActorFunc)AllyGunEnd);
        if (AllyGunInit(self, body, part, control) < 0) {
            ActorEnd(self);
            return NULL;
        }
        self->mControl = control;
        self->mOwner = body;
        self->mPart = part;
        self->mBits = bits;
        self->x5c_ = r7;
    }
    return self;
}
