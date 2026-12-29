#include "Engine/Actor.h"
#include "Engine/Matrix.h"
#include "Engine/Memory.h"
#include "Engine/Object.h"
#include "Engine/ObjectDraw.h"
#include "Engine/Transform.h"
#include "Game/Body.h"
#include "Game/Particles.h"
#include "Game/RollingModel.h"
#include "Runtime/String.h"
#include "Sdk/MTX.h"

/* A model of light whose picture runs over it as far as its owner moves it along its z: something that rolls (a guess). */

#define ABS(x) ((x) >= 0.0f ? (x) : -(x))

typedef struct RollingModel {
    Actor mActor;                   /* 0x00 */
    Matrix mPlace;                  /* 0x30 */
    Matrix mBefore;                 /* 0x70  where it was */
    Body mBody;                     /* 0xB0 */
    void* mTexCoords;               /* 0xDC  its own copy of the model's */
    f32 mScale;                     /* 0xE0 */
    u8 r, g, b, a;                  /* 0xE4 */
    Phases mPhases;                 /* 0xE8 */
} RollingModel;
CHECK_SIZEOF(RollingModel, 0xFC);

static u8 RollRun(RollingModel* self);
static void RollDropModel(RollingModel* self);

static void RollUpdate(RollingModel* self) {
    if (!RollRun(self)) {
        ActorEnd(self);
    }
}

static void RollEnd(RollingModel* self) {
    RollDropModel(self);
}

static u8 RollRun(RollingModel* self) {
    PhasesRun(&self->mPhases);
    return 1;
}

static void RollBegin(RollingModel* self) {
    PhasesBegin(&self->mPhases, 1);
}

static void RollStop(RollingModel* self) {
    self->mBody.mObject->mFlags |= 0x3000;
    PhasesBegin(&self->mPhases, 0);
}

static void RollSetPlace(RollingModel* self, const Matrix* place) {
    self->mBefore = self->mPlace;
    self->mPlace = *place;
}

static u32 sModels[3] = {0xCB7AD7, 0x971C66, 0xB71C66};

static u8 RollMakeModel(RollingModel* self, s32 kind) {
    s32 i, size;

    fn_7F04272C(&self->mBody, sModels[kind], 0);
    if (self->mBody.mObject == NULL) {
        return 0;
    }
    self->mBody.mObject->mFlags |= 0x3000;
    size = self->mBody.mObject->mModel->mTexCoordCount * 4;
    self->mTexCoords = HeapAlloc(2, NULL, size, 16);
    if (self->mTexCoords == NULL) {
        return 0;
    }
    for (i = 0; i < self->mBody.mObject->mPartCount; i++) {
        self->mBody.mObject->mParts[i].xdc_[2] = self->mTexCoords;
    }
    memcpy(self->mBody.mObject->mParts[0].xdc_[2], self->mBody.mObject->mModel->mTexCoords, size);
    ObjectSetAlpha(self->mBody.mObject, BlendMode(1));
    return 1;
}

static void RollDropModel(RollingModel* self) {
    if (self->mTexCoords != NULL) {
        GV_FreeMemory(self->mTexCoords);
    }
    fn_7F042AAC(&self->mBody);
}

static void RollShow(RollingModel* self) {
    self->mBody.mObject->mFlags &= ~0x3000;
}

static u8 RollFrame(RollingModel* self) {
    Matrix matrix;
    Vec4 along;
    Vec4 step;
    Vec4 size;
    f32 length, u, v;

    self->mBody.mObject->mColor.r = self->r;
    self->mBody.mObject->mColor.g = self->g;
    self->mBody.mObject->mColor.b = self->b;
    self->mBody.mObject->mColor.a = self->a;
    along = self->mPlace.mRow[2];
    VecNormalize(&along, &along);
    step.x = self->mPlace.mRow[3].x - self->mBefore.mRow[3].x;
    step.y = self->mPlace.mRow[3].y - self->mBefore.mRow[3].y;
    step.z = self->mPlace.mRow[3].z - self->mBefore.mRow[3].z;
    length = LengthFlat(&step);
    if (!(ABS(length) < 0.0001f)) {
        VecNormalize(&step, &step);
        u = self->mScale * (length * cosf(acosf(PSVECDotProduct(&step, &along))) / 570.93567f);
        v = 0.0f;
        ObjectScrollTexture(self->mBody.mObject, 4096.0f * u, v);
    }
    TransformSet(&self->mPlace);
    size.z = size.y = size.x = 10.0f;
    size.w = 1.0f;
    TransformScale(&size);
    TransformGet2(&matrix);
    self->mBody.mObject->mMatrix = matrix;
    return 1;
}

static PhaseFuncs sPhases[2] = {
    {NULL, NULL},
    {(void*)RollShow, (void*)RollFrame},
};

static s32 RollInit(RollingModel* self, const Matrix* place, s32 kind, u32 color, f32 scale) {
    self->mPlace = *place;
    self->mBefore = *place;
    self->mTexCoords = NULL;
    self->mScale = scale;
    self->r = color;
    self->g = color >> 8 & 0xFF;
    self->b = color >> 16 & 0xFF;
    self->a = (s32)(color >> 24 & 0xFF) * 255 / 128;
    PhasesInit(&self->mPhases, self, sPhases, 2);
    if (!RollMakeModel(self, kind)) {
        return -1;
    }
    return 0;
}

static s32 RollMessage(RollingModel* self, s32 message, s32 value) {
    switch (message) {
    case kRollShow:
        RollBegin(self);
        break;
    case kRollHide:
        RollStop(self);
        break;
    case kRollPlace:
        RollSetPlace(self, (const Matrix*)value);
        break;
    default:
        return ActorDefaultMessage(self, message, value);
    }
    return 0;
}

void* NewRollingModel(const Matrix* place, s32 kind, u32 color, f32 scale) {
    RollingModel* self;

    self = ActorNew(6, kActorNoLowMemory, sizeof(RollingModel), 0);
    if (self != NULL) {
        ActorSetFuncs(self, (ActorFunc)RollUpdate, (ActorFunc)RollEnd);
        self->mActor.mFlags |= 0x80;
        self->mActor.mSibling = NULL;
        self->mActor.mOwner = NULL;
        self->mActor.mChild = NULL;
        self->mActor.mMessage = ActorDefaultMessage;
        if (RollInit(self, place, kind, color, scale) < 0) {
            ActorEnd(self);
            return NULL;
        }
        ActorSetMessage(self, (ActorMessageFunc)RollMessage);
    }
    return self;
}
