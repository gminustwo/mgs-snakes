#include "Engine/Actor.h"
#include "Engine/Channel.h"
#include "Engine/Resource.h"
#include "Engine/Transform.h"
#include "Game/Body.h"
#include "Game/Control.h"
#include "Game/DroppedMagazine.h"
#include "Game/Effects.h"
#include "Game/Items.h"
#include "Game/Status.h"

/* The two magazines of somebody who loads his gun: the empty one that falls and the full one that he puts in. The motion says for each where it is
   now: four bits of the owner's number, see below. */

enum { kMagazineKinds = 13 };

/* The four lowest bits are the first magazine's, the next four the second one's. */
enum {
    kMagazineHidden = 0,
    kMagazineInGun = 1,
    kMagazineInHand = 2,
    kMagazineInGun2 = 3,            /* at another place of it */
    kMagazineFalls = 4,             /* an actor of its own goes on with it; for one frame */
    kMagazineEnds = 5,              /* the first one's only: the actor ends */
    kMagazineInHand2 = 6
};

typedef struct GunMagazines {
    Actor mActor;                   /* 0x00 */
    s32* mState;                    /* 0x30  the owner's number */
    Body* mGun;                     /* 0x34 */
    Body* mHolder;                  /* 0x38 */
    Object* mFirst;                 /* 0x3C */
    Object* mSecond;                /* 0x40 */
    s32 mKind;                      /* 0x44 */
} GunMagazines;
CHECK_SIZEOF(GunMagazines, 0x48);

static s32 sModels[16] = {
    0x612B2C, 0x612C70, 0x512DC4, 0x312E84, 0xA52912, 0xE12CAD, 0xE12B19, 0x612B2C,
    0x12F9C, 0x612C70, 0x512F63, 0x612FB6, 0x512F7F
};

/* Two parts of the body for each kind, the hands: the second one is that with the magazine. */
static s32 sParts[kMagazineKinds * 2] = {
    6, 10, 6, 10, 6, 10, 6, 10, 6, 10, 6, 10, 6, 10, 6, 10, 6, 10, 6, 10, 6, 10, 6, 10, 6, 10
};

