#include "Engine/Actor.h"
#include "Engine/Transform.h"
#include "Game/Body.h"
#include "Game/Control.h"
#include "Game/Effects.h"
#include "Game/Ground.h"
#include "Game/SoundPlace.h"
#include "Game/Tank.h"
#include "Game/Target.h"

/* A shell that the tank fires: it flies straight, or after a place that moves, until it hits somebody or a wall or has flown far enough. */

typedef struct TankShell {
    struct Actor* mNext;            /* 0x000  an Actor's first fields */
    u8 mActor[0x1C];
    Control mControl;               /* 0x020 */
    u8 x100_[0xB0];
    Body mBody;                     /* 0x1B0 */
    Lighting mLighting;              /* 0x1DC */
    u8 x25c_[4];
    Target mTarget;                 /* 0x260 */
    TargetDamage mDamage;           /* 0x320 */
    Matrix mStart;                  /* 0x340 */
    Vec4* mAim;                     /* 0x380  NULL: straight ahead */
    Vec4 mBefore;                   /* 0x384 */
    s32 mForce;                     /* 0x394 */
    s32 mFrames;                    /* 0x398  how long it flies */
    s32 mSpeed;                     /* 0x39C */
    s32* mResult;                   /* 0x3A0  1: hit somebody, 2: a wall, 3: nothing */
    s32 mAge;                       /* 0x3A4 */
    s32 mSize;                      /* 0x3A8 */
    s32 mHasHit;                    /* 0x3AC */
    u8 mTrail;                      /* 0x3B0  3: its smoke may go */
    u8 x3b1_[0xF];
} TankShell;
CHECK_OFFSETOF(TankShell, mTarget, 0x260);
CHECK_OFFSETOF(TankShell, mBefore, 0x384);
CHECK_SIZEOF(TankShell, 0x3C0);

#define MAX(a, b) ((a) > (b) ? (a) : (b))

static void TankShellUpdate(TankShell* self);
static void TankShellEnd(TankShell* self);

static void TankShellHit(Target* attack, Target* target, void* data) {
    TankShell* self = data;

    *self->mResult = 1;
    self->mHasHit = 1;
}

void* NewTankShell(s32 name, Matrix* from, s32 side, Vec4* aim, s32 force, s32 range, s32 speed, s32* result) {
    TankShell* self = ActorNew(6, 0x2000, sizeof(TankShell), 0);
    Vec4 at, ahead;
    Model* model;

    if (self == NULL) {
        return NULL;
    }
    self->mAim = aim;
    self->mForce = force;
    self->mFrames = range / speed;
    self->mSpeed = speed;
    self->mResult = result;
    ActorSetFuncs(self, (ActorFunc)TankShellUpdate, (ActorFunc)TankShellEnd);
    if (fn_7F022FB4(&self->mControl, 0, 0, 2) < 0) {
        ActorEnd(self);
        return NULL;
    }
    self->mStart = *from;
    TransformSet(from);
    at = lbl_7F493220;
    ahead.x = 0.0f;
    ahead.y = 0.0f;
    ahead.z = 100.0f;
    TransformPoints(&at, &at, 1);
    TransformPoints(&ahead, &ahead, 1);
    ahead.x -= at.x;
    ahead.y -= at.y;
    ahead.z -= at.z;
    self->mControl.mRotation.x = -YawOf(ahead.y, SqrtAbs(ahead.x * ahead.x + ahead.z * ahead.z));
    self->mControl.mRotation.y = YawOf(ahead.x, ahead.z);
    self->mControl.mRotation.z = 0;
    self->mControl.mTurn = self->mControl.mRotation;
    self->mControl.mPosition.x = from->mRow[3].x;
    self->mControl.mPosition.y = from->mRow[3].y;
    self->mControl.mPosition.z = from->mRow[3].z;
    fn_7F04272C(&self->mBody, name, 0x112);
    fn_7F042B20(&self->mBody, &self->mLighting);
    model = self->mBody.mObject->mModel;
    at.x = model->mMax.x - model->mMin.x;
    at.y = model->mMax.y - model->mMin.y;
    at.z = model->mMax.z - model->mMin.z;
    fn_7F023F7C(&self->mControl, at.x, at.y, at.z);
    self->mSize = MAX(at.x, at.y);
    self->mSize = MAX(self->mSize, at.z);
    self->mSize = MAX(self->mSize, self->mSpeed);
    self->mSize = self->mSize * 3 / 5;
    at.x = self->mSize;
    at.y = self->mSize;
    at.z = self->mSize;
    TargetInit(&self->mTarget, 0x1000001, gCurrentMap, side, &at, &lbl_7F493220);
    at.x = 0.0f;
    at.y = 0.0f;
    at.z = 0.0f;
    TransformMake(&at, &self->mControl.mRotation);
    at.x = 0.0f;
    at.y = 0.0f;
    at.z = self->mSpeed / 10;
    TransformPoints(&at, &at, 1);
    TargetSetKind(&self->mTarget, 0x200);
    TargetSetDamage(&self->mTarget, &self->mDamage, 0, 0, 5, self->mForce, &at);
    TargetSetFunc(&self->mTarget, TankShellHit, self);
    fn_7F183A90(&self->mBody.mObject->mMatrix, &self->mTrail, 500, 250, 1000);
    return self;
}

