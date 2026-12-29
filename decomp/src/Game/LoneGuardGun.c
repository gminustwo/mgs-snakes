#include "Engine/Transform.h"
#include "Game/Cartridges.h"
#include "Game/Effects.h"
#include "Game/LoneGuard.h"
#include "Game/SoundPlace.h"

/* The gun in the lone guard's hand: an actor of its own that shoots when he says so. */

typedef struct LoneGun {
    ActorListEnd mActor;            /* 0x00  as much as an actor that has no owner needs */
    Body mBody;                     /* 0x20 */
    Control* mControl;              /* 0x4C  his */
    Body* mOwner;                   /* 0x50 */
    Lighting mLighting;             /* 0x54 */
    s32 mPart;                      /* 0xD4  his hand */
    s32* mFlags;                    /* 0xD8  kLoneGun... */
    s32 xdc_;                       /* 0xDC  2 */
} LoneGun;
CHECK_SIZEOF(LoneGun, 0xE0);
CHECK_OFFSETOF(LoneGun, mPart, 0xD4);

static Vec4 sLoneMuzzle = {5.0f, -500.0f, 80.0f, 0.0f};

static void LoneGunUpdate(LoneGun* self) {
    s32 flags;
    Matrix at;
    Matrix* hand;

    MapSetCurrent(self->mControl->mMapBit);
    self->mBody.mObject->mGroups = self->mControl->mMap;
    flags = *self->mFlags;
    if (self->mOwner->mObject->mFlags & 0x3000) {
        self->mBody.mObject->mFlags |= 0x3000;
    } else {
        self->mBody.mObject->mFlags &= ~0x3000;
    }
    if (flags & kLoneGunShoots) {
        hand = &self->mBody.mObject->mMatrix;
        TransformSet(hand);
        TransformMove(&sLoneMuzzle);
        TransformGet(&at);
        fn_7F27727C(&at, 0x523, 1, 25, 10, 20000, 1000, 63);
        fn_7F26EB38(hand, self->mOwner, &self->mControl->mPosition);
        fn_7F2615E8(hand, 0, 8);
        SoundPlayAt(0x2D, &self->mControl->mPosition, 1);
    } else if (flags & kLoneGunShown) {
        TransformMove(&sLoneMuzzle);
    }
}

static void LoneGunEnd(LoneGun* self) {
    fn_7F042AAC(&self->mBody);
}

static s32 LoneGunInit(LoneGun* self, Body* owner, s32 part) {
    Body* body = &self->mBody;

    fn_7F04272C(body, 0x6174AD, 0x12);
    fn_7F042B20(body, &self->mLighting);
    fn_7F042B74(body, owner, part);
    return 0;
}

void* fn_7F43C674(Control* control, Body* body, s32 part, s32* flags) {
    LoneGun* self = ActorNew(6, 0x2000, sizeof(LoneGun), 0);

    if (self != NULL) {
        ActorSetFuncs(self, (ActorFunc)LoneGunUpdate, (ActorFunc)LoneGunEnd);
        if (LoneGunInit(self, body, part) < 0) {
            ActorEnd(self);
            return NULL;
        }
        self->mControl = control;
        self->mOwner = body;
        self->mPart = part;
        self->mFlags = flags;
        self->xdc_ = 2;
    }
    return self;
}
