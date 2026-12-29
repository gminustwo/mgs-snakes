#include "Engine/Actor.h"
#include "Engine/Channel.h"
#include "Engine/GameState.h"
#include "Engine/Light.h"
#include "Engine/Resource.h"
#include "Engine/System.h"
#include "Engine/Transform.h"
#include "Engine/Vector.h"
#include "Game/CountedExplosion.h"
#include "Game/Effects.h"
#include "Game/FallingPiece.h"
#include "Game/Grenade.h"
#include "Game/Ground.h"
#include "Game/HeldGrenade.h"
#include "Game/Items.h"
#include "Game/MerylAlly.h"
#include "Game/Status.h"
#include "Game/StunBlast.h"
#include "Game/Walls.h"
#include "Game/WeaponUse.h"
#include "Sdk/MTX.h"

/* A chaff, stun or hand grenade or an empty magazine in Snake's hand: its models, its fuse once the pin is out, and how it is thrown. What
   flies is an actor of its own (fn_7F23E814). */

enum { kChaff = 0, kStun = 1, kMagazine = 2, kGrenade = 3, kGrenadeKinds = 4 };
enum { kFuse = 5 * 60, kPause = 30 };   /* frames */

/* The lower half of *mState; the upper half is 6 while he has it in his other hand (a guess). */
enum { kHolds = 0, kPullsPin = 1, kDrops = 3, kThrows = 12, kThrowsMost = 16 };

typedef struct GrenadeModels {
    s32 mModel;                     /* 0x0 */
    s32 mOwnModel;                  /* 0x4  for the first person */
} GrenadeModels;

typedef struct GrenadePieces {
    s32 mPin;                       /* 0x0  names, 0: none */
    s32 mLever;                     /* 0x4 */
} GrenadePieces;

typedef struct HeldGrenade {
    Actor mActor;                   /* 0x00 */
    Body mBody;                     /* 0x30  as the others see it */
    Body mOwnBody;                  /* 0x5C  as the first person does */
    Object* mPin;                   /* 0x88  or NULL */
    Object* mLever;                 /* 0x8C  or NULL */
    Control* mControl;              /* 0x90  Snake's */
    Body** mHolder;                 /* 0x94 */
    s32* mPart;                     /* 0x98  the part of him that holds it */
    u32* mState;                    /* 0x9C */
    s16 xa0_;                       /* 0xA0 */
    s16 mKind;                      /* 0xA2 */
    s16 mFuse;                      /* 0xA4  frames until it goes off */
    s16 mWait;                      /* 0xA6  until he takes the next one */
    s32 mIsArmed;                   /* 0xA8  the pin is out */
    Camera* mEyes;                  /* 0xAC */
    s32 mView;                      /* 0xB0  that shows him */
    s32 mHidden;                    /* 0xB4  the bit of Object.mFlags for it */
} HeldGrenade;
CHECK_SIZEOF(HeldGrenade, 0xB8);

static s32 sWeapons[kGrenadeKinds] = {10, 11, 16, 17};      /* of gWeaponNames */
static GrenadeModels sModels[kGrenadeKinds] = {{0x19952, 0x19952}, {0x1D952, 0x1D952}, {0x213311, 0x213311}, {0x1AAAE, 0x1AAAE}};
static GrenadePieces sPieces[kGrenadeKinds] = {{0x516723, 0x5ABA57}, {0x516B23, 0x6ABA57}, {0, 0}, {0x116839, 0x5F1157}};
static Vec4 sThrow = {0.0f, 48.0f, 70.0f, 0.0f};
static Vec4 sDrop = {0.0f, 16.0f, 32.0f, 0.0f};
static f32 sStrengthZ = 1.0f;
static f32 sStrengthY = 0.13f;
static Vec4 sMagazineAt = {17.5f, -115.9f, -1.2f, 0.0f};
static Vec4 sOtherHandAt = {-35.0f, 0.0f, 0.0f, 0.0f};

static Vec4* sMagazineAtPtr;        /* 8057FFD8 */
static GrenadePieces* sPiecesPtr;   /* 8057FFDC */
static GrenadeModels* sModelsPtr;   /* 8057FFE0 */

