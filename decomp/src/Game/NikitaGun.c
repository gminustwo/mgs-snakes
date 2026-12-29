#include "Engine/Actor.h"
#include "Engine/Channel.h"
#include "Engine/GameState.h"
#include "Engine/Object.h"
#include "Engine/Script.h"
#include "Engine/Transform.h"
#include "Game/Body.h"
#include "Game/Camera.h"
#include "Game/CameraWork.h"
#include "Game/Control.h"
#include "Game/Items.h"
#include "Game/MerylAlly.h"
#include "Game/Nikita.h"
#include "Game/Situation.h"
#include "Game/Status.h"
#include "Game/WeaponUse.h"

/* The Nikita in Snake's hands; its missile is in Game/Nikita.c. While he looks along it, the one that the others see is hidden. */

enum { kModel = 0x1C5D4, kModelFlags = 0x12 };

typedef struct NikitaGun {
    Actor mActor;                   /* 0x000 */
    Body mBody;                     /* 0x030 */
    Body mOwnBody;                  /* 0x05C  the one for the first person (a guess) */
    Object* mObjects[2];            /* 0x088  never made here */
    Control* mControl;              /* 0x090  Snake's */
    Body** mHolder;                 /* 0x094 */
    u8 x98_[0x50];
    s32* mPart;                     /* 0x0E8  the part of him that holds it */
    s32* mState;                    /* 0x0EC  2: a shot; the others are what he does with it */
    s32 xf0_;                       /* 0x0F0 */
    s32 mView;                      /* 0x0F4  that shows him */
    s32 mHidden;                    /* 0x0F8  the bit of Object.mFlags for it */
    u8 xfc_[8];
    Camera* mCamera;                /* 0x104 */
    s32 mWait;                      /* 0x108  counted down, not used here */
    s32 x10c_;                      /* 0x10C */
    s32 x110_;                      /* 0x110  bits */
    s32 x114_;                      /* 0x114  these two: 0, 2 or 4 */
    s32 x118_;                      /* 0x118 */
} NikitaGun;
CHECK_SIZEOF(NikitaGun, 0x11C);

static void NikitaGunSound(NikitaGun* self) {
    NoiseMake(10, &self->mControl->mPosition, self->mControl->mMapBit);
    SnakeSound(0xAD, &self->mControl->mPosition, 1);
}

/* Its motions go on (a guess). */
static void NikitaGunMoveOn(NikitaGun* self) {
    self->mBody.mMotion->mLayers->mFlags &= ~2;
    self->mOwnBody.mMotion->mLayers->mFlags &= ~2;
    self->x10c_ = 0;
}

static void NikitaGunFollowMap(NikitaGun* self);

static Vec4 sMuzzle = {17.5f, -498.0f, 138.7f, 0.0f};

static void NikitaGunUpdate(NikitaGun* self) {
    Matrix matrix;
    Vec4 eye;
    s32 hidden = self->mHidden;
    Matrix* parent;

    NikitaGunFollowMap(self);
    if (SnakeActorPtr->mObject->mFlags & hidden) {
        fn_7F042B74(&self->mOwnBody, *self->mHolder, *self->mPart);
        parent = self->mOwnBody.mObject->mParent;
    } else {
        fn_7F042B74(&self->mBody, *self->mHolder, *self->mPart);
        parent = self->mBody.mObject->mParent;
    }
    self->mOwnBody.mObject->mFlags |= kObjectNotIn;
    self->mOwnBody.mObject->mFlags |= kObjectNotIn << 1;
    if (SnakeActorPtr->mObject->mFlags & kObjectNotIn) {
        self->mBody.mObject->mFlags |= kObjectNotIn;
        self->mBody.mObject->mFlags &= ~(kObjectNotIn << 1);
        if (gSnakeStatus & 1) {
            self->mOwnBody.mObject->mFlags &= ~kObjectNotIn;
        }
    } else {
        self->mBody.mObject->mFlags &= ~kObjectNotIn;
        self->mBody.mObject->mFlags &= ~(kObjectNotIn << 1);
        self->mOwnBody.mObject->mFlags |= kObjectNotIn;
    }
    if (SnakeStatus(2, 0)) {
        self->mOwnBody.mObject->mFlags |= kObjectNotIn;
        self->mOwnBody.mObject->mFlags |= kObjectNotIn << 1;
    }
    if (self->mWait > 0) {
        self->mWait--;
    }
    if (gNikitaState[0] == kNikitaFlies) {
        SituationFlagsClear(2);
    } else {
        SituationFlagsSet(2);
    }
    switch (*self->mState) {
    case 0:
        break;
    case 18:
        if (lbl_80558EF4 == 0) {
            NikitaGunMoveOn(self);
        }
        break;
    case 1:
        if (lbl_80558EF4 == 0) {
            gNikitaTimeLeft = gNikitaTime;
            if (SnakeActorPtr->mObject->mFlags & hidden) {
                SituationFlagsClear(2);
            }
        }
        break;
    case 2:
        if (AmmoCount(kNikita) == 0) {
            SnakeSound(4, &self->mControl->mPosition, 1);
        } else if (lbl_80558EF4 == 0) {
            TransformSet(parent);
            TransformMove(&sMuzzle);
            TransformGet2(&matrix);
            SituationFlagsClear(2);
            eye = lbl_80580AF8[0]->mEye;
            TransformMake(&eye, FirstPersonPitch);
            TransformGet2(&matrix);
            NewNikita(&matrix, self->mControl, 3, self->mView);
            NikitaGunSound(self);
        }
        break;
    case 4:
        self->x114_ = 4;
        self->x118_ = 4;
        break;
    case 6:
        self->x114_ = 2;
        self->x118_ = 2;
        break;
    case 7:
        self->x114_ = 0;
        self->x118_ = 0;
        self->x110_ = 3;
        break;
    case 20:
        self->x110_ &= ~1;
        break;
    case 3:
        self->x114_ = 0;
        self->x118_ = 0;
        self->x110_ = 0;
        break;
    }
}

