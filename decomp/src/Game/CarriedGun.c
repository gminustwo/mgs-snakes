#include "Engine/Actor.h"
#include "Engine/Ease.h"
#include "Engine/Matrix.h"
#include "Engine/Transform.h"
#include "Game/Body.h"
#include "Game/CarriedGun.h"
#include "Game/Effects.h"
#include "Game/Motion.h"

/* The gun of a guard: in one hand, in the other, on his back, or on its way there. */

typedef struct CarriedGun {
    Actor mActor;                   /* 0x00 */
    Body* mOwner;                   /* 0x30 */
    Body* mGun;                     /* 0x34 */
    s32* mFlags;                    /* 0x38  the owner's word, kGun... */
    u8 x3c_[0x14];
    s32 mActs;                      /* 0x50  bit 0: mAction is used */
    WeaponAction* mAction;          /* 0x54 */
    Vec4* mBackPlace;               /* 0x58  where it hangs on his back, seen from there */
    Angles* mBackAngles;            /* 0x5C */
    Vec4 mBackTurn;                 /* 0x60  the same in the world: a quaternion, */
    Vec4 mBackAt;                   /* 0x70  a place */
    Vec4 mHandTurn;                 /* 0x80  and in his hand */
    Vec4 mHandAt;                   /* 0x90 */
    Matrix mMatrix;                 /* 0xA0  where it is */
    s32 mState;                     /* 0xE0 */
    u32 mTime;                      /* 0xE4  frames in that state */
    s32 xe8_;                       /* 0xE8  1: made with kind 1 or 2 */
} CarriedGun;
CHECK_SIZEOF(CarriedGun, 0xEC);

enum { kInHand = 0, kGoesToBack = 1, kOnBack = 2, kGoesToHand = 4 };

enum { kBackPart = 2, kHandPart = 6, kOtherHandPart = 10 };

/* names of models */
enum { kGun1 = 0x1DA73, kGun2 = 0x190AB, kGun3 = 0xE8419B, kGun4 = 0x6174AD, kGun5 = 0x38D6E6 };

static Vec4 sPlace1 = {-200.0f, 110.0f, 200.0f, 0.0f};
static Angles sAngles1 = {-338, 790, 130};
static Vec4 sPlace2 = {-200.0f, 110.0f, 200.0f, 0.0f};
static Angles sAngles2 = {-338, 790, 130};
static Vec4 sPlace3 = {-100.0f, 0.0f, 250.0f, 0.0f};
static Angles sAngles3 = {-258, 890, 100};
static Vec4 sPlace4 = {-110.0f, 80.0f, 240.0f, 0.0f};
static Angles sAngles4 = {-338, 790, 130};
static Vec4 sPlaceKind = {50.0f, 20.0f, 235.0f, 0.0f};
static Angles sAnglesKind = {-338, 790, 130};

void GunPlace(Body* owner, Body* gun, s32 flags, s32 model) {
    Vec4* place;
    Angles* angles;

    if (flags & (kGunToBack | kGunOnBack)) {
        switch (model) {
        case kGun1:
            place = &sPlace1;
            angles = &sAngles1;
            break;
        case kGun2:
            place = &sPlace2;
            angles = &sAngles2;
            break;
        case kGun3:
            place = &sPlace3;
            angles = &sAngles3;
            break;
        case kGun4:
            place = &sPlace4;
            angles = &sAngles4;
            break;
        default:
            place = &sPlace1;
            angles = &sAngles1;
            break;
        }
        TransformSet(&owner->mObject->mParts[kBackPart].mMatrix);
        TransformMove(place);
        TransformTurn(angles);
        TransformToObject(gun->mObject);
    } else if (flags & kGunOtherHand) {
        TransformSet(&owner->mObject->mParts[kOtherHandPart].mMatrix);
        TransformToObject(gun->mObject);
    } else {
        TransformSet(&owner->mObject->mParts[kHandPart].mMatrix);
        TransformToObject(gun->mObject);
    }
}

static void CarriedGunFindBack(CarriedGun* self) {
    Matrix matrix;

    TransformSet(&self->mOwner->mObject->mParts[kBackPart].mMatrix);
    TransformMove(self->mBackPlace);
    TransformTurn(self->mBackAngles);
    TransformGet2(&matrix);
    fn_7F11365C(&self->mBackTurn, &matrix);
    MatrixReadPlace(&matrix, &self->mBackAt);
}