#define HIDE(object)                             \
    if ((object) != NULL) {                      \
        (object)->mFlags |= 3 * kObjectNotIn;    \
    }

#define COUNT_SHOT()                             \
    if (++gState->x168_ > 30000) {               \
        gState->x168_ = 30000;                   \
    }

static void HeldGrenadeUpdate(HeldGrenade* self) {
    Matrix matrix;
    Vec4 place;
    Vec4 way;
    Vec4 from;
    Angles angles;
    s32 kind;
    s32 view = self->mView;
    s32 hidden = self->mHidden;
    Matrix* hand;
    u32 state;
    s32 isOtherHand;
    s32 isOwn;

    MapSetCurrent(self->mControl->mMapBit);
    ObjectUseTextures(self->mBody.mObject, self->mControl->mMapBit);
    kind = self->mKind;
    isOtherHand = *self->mState >> 16 == 6;
    state = *self->mState & 0xFFFF;
    if (state == kPullsPin && self->mWait > 0) {
        self->mWait = 0;
    }
    if (self->mWait > 0) {
        self->mWait--;
    }
    SnakeStatusClear(0, 0x8000000000008000ULL);
    if (self->mWait > 0 || AmmoCount(sWeapons[kind]) == 0) {
        self->mBody.mObject->mFlags |= 3 * kObjectNotIn;
        self->mOwnBody.mObject->mFlags |= 3 * kObjectNotIn;
        HIDE(self->mPin);
        HIDE(self->mLever);
        return;
    }
    if (SnakeActorPtr->mObject->mFlags & hidden) {
        fn_7F042B74(&self->mOwnBody, *self->mHolder, *self->mPart);
        if (isOtherHand) {
            fn_7F042B74(&self->mOwnBody, *self->mHolder, 10);
        }
        isOwn = 1;
        hand = self->mOwnBody.mObject->mParent;
        self->mBody.mObject->mFlags |= kObjectNotIn << view;
        self->mBody.mObject->mFlags &= ~(kObjectNotIn << 1);
        angles = self->mEyes->mAngles;
    } else {
        fn_7F042B74(&self->mBody, *self->mHolder, *self->mPart);
        if (isOtherHand) {
            fn_7F042B74(&self->mBody, *self->mHolder, 10);
        }
        isOwn = 0;
        hand = self->mBody.mObject->mParent;
        self->mBody.mObject->mFlags &= ~(3 * kObjectNotIn);
        self->mOwnBody.mObject->mFlags |= kObjectNotIn << view;
        angles = self->mControl->mRotation;
    }
    if (self->mLever != NULL) {
        self->mLever->mMatrix = *hand;
        ObjectUseTextures(self->mLever, self->mControl->mMapBit);
        self->mLever->mFlags &= ~kObjectNotIn;
    }
    if (isOtherHand) {
        Vec4 at = sOtherHandAt;

        TransformSet(&SnakeActorPtr->mObject->mParts[10].mMatrix);
        TransformMove(&at);
        TransformGet2(&self->mBody.mObject->mMatrix);
        TransformSet(&lbl_80580B5C->mObject->mParts[10].mMatrix);
        TransformMove(&at);
        TransformGet2(&self->mOwnBody.mObject->mMatrix);
        self->mBody.mObject->mParent = NULL;
        self->mOwnBody.mObject->mParent = NULL;
    }
    if (self->mPin != NULL) {
        if (self->mIsArmed == 1 || (self->mIsArmed == 0 && state == kHolds && isOwn)) {
            self->mPin->mFlags |= kObjectNotIn;
        } else {
            if (isOtherHand) {
                if (isOwn) {
                    self->mPin->mMatrix = self->mOwnBody.mObject->mMatrix;
                } else {
                    self->mPin->mMatrix = self->mBody.mObject->mMatrix;
                }
            } else {
                self->mPin->mMatrix = *hand;
            }
            ObjectUseTextures(self->mPin, self->mControl->mMapBit);
            self->mPin->mFlags &= ~kObjectNotIn;
        }
    }
    if (self->mLever != NULL) {
        if (self->mIsArmed == 0 && state == kHolds && isOwn) {
            self->mLever->mFlags |= kObjectNotIn;
        } else {
            if (isOtherHand) {
                if (isOwn) {
                    self->mLever->mMatrix = self->mOwnBody.mObject->mMatrix;
                } else {
                    self->mLever->mMatrix = self->mBody.mObject->mMatrix;
                }
            } else {
                self->mLever->mMatrix = *hand;
            }
            ObjectUseTextures(self->mLever, self->mControl->mMapBit);
            self->mLever->mFlags &= ~kObjectNotIn;
        }
    }
    switch (state) {
    case kHolds:
        if (self->mIsArmed == 1) {
            Vec4 at;
            Vec4 toWall;

            if (SnakeStatus(1, 0) || SnakeStatus(2, 0)) {
                self->mOwnBody.mObject->mFlags &= ~(kObjectNotIn << view);
            }
            if (SnakeStatus(0x2000, 0) || !fn_7F2BBB3C() || GameStatus(0x78000000)) {
                self->mWait = 0;
                self->mFuse = kFuse;
                self->mIsArmed = 0;
                break;
            }
            if (kind == kMagazine || fn_7F2BBBE0() || SnakeStatus(0x3010000000000ULL, 0) || SnakeStatus(0x40000000, 0)) {
                break;
            }
            if (--self->mFuse != 0) {
                break;
            }
            /* it goes off in his hand */
            MatrixGetPlace(hand, &at);
            if (fn_7F10B744(self->mControl->mMap, &self->mControl->mPosition, &at, 0x4F, 0, 0)) {
                f32 length;

                fn_7F10B7A4(&toWall);
                length = VecLength(&toWall);
                if (length > 5.0f) {
                    VecSetLength(&toWall, &toWall, 0.0f, length - 4.0f);
                    PSVEC4Add(&self->mControl->mPosition, &toWall, &at);
                }
            }
            switch (kind) {
            case kGrenade:
                fn_7F23ADAC(&at, 3, 1000, 2000, 40, 10, sWeapons[kind], 0);
                fn_7F07AA5C(0, 0x8000000000008000ULL);
                break;
            case kChaff:
                NewCountedExplosion(hand);
                fn_7F23ADAC(&at, 3, 1000, 2000, 10, 2, sWeapons[kind], 11);
                fn_7F07AA5C(0, 0x8000000000008000ULL);
                break;
            case kStun:
                NewStunBlast(hand);
                fn_7F23ADAC(&at, 3, 10000, 10000, 0, 0, 11, 6);
                fn_7F23ADAC(&hand->mRow[3], 3, 20000, 20000, 0, 0, 46, 6);
                fn_7F23ADAC(&at, 1, 1000, 2000, 10, 2, 10, 11);
                fn_7F07AA5C(0, 0x8000000000008000ULL);
                break;
            case kMagazine:
                break;
            }
            AmmoUse(sWeapons[kind], 1);
            COUNT_SHOT();
            self->mWait = kPause;
            self->mFuse = kFuse;
            self->mIsArmed = 0;
        } else if (SnakeStatus(2, 0)) {
            self->mBody.mObject->mFlags |= kObjectNotIn << view;
            HIDE(self->mPin);
            HIDE(self->mLever);
        }
        break;
    case kPullsPin:
        self->mIsArmed = 1;
        if (self->mPin != NULL) {
            Vec4 velocity = {128.0f, 12.0f, 16.0f, 0.0f};

            if (!SnakeStatus(2, 0)) {
                TransformSet(&SnakeActorPtr->mObject->mParts[12].mMatrix);
                TransformDirections(&velocity, &velocity, 1);
                fn_7F27AEFC(&self->mPin->mMatrix, &lbl_7F493220, &velocity, sPiecesPtr[kind].mPin, 55, 0, 0.0f, 0.0f);
            }
            self->mPin->mFlags |= kObjectNotIn;
        }
        break;
    case kDrops:
    case kThrows:
    case kThrows + 1:
    case kThrows + 2:
    case kThrows + 3:
    case kThrowsMost:
        if (state != kDrops) {
            if (self->mIsArmed == 0) {
                break;
            }
            way = sThrow;
            if (SnakeStatus(0x20, 0)) {
                u32 strength = state - kThrows;

                way.z *= 2.0f + 0.8f * strength;
                way.y *= 0.4f + 0.05f * strength;
            } else {
                u32 strength = state - kThrows;

                way.z *= 1.0f + sStrengthZ * strength;
                way.y *= 1.0f + sStrengthY * strength;
            }
            if (SnakeStatus(0x40000000000ULL, 0)) {
                way.z *= -1.0f;
            }
        } else {
            if (self->mIsArmed == 0) {
                break;
            }
            way = sDrop;
        }
        if (kind != kMagazine) {
            place.x = hand->mRow[3].x;
            place.y = hand->mRow[3].y;
            place.z = hand->mRow[3].z;
        } else {
            TransformSet(hand);
            TransformMove(sMagazineAtPtr);
            TransformGet2(&matrix);
            MatrixGetPlace(&matrix, &place);
        }
        if (SnakeActorPtr->mObject->mFlags & kObjectNotIn) {
            from = lbl_80580AF8[0]->mEye;
        } else {
            MatrixGetPlace(&SnakeActorPtr->mObject->mParts[11].mMatrix, &from);
        }
        if (fn_7F10B744(self->mControl->mMap, &from, &place, 0xF, 0x84, 0x84)) {
            Vec4 toWall;
            f32 length;

            fn_7F10B7A4(&toWall);
            length = VecLength(&toWall);
            if (length > 10.0f) {
                VecSetLength(&toWall, &toWall, 0.0f, length - 10.0f);
            }
            PSVEC4Add(&from, &toWall, &place);
        }
        TransformMake(&place, &angles);
        TransformGet2(&matrix);
        if (!GameStatus(0x40000000)) {
            PSVEC4Scale(&way, &way, 1.0f + 0.03f * (gFrames % 6 - 4));
        }
        fn_7F23E814(&matrix, &way, 3, sWeapons[kind], sModelsPtr[kind].mModel, self->mFuse);
        COUNT_SHOT();
        if (self->mLever != NULL) {
            TransformSet(&matrix);
            TransformDirections(&way, &way, 1);
            way.x *= 0.9f;
            way.y *= 0.75f;
            way.z *= 0.9f;
            fn_7F27AEFC(&matrix, &lbl_7F493220, &way, sPiecesPtr[kind].mLever, 63, 0, 0.0f, 0.0f);
            self->mLever->mFlags |= kObjectNotIn;
        }
        AmmoUse(sWeapons[kind], 1);
        self->mWait = kPause;
        self->mFuse = kFuse;
        self->mIsArmed = 0;
        self->mBody.mObject->mFlags |= 3 * kObjectNotIn;
        self->mOwnBody.mObject->mFlags |= 3 * kObjectNotIn;
        break;
    }
    if (SnakeStatus(0x40000000, 0)) {
        HIDE(self->mPin);
        HIDE(self->mLever);
    }
}

