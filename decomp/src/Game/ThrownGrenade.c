#include "Engine/Actor.h"
#include "Engine/Resource.h"
#include "Engine/Transform.h"
#include "Engine/Vector.h"
#include "Game/Blast.h"
#include "Game/Effects.h"
#include "Game/Ground.h"
#include "Game/Situation.h"
#include "Game/SoundPlace.h"
#include "Game/SparkTrail.h"
#include "Game/SpinTrail.h"
#include "Game/WaterEntry.h"
#include "Game/Watcher.h"
#include "Game/Walls.h"
#include "Sdk/MTX.h"

/* What guards throw or shoot at a place: it flies there in a curve, bounces and goes off. fn_7F384AF4, which makes it, is declared in
   Game/Effects.h. */

enum {                              /* the last parameter; 1 only disappears */
    kThrownGrenade = 0,
    kThrownStunGrenade = 2,
    kThrownShell = 3,               /* has another model and doesn't spin */
    kThrownLarge = 4                /* a guess: stronger, without the trail */
};

#define kFall (-9.0f)               /* millimeters per frame, per frame */

typedef struct ThrownGrenade {
    Actor mActor;                   /* 0x000 */
    Control mControl;               /* 0x030 */
    Object* mObject;                /* 0x110 */
    Lighting mLighting;             /* 0x114 */
    Vec4 mTo;                       /* 0x194 */
    Vec4 mFrom;                     /* 0x1A4 */
    Vec4 mStepBefore;               /* 0x1B4  the control's, in the last frame */
    Angles mTurn;                   /* 0x1C4 */
    s32 mTime;                      /* 0x1CC */
    s32 mIsThere;                   /* 0x1D0  1: the flight's time is over */
    f32 x1d4_;                      /* 0x1D4 */
    s32 mFlight;                    /* 0x1D8  how long it flies */
    s32 mFrames;                    /* 0x1DC  until it goes off, -1: when it is there */
    s32 mSide;                      /* 0x1E0  Target.mSide */
    s16 mBounces;                   /* 0x1E4 */
    s16 mKind;                      /* 0x1E6 */
    u8 x1e8_[8];
} ThrownGrenade;
CHECK_SIZEOF(ThrownGrenade, 0x1F0);

static void GrenadeBounce(ThrownGrenade* self) {
    if (self->mBounces < 2 && self->mControl.mWallCount) {
        Vec4 at;
        s32 kind = fn_7F10B7E4();

        fn_7F10B7C4(&at);
        if (kind != 1) {
            if (self->mBounces == 0) {
                self->mControl.mStep.y = 0.1f * VecLength(&self->mStepBefore);
                self->mControl.mStep.x *= 0.5f;
                self->mControl.mStep.z *= 0.5f;
                self->mControl.mPosition.y = at.y;
                self->mControl.mPosition.y += 50.0f;
                SoundPlayAt(0x2B, &self->mControl.mPosition, 1);
                ActorSendToChildren(self, 0xFF01, 0);
            }
            if (self->mBounces == 1 && at.y < self->mControl.mPosition.y) {
                self->mControl.mStep = lbl_7F493220;
                self->mControl.mPosition.y = at.y;
                self->mControl.mPosition.y += 40.0f;
                SoundPlayAt(0x2B, &self->mControl.mPosition, 1);
            }
            if (self->mBounces < 2) {
                self->mBounces++;
            }
        }
    }
}

static s32 GrenadeInitControl(ThrownGrenade* self) {
    Control* control = &self->mControl;

    if (fn_7F022FB4(control, 0, lbl_80580AA8, 0) < 0) {
        return -1;
    }
    fn_7F023F7C(control, 40, 80, 80);
    control->x9c_ = 0x84;
    control->xb4_ = 0x84;
    control->mFlags |= 0x3433;
    return 0;
}

static Vec4 sMiddle = {29.5f, -110.5f, 20.5f, 0.0f};        /* it spins about this point of the model */

static s32 GrenadeMove(ThrownGrenade* self) {
    Vec4 at;
    Vec4 place;
    Vec4 middle;

    if (self->mBounces != 2) {
        fn_7F023170(&self->mControl);
    }
    if (ControlIsNowhere(&self->mControl)) {
        return -1;
    }
    MatrixGetPlace(&self->mObject->mMatrix, &at);
    TransformMake(&at, &self->mTurn);
    TransformGet2(&self->mObject->mMatrix);
    TransformDirections(&sMiddle, &middle, 1);
    PSVEC4Subtract(&self->mControl.mPosition, &middle, &place);
    MatrixSetPlace(&place, &self->mObject->mMatrix);
    return 0;
}

static void GrenadeExplodeInWater(ThrownGrenade* self) {
    s32 reach = self->mTo.y == lbl_80556DEC ? 670.0f : 2000.0f;

    lbl_8058096C(&self->mControl.mPosition, self->mSide, reach, reach, 80, 10, 17, 0x39);
    SoundPlayAt(0x882, &self->mControl.mPosition, 0);
}

