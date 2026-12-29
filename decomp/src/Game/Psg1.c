#include "Engine/Actor.h"
#include "Engine/GameState.h"
#include "Engine/NameHash.h"
#include "Engine/Object.h"
#include "Engine/Pad.h"
#include "Engine/Transform.h"
#include "Game/Body.h"
#include "Game/Camera.h"
#include "Game/Control.h"
#include "Game/Effects.h"
#include "Game/Items.h"
#include "Game/PadVibration.h"
#include "Game/Sights.h"
#include "Game/Situation.h"
#include "Game/SoundPlace.h"
#include "Game/WeaponUse.h"
#include "Game/ZoomCamera.h"
#include "Sdk/MTX.h"
#include "Sound/Voice.h"

/* The PSG1 in Snake's hands, and the one that puts to sleep: the view through its scope, the shot and its kick. */

enum { kModel = 0x1CEC7, kModelFlags = 0x32 };
enum { kHand = 6 };                 /* the part of Snake that holds it */

typedef struct Psg1 {
    Actor mActor;                   /* 0x00 */
    Body mBody;                     /* 0x30 */
    Body mOwnBody;                  /* 0x5C  the one that only the first person sees (a guess), always hidden here */
    Control* mControl;              /* 0x88  Snake's */
    Body* mHolder;                  /* 0x8C */
    s32 mPart;                      /* 0x90 */
    s32* mState;                    /* 0x94  2: a shot */
    s32 x98_;                       /* 0x98 */
    s32 mWait;                      /* 0x9C  frames until the next magazine is in */
    Camera* mCamera;                /* 0xA0  the scope's */
    void* mZoom;                    /* 0xA4  what moves it */
    u8 xa8_[8];
    s32 mWeapon;                    /* 0xB0 */
    s32 mVolume;                    /* 0xB4  the shot's (a guess) */
    s32 mView;                      /* 0xB8  that shows him */
    s32 mHidden;                    /* 0xBC  the bit of Object.mFlags for it */
    f32 mKick;                      /* 0xC0  the zoom after a shot, */
    f32 mKickFrom;                  /* 0xC4  and before it */
    u8 mKickFlags;                  /* 0xC8  1: ready, 2: it goes back */
    u8 mHasShot;                    /* 0xC9 */
    void* xcc_;                     /* 0xCC */
} Psg1;
CHECK_SIZEOF(Psg1, 0xD0);

/* A shot throws the zoom back, and it comes again. */
static void Psg1Kick(Psg1* self) {
    Camera* camera = ViewCamera(0);

    if ((self->mHasShot & 1) && (self->mKickFlags & 1)) {
        self->mKickFrom = camera->mZoom;
        self->mKick = camera->mZoom;
        self->mKickFlags = 2;
        fn_7F27FBA4();
    }
    if (self->mKickFlags & 2) {
        if (self->mHasShot & 1) {
            camera->mZoom = self->mKickFrom;
            self->mKick = camera->mZoom = self->mKickFrom - camera->mZoom / 2.0f;
            self->mHasShot = 0;
        } else if (self->mKick < self->mKickFrom) {
            self->mKick += self->mKick / 4.0f;
            fn_7F27FB98(self->mKick);
            if (self->mKick > self->mKickFrom) {
                camera->mZoom = self->mKickFrom;
                self->mKick = self->mKickFrom;
                fn_7F27FB98(self->mKickFrom);
                fn_7F27FBA4();
            }
        } else {
            camera->mZoom = self->mKickFrom;
            self->mKick = self->mKickFrom;
            self->mKickFlags = 1;
        }
    }
}

static Vec4 sMuzzle = {0.0f, 600.0f, 0.0f, 0.0f};