static void HeldGrenadeEnd(HeldGrenade* self) {
    if (SnakeActorPtr != NULL) {
        ObjectDetach(SnakeActorPtr->mObject, self->mBody.mObject);
    }
    fn_7F042AAC(&self->mBody);
    fn_7F042AAC(&self->mOwnBody);
    lbl_80580B58 = NULL;
    lbl_80580B54 = NULL;
    if (self->mPin != NULL) {
        ObjectHide(self->mPin);
        ObjectFree(self->mPin);
    }
    if (self->mLever != NULL) {
        ObjectHide(self->mLever);
        ObjectFree(self->mLever);
    }
    SnakeStatusClear(0, 0x8000000000008000ULL);
}

static s32 HeldGrenadeInit(HeldGrenade* self, Body** holder, s32* part, s32 kind) {
    Body* body;
    s32 pin, lever;

    body = &self->mBody;
    fn_7F04272C(body, sModelsPtr[kind].mModel, 0x32);
    if (body->mObject == NULL) {
        return -1;
    }
    fn_7F042B74(body, SnakeActorPtr, 6);
    body = &self->mOwnBody;
    fn_7F04272C(body, sModelsPtr[kind].mOwnModel, 0x32);
    if (body->mObject == NULL) {
        return -1;
    }
    fn_7F042B74(body, *holder, *part);
    ObjectAttach(SnakeActorPtr->mObject, self->mBody.mObject);
    self->mEyes = lbl_80580AF8[lbl_80580AA4];
    self->mIsArmed = 0;
    if (SnakeActorPtr->mObject->mFlags & kObjectNotIn) {
        fn_7F07AA5C(0x40000000, 0);
    }
    self->mOwnBody.mObject->mFlags |= 3 * kObjectNotIn;
    lbl_80580B48 = sModelsPtr[kind].mModel;
    lbl_80580B58 = &self->mBody;
    lbl_80580B54 = &self->mOwnBody;
    self->mLever = NULL;
    self->mPin = NULL;
    pin = sPiecesPtr[kind].mPin;
    lever = sPiecesPtr[kind].mLever;
    if (pin != 0) {
        Object* object = self->mPin = ObjectNew(ResourceGet(ResourceId(pin, 'k')), 0x12, 0);

        if (object == NULL) {
            return -1;
        }
        object->mMatrix = *self->mBody.mObject->mParent;
        ObjectSetLighting(object, self->mBody.mObject->mLight);
        ObjectUseTextures(object, (*holder)->mTextureSet);
        ObjectShow(object);
        object->mFlags |= 3 * kObjectNotIn;
        object->mFlags &= ~kObjectNotIn;
    }
    if (lever != 0) {
        Object* object = self->mLever = ObjectNew(ResourceGet(ResourceId(lever, 'k')), 0x12, 0);

        if (object == NULL) {
            return -1;
        }
        object->mMatrix = *self->mBody.mObject->mParent;
        ObjectSetLighting(object, self->mBody.mObject->mLight);
        ObjectUseTextures(object, (*holder)->mTextureSet);
        ObjectShow(object);
        object->mFlags |= 3 * kObjectNotIn;
        object->mFlags &= ~kObjectNotIn;
    }
    return 0;
}