static void CarriedGunFindHand(CarriedGun* self) {
    Matrix hand;
    Matrix matrix;

    if (*self->mFlags & kGunOtherHand) {
        hand = self->mOwner->mObject->mParts[kOtherHandPart].mMatrix;
    } else {
        hand = self->mOwner->mObject->mParts[kHandPart].mMatrix;
    }
    matrix = hand;
    fn_7F11365C(&self->mHandTurn, &matrix);
    MatrixReadPlace(&matrix, &self->mHandAt);
}

static void CarriedGunToBack(CarriedGun* self, s32 frames, f32 part) {
    Matrix* now = &self->mGun->mObject->mMatrix;
    Vec4 from;
    Vec4 turn;
    Vec4 at;

    CarriedGunFindBack(self);
    MatrixReadPlace(now, &at);
    EaseFAllIn(&at, &self->mBackAt, frames, 3);
    fn_7F11365C(&from, now);
    fn_7F11383C(&turn, &from, &self->mBackTurn, part);
    fn_7F1139E4(&turn, &turn);
    fn_7F113430(&self->mMatrix, &turn);
    fn_7F173EC4(&at, &self->mMatrix);
}

static void CarriedGunToHand(CarriedGun* self) {
    Matrix* now = &self->mGun->mObject->mMatrix;
    Vec4 from;
    Vec4 turn;
    Vec4 at;

    CarriedGunFindHand(self);
    MatrixReadPlace(now, &at);
    EaseFAllIn(&at, &self->mHandAt, 8, 3);
    fn_7F11365C(&from, now);
    fn_7F11383C(&turn, &from, &self->mHandTurn, 0.5f);
    fn_7F1139E4(&turn, &turn);
    fn_7F113430(&self->mMatrix, &turn);
    fn_7F173EC4(&at, &self->mMatrix);
}

static void CarriedGunInHand(CarriedGun* self) {
    s32 flags = *self->mFlags;

    if (flags & kGunToBack) {
        self->mState = kGoesToBack;
        self->mTime = 0;
        return;
    }
    if (flags & kGunOnBack) {
        CarriedGunToBack(self, 1, 1.0f);
        self->mState = kOnBack;
        self->mTime = 0;
        return;
    }
    if (flags & kGunOtherHand) {
        self->mMatrix = self->mOwner->mObject->mParts[kOtherHandPart].mMatrix;
    } else {
        self->mMatrix = self->mOwner->mObject->mParts[kHandPart].mMatrix;
    }
    self->mTime++;
}

static void CarriedGunGoesToBack(CarriedGun* self) {
    CarriedGunToBack(self, 8 - self->mTime, 0.2f);
    if (self->mTime >= 8) {
        self->mState = kOnBack;
        self->mTime = 0;
    }
    self->mTime++;
}

static void CarriedGunOnBack(CarriedGun* self) {
    CarriedGunToBack(self, 1, 1.0f);
    if (!(*self->mFlags & (kGunToBack | kGunOnBack))) {
        self->mState = kGoesToHand;
        self->mTime = 0;
    }
    self->mTime++;
}

static void CarriedGunGoesToHand(CarriedGun* self) {
    s32 flags;

    CarriedGunToHand(self);
    flags = *self->mFlags;
    if (flags & kGunToBack) {
        self->mState = kGoesToBack;
        self->mTime = 0;
        return;
    }
    if (flags & kGunOnBack) {
        CarriedGunToBack(self, 1, 1.0f);
        self->mState = kOnBack;
        self->mTime = 0;
        return;
    }
    if (self->mTime > 1) {
        self->mState = kInHand;
        self->mTime = 0;
    }
    self->mTime++;
}

static void CarriedGunMove(CarriedGun* self) {
    switch (self->mState) {
    case kInHand:
        CarriedGunInHand(self);
        break;
    case kGoesToBack:
        CarriedGunGoesToBack(self);
        break;
    case kOnBack:
        CarriedGunOnBack(self);
        break;
    case kGoesToHand:
        CarriedGunGoesToHand(self);
        break;
    }
}

static void CarriedGunShow(CarriedGun* self) {
    if (self->mOwner->mObject->mFlags & 0x3000) {
        self->mGun->mObject->mFlags |= 0x3000;
    } else if (*self->mFlags & kGunShown) {
        self->mGun->mObject->mFlags &= ~0x3000;
    } else {
        self->mGun->mObject->mFlags |= 0x3000;
    }
    fn_7F173C6C(self->mGun, self->mOwner->mTextureSet);
}