static void Psg1Update(Psg1* self) {
    Matrix matrix;
    Vec4 at;
    Angles angles;
    void* more;
    s32 view = self->mView;
    s32 hidden = self->mHidden;
    void* zoom;

    MapSetCurrent(self->mControl->mMapBit);
    ObjectUseTextures(self->mBody.mObject, self->mControl->mMapBit);
    if (SnakeActorPtr->mObject->mFlags & hidden) {
        self->mBody.mObject->mFlags |= kObjectNotIn << view;
        if (self->mZoom == NULL) {
            zoom = fn_7F27FF9C(&self->mCamera, lbl_80580AF8[0], gPads, 0, 8.0f, 60.0f, 0.15f, 0xE4E634);
            if (zoom != NULL) {
                ActorLink(self, zoom);
                self->mZoom = zoom;
            }
            SituationFlagsClear(0x100);
            ActorLink(self, NewPsg1Sight(0));
        }
        if (self->xcc_ == NULL) {
            more = fn_7F280274(self->mCamera);
            if (more != NULL) {
                ActorLink(self, more);
                self->xcc_ = more;
            }
        }
    } else {
        self->mBody.mObject->mFlags &= ~(kObjectNotIn << view);
        return;
    }
    if (self->mZoom != NULL) {
        Matrix* parent = self->mBody.mObject->mParent;

        TransformSet(parent);
        PSMTX44Copy(parent, &matrix);
        Psg1Kick(self);
        if (self->mWait > 0) {
            if (--self->mWait == 0) {
                MagazineFill(self->mWeapon, 0);
                if (lbl_80580938 > 0) {
                    SoundPlayAt(0x2F, &self->mControl->mPosition, 1);
                }
            }
            return;
        }
        switch (*self->mState) {
        case 2:
            if (AmmoCount(self->mWeapon) == 0) {
                SnakeSound(0x87C, &self->mControl->mPosition, 1);
                break;
            }
            angles = self->mCamera->mAngles;
            angles.x -= 0x400;
            TransformMake(&self->mCamera->mEye, &angles);
            TransformGet2(&matrix);
            sMuzzle.x = 0.0f;
            sMuzzle.y = 0.0f;
            sMuzzle.z = 0.0f;
            TransformPoints(&sMuzzle, &at, 1);
            matrix.mRow[3].x = at.x;
            matrix.mRow[3].y = at.y;
            matrix.mRow[3].z = at.z;
            NewPadVibrationTimed(NameHash("rai_psg_fire"), 0);
            fn_7F27727C(&matrix, 0x4122, 2, 25, 5, 200000, 5500, self->mVolume);
            if (fn_80051BB0(lbl_8057FFF8, 0, 0)) {
                fn_80050B54(lbl_8057FFF8, 5);
            }
            if (self->mWeapon == kPsg1) {
                lbl_8057FFF8 = SnakeSound(0x1B, &self->mControl->mPosition, 1);
                NoiseMake(10, &self->mControl->mPosition, self->mControl->mMapBit);
            } else {
                lbl_8057FFF8 = SnakeSound(0xAB, &self->mControl->mPosition, 1);
                NoiseMake(5, &self->mControl->mPosition, self->mControl->mMapBit);
            }
            if (++gState->x168_ > 30000) {
                gState->x168_ = 30000;
            }
            AmmoUse(self->mWeapon, 1);
            if (MagazineUse() == 0) {
                self->mWait = 90;
            }
            self->mHasShot = 1;
            break;
        }
    }
}

static void Psg1End(Psg1* self) {
    if (SnakeActorPtr != NULL) {
        ObjectDetach(SnakeActorPtr->mObject, self->mBody.mObject);
    }
    fn_7F042AAC(&self->mBody);
    fn_7F042AAC(&self->mOwnBody);
    lbl_80580B54 = NULL;
    lbl_80580B58 = NULL;
    fn_7F27FBA4();
    ActorEndNowIfAlive(self->mZoom);
}


static s32 Psg1Init(Psg1* self, Body* holder, s32 part) {
    Body* body = &self->mBody;

    fn_7F04272C(body, kModel, kModelFlags);
    if (body->mObject == NULL) {
        return -1;
    }
    fn_7F042B74(body, SnakeActorPtr, kHand);
    ObjectAttach(SnakeActorPtr->mObject, self->mBody.mObject);
    body = &self->mOwnBody;
    fn_7F04272C(body, kModel, kModelFlags);
    if (body->mObject == NULL) {
        return -1;
    }
    fn_7F042B74(body, SnakeActorPtr, kHand);
    body->mObject->mFlags |= 3 * kObjectNotIn;
    lbl_80580B48 = kModel;
    lbl_80580B58 = &self->mBody;
    lbl_80580B54 = &self->mOwnBody;
    self->mKickFlags = 1;
    fn_7F27FBA4();
    SituationFlagsSet(0x100);
    return 0;
}

static void* Psg1New(Control* control, Body* holder, s32 part, s32* state, s32 r7, s32 weapon, s32 volume, s32 most) {
    Psg1* self = ActorNew(5, 0x2000, sizeof(Psg1), 0x18);

    if (self != NULL) {
        ActorSetFuncs(self, (ActorFunc)Psg1Update, (ActorFunc)Psg1End);
        self->mActor.mFlags |= 0x80;
        self->mActor.mSibling = NULL;
        self->mActor.mOwner = NULL;
        self->mActor.mChild = NULL;
        self->mActor.mMessage = ActorDefaultMessage;
        if (Psg1Init(self, holder, part) < 0) {
            ActorEnd(self);
            return NULL;
        }
        self->mWeapon = weapon;
        self->mVolume = volume;
        self->mControl = control;
        self->mHolder = holder;
        self->mPart = part;
        self->mState = state;
        self->x98_ = r7;
        MagazineFill(self->mWeapon, most);
        self->mView = lbl_80580AA4;
        self->mHidden = kObjectNotIn << self->mView;
    }
    return self;
}

void* NewPsg1(Control* control, Body* holder, s32 part, s32* state, s32 r7) {
    return Psg1New(control, holder, part, state, r7, kPsg1, 4, 20);
}

void* NewPsg1Tranquilizer(Control* control, Body* holder, s32 part, s32* state, s32 r7) {
    return Psg1New(control, holder, part, state, r7, kPsg1Tranquilizer, 1, 5);
}