static void* HeldGrenadeNew(Control* control, Body** holder, s32* part, u32* state, s32 r7, s32 kind) {
    HeldGrenade* self;

    sModelsPtr = sModels;
    sPiecesPtr = sPieces;
    sMagazineAtPtr = &sMagazineAt;
    self = ActorNew(5, 0x2000, sizeof(HeldGrenade), 0x18);
    if (self != NULL) {
        ActorSetFuncs(self, (ActorFunc)HeldGrenadeUpdate, (ActorFunc)HeldGrenadeEnd);
        if (HeldGrenadeInit(self, holder, part, kind) < 0) {
            ActorEnd(self);
            return NULL;
        }
        self->mControl = control;
        self->mHolder = holder;
        self->mPart = part;
        self->mState = state;
        self->xa0_ = r7;
        self->mFuse = kFuse;
        self->mKind = kind;
        self->mView = lbl_80580AA4;
        self->mHidden = kObjectNotIn << self->mView;
    }
    return self;
}

void* NewHeldChaff(Control* control, Body** holder, s32* part, u32* state, s32 r7) {
    return HeldGrenadeNew(control, holder, part, state, r7, kChaff);
}

void* NewHeldStun(Control* control, Body** holder, s32* part, u32* state, s32 r7) {
    return HeldGrenadeNew(control, holder, part, state, r7, kStun);
}

void* NewHeldMagazine(Control* control, Body** holder, s32* part, u32* state, s32 r7) {
    return HeldGrenadeNew(control, holder, part, state, r7, kMagazine);
}

void* NewHeldGrenade(Control* control, Body** holder, s32* part, u32* state, s32 r7) {
    return HeldGrenadeNew(control, holder, part, state, r7, kGrenade);
}

void fn_7F249A20(Vec4 velocity, f32 z, f32 y) {
    sThrow.x = velocity.x;
    sThrow.y = velocity.y;
    sThrow.z = velocity.z;
    sStrengthZ = z;
    sStrengthY = y;
}

void fn_7F249A50(void) {
    sThrow.x = 0.0f;
    sThrow.y = 48.0f;
    sThrow.z = 70.0f;
    sStrengthZ = 1.0f;
    sStrengthY = 0.13f;
}