static void GrenadeGoOff(ThrownGrenade* self) {
    s32 force;

    if (fn_7F1328C4(lbl_80580B20)->mFlags & 0x48) {
        force = 80;
    } else {
        force = 40;
    }
    switch (self->mKind) {
    case kThrownGrenade:
        if (self->mTo.y <= lbl_80556DEC && lbl_8058096C != NULL) {
            GrenadeExplodeInWater(self);
        } else {
            fn_7F23ADAC(&self->mTo, self->mSide, 2000, 2000, force, 10, 17, 0x31);
        }
        break;
    case kThrownShell:
        if (self->mTo.y < lbl_80556DEC && lbl_8058096C != NULL) {
            lbl_8058096C(&self->mTo, self->mSide, 2000, 2000, 60, 10, 17, 0x31);
        } else {
            fn_7F23ADAC(&self->mTo, self->mSide, 2000, 2000, 60, 10, 17, 0x31);
        }
        break;
    case kThrownLarge:
        if (self->mTo.y <= lbl_80556DEC && lbl_8058096C != NULL) {
            GrenadeExplodeInWater(self);
        } else {
            fn_7F23ADAC(&self->mTo, self->mSide, 2000, 2000, 80, 10, 17, 0x31);
        }
        break;
    case kThrownStunGrenade:
        NewBlastTimed(&self->mTo, 1, 360);
        SoundPlayAt(0x42, &self->mControl.mPosition, 1);
        break;
    }
    ActorEnd(self);
}

static void ThrownGrenadeUpdate(ThrownGrenade* self) {
    self->mStepBefore = self->mControl.mStep;
    if (self->mIsThere == 0 && self->mFlight - 1 <= self->mTime) {
        self->mControl.mFlags = 0x3132;
        self->mIsThere = 1;
    }
    switch (self->mBounces) {
    case 2:
        break;
    case 0:
        if (self->mKind != kThrownShell) {
            self->mTurn.x += 0x80;
            self->mTurn.y += 0x80;
        }
        break;
    case 1:
        self->mTurn.x += 0x80;
        self->mTurn.y += 0x80;
        break;
    }
    GrenadeMove(self);
    ObjectUseTextures(self->mObject, gTextureSet);
    LightsAt(&self->mControl.mPosition, &self->mLighting, &self->mObject->mLights);
    if (self->mControl.mPosition.y < lbl_80556DEC) {
        self->mControl.mStep.x = 0.0f;
        self->mControl.mStep.y = -8.0f;
        self->mControl.mStep.z = 0.0f;
        self->mControl.mPosition.y = lbl_80556DEC;
        self->mTo.y = self->mControl.mPosition.y;
        GrenadeGoOff(self);
        return;
    }
    self->mControl.mStep.y += kFall;
    GrenadeBounce(self);
    if (self->mFlight - 1 <= self->mTime) {
        self->mControl.mStep.x *= 0.9f;
        self->mControl.mStep.z *= 0.9f;
    }
    if (self->mIsThere == 1) {
        self->mControl.mStep.x *= 0.5f;
        self->mControl.mStep.z *= 0.5f;
    }
    self->mTime++;
    if (self->mFrames == -1) {
        if (self->mIsThere == 1) {
            GrenadeGoOff(self);
        }
    } else if (self->mTime >= self->mFrames) {
        GrenadeGoOff(self);
    }
}

static void ThrownGrenadeEnd(ThrownGrenade* self) {
    if (self->mObject != NULL) {
        ObjectHide(self->mObject);
        ObjectFree(self->mObject);
    }
    fn_7F023E10(&self->mControl);
}

/* height: how high the curve is above its start */
static s32 ThrownGrenadeInit(ThrownGrenade* self, Vec4* from, Vec4* to, f32 height, s32 side, s32 frames, s16 kind) {
    Model* model;
    Vec4 way;
    GXColor color;
    f32 length, speed, flight;

    if (kind == kThrownShell) {
        model = ResourceGet(ResourceId(0xB932DA, 'k'));
    } else {
        model = ResourceGet(ResourceId(0x1AAAE, 'k'));
    }
    self->mObject = ObjectNew(model, 0x32, 0);
    ObjectShow(self->mObject);
    ObjectSetLighting(self->mObject, &self->mLighting);
    GrenadeInitControl(self);
    self->mControl.mPosition = *from;
    self->mFrom = self->mControl.mPosition;
    self->mTo = *to;
    PSVEC4Subtract(&self->mTo, from, &way);
    length = VecLength(&way);
    speed = sqrtf(2.0f * (height * AbsF(kFall)));
    flight = 2.0f * (speed / AbsF(kFall));
    VecSetLength(&way, &self->mControl.mStep, 0.0f, length / flight);
    if (kind == kThrownShell) {
        self->mTurn.x = 0x400;
        self->mTurn.y = VecYaw(&way);
    }
    self->mControl.mStep.y += speed;
    self->mTime = 0;
    self->mIsThere = 0;
    self->x1d4_ = -30000.0f;
    self->mFlight = flight;
    self->mFrames = frames;
    self->mSide = side;
    self->mBounces = 0;
    self->mKind = kind;
    color.r = 60;
    color.g = 60;
    color.b = 60;
    color.a = 27;
    if (kind == kThrownShell) {
        ActorLink(self, NewSpinTrail(&self->mControl.mPosition, color, 5.0f));
    } else if (kind != kThrownLarge) {
        ActorLink(self, NewSpinTrail(&self->mControl.mPosition, color, 5.0f));
    }
    ActorLink(self, NewSparkTrail(&self->mObject->mMatrix, frames));
    return 1;
}

void* fn_7F384AF4(Vec4* from, Vec4* to, f32 height, s32 side, s32 frames, s16 kind) {
    ThrownGrenade* self = ActorNew(6, 0x4000, sizeof(ThrownGrenade), 0x40);

    if (self != NULL) {
        ActorSetFuncs(self, (ActorFunc)ThrownGrenadeUpdate, (ActorFunc)ThrownGrenadeEnd);
        self->mActor.mFlags |= 0x80;
        self->mActor.mSibling = NULL;
        self->mActor.mOwner = NULL;
        self->mActor.mChild = NULL;
        self->mActor.mMessage = ActorDefaultMessage;
        if (ThrownGrenadeInit(self, from, to, height, side, frames, kind) < 0) {
            ActorEnd(self);
            return NULL;
        }
    }
    return self;
}