/* For each kind: in the gun, in the hand, in the gun again, in the hand again. */
static Vec4 sPlaces[kMagazineKinds * 4] = {
    {20.0f, -264.0f, -27.0f}, {-17.5f, -102.5f, -12.5f},
    {17.5f, -102.5f, -12.5f}, {17.5f, -102.5f, -12.5f},
    {19.5f, 23.0f, -31.0f}, {-15.5f, -103.0f, -2.0f},
    {19.5f, -103.0f, -2.0f}, {19.5f, -103.0f, -2.0f},
    {17.5f, -115.9f, -1.2f}, {-17.5f, -110.0f, -11.2f},
    {17.5f, -115.9f, -1.2f}, {-67.5f, -100.0f, 0.0f},
    {17.5f, -112.5f, 85.0f}, {-25.0f, -102.0f, -70.0f},
    {17.5f, -112.5f, 85.0f}, {-67.5f, -100.0f, 0.0f},
    {20.0f, -225.0f, 0.0f}, {-17.0f, -90.0f, 0.0f},
    {20.0f, -225.0f, 0.0f}, {-17.0f, -90.0f, 0.0f},
    {9.0f, -125.0f, -10.0f}, {-9.0f, -125.0f, 1.0f},
    {9.0f, -125.0f, -10.0f}, {-9.0f, -125.0f, 1.0f},
    {20.0f, -264.0f, -27.0f}, {-17.5f, -102.5f, -12.5f},
    {17.5f, -102.5f, -12.5f}, {17.5f, -102.5f, -12.5f},
    {20.0f, -247.0f, -13.0f}, {-18.0f, -75.0f, -15.0f},
    {-17.5f, -102.5f, -12.5f}, {17.5f, -102.5f, -12.5f},
    {17.5f, -86.0f, 14.0f}, {-17.0f, -95.0f, 0.0f},
    {0.0f, 0.0f, 0.0f}, {-22.0f, -117.0f, -1.0f},
    {20.0f, -245.0f, -10.0f}, {-19.0f, -110.0f, -8.0f},
    {0.0f, 0.0f, 0.0f}, {-19.0f, -110.0f, -8.0f},
    {0.0f, 0.0f, 0.0f}, {0.0f, 0.0f, 0.0f},
    {0.0f, 0.0f, 0.0f}, {0.0f, 0.0f, 0.0f},
    {155.0f, 0.0f, -124.0f}, {-9.65f, -40.0f, -130.0f},
    {0.0f, 0.0f, 0.0f}, {-9.65f, -40.0f, -130.0f},
    {17.5f, -115.9f, -1.2f}, {-17.5f, -110.0f, -11.2f},
    {17.5f, -115.9f, -1.2f}, {-67.5f, -100.0f, 0.0f}
};
static Angles sTurns[kMagazineKinds * 4] = {
    {0, 0, 0}, {0, 0, 0}, {0, 0, 0}, {0, 0, 0},
    {0, 0, 0}, {0, 0, 0}, {0, 0, 0}, {0, 0, 0},
    {0, 0, 0}, {0, 0, 0}, {0, 0, 0}, {0, -1024, 0},
    {0, 0, 0}, {0, -1024, -1024}, {0, 0, 0}, {0, 0, 0},
    {20, 0, 0}, {20, 0, 0}, {0, 0, 0}, {0, 0, 0},
    {0, 0, 0}, {0, 0, 0}, {0, 0, 0}, {0, 0, 0},
    {0, 0, 0}, {0, 0, 0}, {0, 0, 0}, {0, 0, 0},
    {0, 0, 0}, {341, 0, 0}, {0, 0, 0}, {0, 0, 0},
    {0, 0, 0}, {171, 0, 0}, {0, 0, 0}, {0, -1024, 0},
    {30, 0, 0}, {30, 0, 0}, {0, 0, 0}, {0, 0, 0},
    {0, 0, 0}, {0, 0, 0}, {0, 0, 0}, {0, 0, 0},
    {3807, 3823, 4000}, {3413, 0, 0}, {0, 0, 0}, {3413, 0, 0},
    {3807, 3823, 4000}, {3413, 0, 0}, {0, 0, 0}, {3413, 0, 0}
};

#define FLAGS_SET(object, flags)                    \
    (object)->mFlags |= (flags);                    \
    (object)->mParts[0].mFlags |= (flags)

#define FLAGS_CLEAR(object, flags)                  \
    (object)->mFlags &= ~(flags);                   \
    (object)->mParts[0].mFlags &= ~(flags)

#define GO_TO(number)                               \
    TransformMove(&sPlaces[place + (number)]);      \
    TransformTurn(&sTurns[place + (number)])

static void TransformSetObject(Object* object);