/* The game also tests xe8_ first and does nothing then: what stood there left a nop. */
static void CarriedGunUpdate(CarriedGun* self) {
    CarriedGunMove(self);
    CarriedGunShow(self);
    TransformSet(&self->mMatrix);
    if (self->mActs & 1) {
        WeaponActionUpdate(self->mAction);
        TransformSet(&self->mMatrix);
        TransformToObject(self->mGun->mObject);
    } else {
        TransformToObject(self->mGun->mObject);
    }
}

static void CarriedGunEnd(CarriedGun* self) {
    if (!ActorIsEndedByLevel(self)) {
        ObjectDetach(self->mOwner->mObject, self->mGun->mObject);
    }
    fn_7F042AAC(self->mGun);
}

static s32 CarriedGunInit(CarriedGun* self, Body* owner, Body* gun, s32 model, s32* flags, WeaponAction* action, s32 kind) {
    self->mOwner = owner;
    self->mGun = gun;
    self->mFlags = flags;
    self->mAction = action;
    if (*self->mFlags & kGunPlain) {
        self->mActs = 0;
        fn_7F04272C(gun, model, 0x12);
    } else {
        switch (model) {
        case kGun1:
            WeaponActionInit(action, gun, owner, kHandPart, 0x32, model);
            self->mActs |= 1;
            break;
        case kGun2:
            WeaponActionInit(action, gun, owner, kHandPart, 0x81, model);
            self->mActs |= 3;
            break;
        case kGun3:
            WeaponActionInit(action, gun, owner, kHandPart, 0x82, model);
            self->mActs |= 5;
            break;
        case kGun5:
            WeaponActionInit(action, gun, owner, kHandPart, 0x83, model);
            self->mActs = 1;
            break;
        default:
            self->mActs = 0;
            fn_7F04272C(gun, model, 0x12);
            break;
        }
    }
    switch (model) {
    case kGun1:
        self->mBackPlace = &sPlace1;
        self->mBackAngles = &sAngles1;
        break;
    case kGun2:
        self->mBackPlace = &sPlace2;
        self->mBackAngles = &sAngles2;
        break;
    case kGun3:
        self->mBackPlace = &sPlace3;
        self->mBackAngles = &sAngles3;
        break;
    case kGun4:
        self->mBackPlace = &sPlace4;
        self->mBackAngles = &sAngles4;
        break;
    default:
        self->mBackPlace = &sPlace1;
        self->mBackAngles = &sAngles1;
        break;
    }
    if (kind == 1 || kind == 2) {
        self->mBackPlace = &sPlaceKind;
        self->mBackAngles = &sAnglesKind;
        self->xe8_ = 1;
    }
    if (*self->mFlags & (kGunToBack | kGunOnBack)) {
        TransformSet(&self->mOwner->mObject->mParts[kBackPart].mMatrix);
        TransformMove(self->mBackPlace);
        TransformTurn(self->mBackAngles);
        TransformToObject(self->mGun->mObject);
        self->mState = kGoesToBack;
    } else if (*self->mFlags & kGunOtherHand) {
        TransformSet(&self->mOwner->mObject->mParts[kOtherHandPart].mMatrix);
        TransformToObject(self->mGun->mObject);
        self->mState = kInHand;
    } else {
        TransformSet(&self->mOwner->mObject->mParts[kHandPart].mMatrix);
        TransformToObject(self->mGun->mObject);
        self->mState = kInHand;
    }
    ObjectSetLighting(gun->mObject, owner->mObject->mLight);
    ObjectAttach(owner->mObject, gun->mObject);
    if (self->mActs & 1) {
        self->mAction->mObject->mParent = &self->mMatrix;
        WeaponActionUpdate(self->mAction);
    }
    self->mTime = 0;
    if (owner->mObject->mFlags & 0x4000080) {
        ActorLink(self, fn_7F2D02B8(gun->mObject, 0));
    }
    return 0;
}

void* NewCarriedGun(Body* owner, Body* gun, s32 model, s32* flags, WeaponAction* action, s32 kind) {
    CarriedGun* self = ActorNew(8, 0x4000, sizeof(CarriedGun), 0x40);

    if (self != NULL) {
        ActorSetFuncs(self, (ActorFunc)CarriedGunUpdate, (ActorFunc)CarriedGunEnd);
        self->mActor.mFlags |= 0x80;
        self->mActor.mSibling = NULL;
        self->mActor.mOwner = NULL;
        self->mActor.mChild = NULL;
        self->mActor.mMessage = ActorDefaultMessage;
        if (CarriedGunInit(self, owner, gun, model, flags, action, kind) < 0) {
            ActorEnd(self);
            return NULL;
        }
    }
    return self;
}