static void TankShellUpdate(TankShell* self) {
    Vec4 at, next;
    s32 length;
    s32 wall = 0;

    if (!self->mHasHit) {
        self->mBefore = self->mControl.mPosition;
        fn_7F023170(&self->mControl);
        fn_7F0427FC(&self->mBody);
        LightsAt(&self->mControl.mPosition, &self->mLighting, &self->mBody.mObject->mLights);
        TargetSetPlace(&self->mTarget, &self->mControl.mPosition, gCurrentMap);
        TargetAdd(&self->mTarget);
        self->mAge++;
        if (self->mAim == NULL) {
            TransformMake(&self->mControl.mPosition, &self->mControl.mRotation);
            at.x = 0.0f;
            at.y = 0.0f;
            at.z = self->mSpeed;
            TransformDirections(&at, &self->mControl.mStep, 1);
        } else {
            at.x = -(self->mControl.mPosition.x - self->mAim->x);
            at.y = -(self->mControl.mPosition.y - self->mAim->y);
            at.z = -(self->mControl.mPosition.z - self->mAim->z);
            length = SqrtAbs(at.x * at.x + at.y * at.y + at.z * at.z);
            if (length == 0) {
                length = 1;
            }
            self->mControl.mStep.x = at.x * self->mSpeed / length;
            self->mControl.mStep.y = at.y * self->mSpeed / length;
            self->mControl.mStep.z = at.z * self->mSpeed / length;
            self->mControl.mTurn.x = -YawOf(at.y, SqrtAbs(at.x * at.x + at.z * at.z));
            self->mControl.mTurn.y = YawOf(at.x, at.z);
            self->mControl.mTurn.z = 0;
        }
        if (self->mAge > 5) {
            next.x = self->mControl.mPosition.x + self->mControl.mStep.x;
            next.y = self->mControl.mPosition.y + self->mControl.mStep.y;
            next.z = self->mControl.mPosition.z + self->mControl.mStep.z;
            next.w = 1.0f;
            if (fn_7F10B744(gCurrentMap, &self->mControl.mPosition, &next, 0x4F, 0, 0)) {
                wall = 1;
            }
        }
        if (wall > 0 || self->mAge >= self->mFrames
            || self->mControl.mPosition.x < -27000.0f || self->mControl.mPosition.x > 27000.0f
            || self->mControl.mPosition.y < -27000.0f || self->mControl.mPosition.y > 27000.0f
            || self->mControl.mPosition.z < -27000.0f || self->mControl.mPosition.z > 27000.0f) {
            if (wall > 0) {
                *self->mResult = 2;
            } else {
                *self->mResult = 3;
            }
            SoundPlayVolume(&self->mControl.mPosition, 0x5F7, 63);
            fn_7F23B434(&self->mControl.mPosition, 1, 2000, 3000, 5, 5, 17);
            self->mTrail = 3;
            ActorEnd(self);
        }
    } else {
        SoundPlayVolume(&self->mControl.mPosition, 0x5F7, 63);
        fn_7F23B434(&self->mControl.mPosition, 1, 2000, 3000, 5, 5, 17);
        self->mTrail = 3;
        ActorEnd(self);
    }
}

static void TankShellEnd(TankShell* self) {
    fn_7F023E10(&self->mControl);
    fn_7F042AAC(&self->mBody);
}