static void GunMagazinesUpdate(GunMagazines* self) {
    s32 part;
    s32 place;
    s32 hidden;

    if (self->mState == NULL || self->mHolder == NULL || self->mFirst == NULL || self->mSecond == NULL) {
        ActorEnd(self);
        return;
    }
    if (self->mHolder->mShadow != NULL) {
        if (self->mHolder->mShadow->mFlags & kObjectNotIn && !GameStatus(0x10000000)) {
            self->mFirst->mFlags |= kObjectNotIn;
            self->mSecond->mFlags |= kObjectNotIn;
            self->mFirst->mParts[0].mFlags |= kObjectNotIn;
            self->mSecond->mParts[0].mFlags |= kObjectNotIn;
        }
    } else {
        if (self->mHolder->mObject->mFlags & kObjectNotIn && !GameStatus(0x10000000)) {
            self->mFirst->mFlags |= kObjectNotIn;
            self->mSecond->mFlags |= kObjectNotIn;
            self->mFirst->mParts[0].mFlags |= kObjectNotIn;
            self->mSecond->mParts[0].mFlags |= kObjectNotIn;
            self->mFirst->mParts[0].mFlags |= kObjectNotIn;
            self->mSecond->mParts[0].mFlags |= kObjectNotIn;
        }
    }
    self->mGun->mTextureSet = self->mHolder->mTextureSet;
    ObjectUseTextures(self->mFirst, self->mGun->mTextureSet);
    ObjectUseTextures(self->mSecond, self->mGun->mTextureSet);
    part = self->mKind * 2;
    place = self->mKind * 4;
    switch (*self->mState & 0xF) {
    case kMagazineHidden:
        FLAGS_SET(self->mFirst, 0x3000);
        TransformSetObject(self->mGun->mObject);
        break;
    case kMagazineInGun:
        FLAGS_CLEAR(self->mFirst, 0x3000);
        TransformSetObject(self->mGun->mObject);
        GO_TO(0);
        break;
    case kMagazineInHand:
        FLAGS_CLEAR(self->mFirst, 0x3000);
        TransformSet(&self->mHolder->mObject->mParts[sParts[part + 1]].mMatrix);
        GO_TO(1);
        break;
    case kMagazineInGun2:
        FLAGS_CLEAR(self->mFirst, 0x3000);
        TransformSetObject(self->mGun->mObject);
        GO_TO(2);
        break;
    case kMagazineFalls:
        FLAGS_CLEAR(self->mFirst, 0x3000);
        if (!(self->mGun->mObject->mFlags & kObjectNotIn)) {
            ActorLink(self, NewDroppedMagazine(&self->mFirst->mMatrix, self->mKind, self->mGun->mObject->mLight, self->mHolder->mTextureSet));
        }
        *self->mState &= ~4;
        break;
    case kMagazineEnds:
        FLAGS_SET(self->mFirst, 0x3000);
        ActorEnd(self);
        break;
    case kMagazineInHand2:
        /* the game's mistake: the first one's part is shown, not the second one's */
        self->mSecond->mFlags &= ~0x3000;
        self->mFirst->mParts[0].mFlags &= ~0x3000;
        TransformSet(&self->mHolder->mObject->mParts[sParts[part + 1]].mMatrix);
        GO_TO(3);
        break;
    }
    TransformToObject(self->mFirst);
    switch (*self->mState >> 4 & 0xF) {
    case kMagazineHidden:
        FLAGS_SET(self->mSecond, 0x3000);
        TransformSetObject(self->mGun->mObject);
        break;
    case kMagazineInGun:
        FLAGS_CLEAR(self->mSecond, 0x3000);
        TransformSetObject(self->mGun->mObject);
        GO_TO(0);
        break;
    case kMagazineInHand:
        FLAGS_CLEAR(self->mSecond, 0x3000);
        TransformSet(&self->mHolder->mObject->mParts[sParts[part + 1]].mMatrix);
        GO_TO(1);
        break;
    case kMagazineInGun2:
        FLAGS_CLEAR(self->mSecond, 0x3000);
        TransformSetObject(self->mGun->mObject);
        GO_TO(2);
        break;
    case kMagazineFalls:
        FLAGS_CLEAR(self->mSecond, 0x3000);
        if (!(self->mGun->mObject->mFlags & kObjectNotIn)) {
            ActorLink(self, NewDroppedMagazine(&self->mFirst->mMatrix, self->mKind, self->mGun->mObject->mLight, self->mHolder->mTextureSet));
        }
        *self->mState &= ~0x40;
        break;
    case kMagazineInHand2:
        FLAGS_CLEAR(self->mSecond, 0x3000);
        TransformSet(&self->mHolder->mObject->mParts[sParts[part + 1]].mMatrix);
        GO_TO(3);
        break;
    }
    TransformToObject(self->mSecond);
    hidden = self->mGun->mObject->mFlags & 0x3000;
    if (hidden) {
        self->mFirst->mFlags |= hidden;
        self->mSecond->mFlags |= self->mGun->mObject->mFlags & 0x3000;
    }
    if (!GameStatus(0x10000000) && self->mHolder == SnakeActorPtr) {
        if (self->mHolder->mObject->mParts[6].mFlags & kObjectNotIn) {
            self->mFirst->mFlags |= kObjectNotIn;
            self->mSecond->mFlags |= kObjectNotIn;
            self->mFirst->mParts[0].mFlags |= kObjectNotIn;
            self->mSecond->mParts[0].mFlags |= kObjectNotIn;
        }
        if (!(self->mHolder->mObject->mFlags & 0x1000000) || SnakeItemInUse() == 8 && !SnakeStatus(0x40000000, 0)) {
            self->mFirst->mFlags &= ~0x1000000;
            self->mSecond->mFlags &= ~0x1000000;
        } else {
            self->mFirst->mFlags |= 0x1000000;
            self->mSecond->mFlags |= 0x1000000;
        }
    }
}