static void NikitaGunFollowMap(NikitaGun* self) {
    s32 map = gCurrentMap = self->mControl->mMapBit;

    self->mBody.mTextureSet = map;
    ObjectUseTextures(self->mBody.mObject, map);
    self->mOwnBody.mTextureSet = map;
    ObjectUseTextures(self->mOwnBody.mObject, map);
}

static void NikitaGunEnd(NikitaGun* self) {
    if (SnakeActorPtr != NULL) {
        ObjectDetach(SnakeActorPtr->mObject, self->mBody.mObject);
    }
    if (self->mObjects[0] != NULL) {
        ObjectHide(self->mObjects[0]);
        ObjectFree(self->mObjects[0]);
    }
    if (self->mObjects[1] != NULL) {
        ObjectHide(self->mObjects[1]);
        ObjectFree(self->mObjects[1]);
    }
    fn_7F042AAC(&self->mBody);
    fn_7F042AAC(&self->mOwnBody);
    lbl_80580B58 = NULL;
    lbl_80580B54 = NULL;
    if (gState->mWeapon != 0 && gState->mWeapon != kNikita) {
        lbl_80580938 = 0;
    }
}

static s32 NikitaGunInit(NikitaGun* self, Body** holder, s32* part) {
    Body* body = &self->mBody;

    fn_7F04272C(body, kModel, kModelFlags);
    if (body->mObject == NULL) {
        return -1;
    }
    fn_7F042B74(body, *holder, *part);
    body = &self->mOwnBody;
    fn_7F04272C(body, kModel, kModelFlags);
    if (body->mObject == NULL) {
        return -1;
    }
    fn_7F042B74(body, *holder, *part);
    lbl_80580B48 = kModel;
    lbl_80580B58 = &self->mBody;
    lbl_80580B54 = &self->mOwnBody;
    ObjectAttach(SnakeActorPtr->mObject, self->mBody.mObject);
    self->mCamera = lbl_80580AF8[lbl_80580AA4];
    ActorLink(self, fn_7F2565A4());
    self->mOwnBody.mObject->mFlags |= 3 * kObjectNotIn;
    return 0;
}

static void* NikitaGunNew(Control* control, Body** holder, s32* part, s32* state, s32 r7) {
    NikitaGun* self = ActorNew(5, 0x2000, sizeof(NikitaGun), 0x18);

    if (self != NULL) {
        ActorSetFuncs(self, (ActorFunc)NikitaGunUpdate, (ActorFunc)NikitaGunEnd);
        self->mActor.mFlags |= 0x80;
        self->mActor.mSibling = NULL;
        self->mActor.mOwner = NULL;
        self->mActor.mChild = NULL;
        self->mActor.mMessage = ActorDefaultMessage;
        self->mControl = control;
        self->mHolder = holder;
        self->mPart = part;
        self->mState = state;
        self->xf0_ = r7;
        self->mView = lbl_80580AA4;
        self->mHidden = kObjectNotIn << self->mView;
        self->mWait = 0;
        if (NikitaGunInit(self, holder, part) < 0) {
            ActorEnd(self);
            return NULL;
        }
        lbl_80580934 = 0;
        lbl_80580938 = 0;
    }
    return self;
}

void* NewNikitaGun(Control* control, Body** holder, s32* part, s32* state, s32 r7) {
    SituationFlagsSet(2);
    return NikitaGunNew(control, holder, part, state, r7);
}

/* The script's command: how long a missile can fly. */
s32 NikitaCommand(void) {
    gNikitaTime = ScriptNumber('t', 21 * 60);
    return 0;
}