static void TransformSetObject(Object* object) {
    if (object->mParent != NULL) {
        TransformSet(object->mParent);
    } else {
        TransformSet(&object->mMatrix);
    }
}

static void GunMagazinesEnd(GunMagazines* self) {
    if (self->mFirst != NULL) {
        if (!ActorIsEndedByLevel(self)) {
            ObjectDetach(self->mHolder->mObject, self->mFirst);
        }
        ObjectHide(self->mFirst);
        ObjectFree(self->mFirst);
    }
    if (self->mSecond != NULL) {
        if (!ActorIsEndedByLevel(self)) {
            ObjectDetach(self->mHolder->mObject, self->mSecond);
        }
        ObjectHide(self->mSecond);
        ObjectFree(self->mSecond);
    }
}

static s32 GunMagazinesInit(GunMagazines* self, s32* state, Body* holder, Body* gun, s32 kind) {
    Model* model;

    if (kind >= kMagazineKinds) {
        return -1;
    }
    self->mState = state;
    self->mHolder = holder;
    self->mGun = gun;
    self->mKind = kind;
    if (self->mKind > kMagazineKinds) {
        return -1;
    }
    model = ResourceGet(ResourceId(sModels[self->mKind], 'k'));
    self->mFirst = ObjectNew(model, 0x30, 0);
    if (self->mFirst == NULL) {
        return -1;
    }
    ObjectShow(self->mFirst);
    ObjectAttach(self->mHolder->mObject, self->mFirst);
    ObjectSetLighting(self->mFirst, self->mGun->mObject->mLight);
    self->mSecond = ObjectNew(model, 0x30, 0);
    if (self->mSecond == NULL) {
        return -1;
    }
    ObjectShow(self->mSecond);
    ObjectAttach(self->mHolder->mObject, self->mSecond);
    ObjectSetLighting(self->mSecond, self->mGun->mObject->mLight);
    self->mFirst->mShadowGroup = 1;
    self->mSecond->mShadowGroup = 1;
    return 0;
}

void* fn_7F275D10(s32* state, Body* holder, Body* gun, s32 kind) {
    GunMagazines* self = ActorNew(8, kActorNoLowMemory, sizeof(GunMagazines), 0x70);

    if (self != NULL) {
        ActorSetFuncs(self, (ActorFunc)GunMagazinesUpdate, (ActorFunc)GunMagazinesEnd);
        self->mActor.mFlags |= 0x80;
        self->mActor.mSibling = NULL;
        self->mActor.mOwner = NULL;
        self->mActor.mChild = NULL;
        self->mActor.mMessage = ActorDefaultMessage;
        if (GunMagazinesInit(self, state, holder, gun, kind) < 0) {
            ActorEnd(self);
            return NULL;
        }
    }
    return self;
}
