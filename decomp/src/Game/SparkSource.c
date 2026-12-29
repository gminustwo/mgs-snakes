#include "Engine/System.h"
#include "Game/SparkSource.h"
#include "Engine/Matrix.h"
#include "Game/Camera.h"

void SparkSourceUpdate(SparkSource* self) {
    Matrix matrix;
    Vec4 before;
    Vec4 direction = {0.0f, 0.0f, 1.0f, 0.0f};
    Vec4 color;
    Angles spread = {0, 300, 300, 0};
    u8 isFrame = 0;

    matrix = self->mMatrix;
    matrix.mRow[3].x = matrix.mRow[3].y = matrix.mRow[3].z = 0.0f;
    MatrixApply(&matrix, &direction, &direction);
    color.x = (s32)(self->mColor & 0xFF);
    color.y = (s32)(self->mColor >> 8 & 0xFF);
    color.z = (s32)(self->mColor >> 16 & 0xFF);
    color.w = (s32)(self->mColor >> 24);
    self->mTime += lbl_7F47E5D0;
    if (self->mTime >= 1.0f) {
        self->mTime -= 1.0f;
        isFrame = 1;
    }
    before = self->mBefore;
    if (isFrame && self->mIsOn) {
        RushSparks* sparks = NewRushSparks(self->mCount, &self->mMatrix, &before, &spread, &color, self->mLife, &self->mTarget,
                                           &direction, 3.0f, self->mSpeed, 48.0f);

        ActorLink(self, sparks);
    }
    self->mBefore.x = self->mMatrix.mRow[3].x;
    self->mBefore.y = self->mMatrix.mRow[3].y;
    self->mBefore.z = self->mMatrix.mRow[3].z;
    if (self->mSmoke != NULL) {
        DriftSmokePlace(self->mSmoke, &self->mMatrix);
        DriftSmokeTurnOn(self->mSmoke, self->mIsOn);
    }
    self->mTarget = ViewGet(0)->mTarget;
}

void SparkSourceEnd(SparkSource* self) {
}

s32 SparkSourceMessage(void* p, s32 message, s32 value) {
    SparkSource* self = p;

    switch (message) {
    case 0:
        self->mIsOn = 1;
        self->mTime = 0.0f;
        break;
    case 1:
        self->mIsOn = 0;
        break;
    case 2: {
        s32 r = ((s32*)value)[1];
        s32 g = ((s32*)value)[2];
        s32 b = ((s32*)value)[3];
        s32 a = ((s32*)value)[4];

        if (r > 255) {
            r = 255;
        }
        if (g > 255) {
            g = 255;
        }
        if (b > 255) {
            b = 255;
        }
        if (a > 255) {
            a = 255;
        }
        self->mColor = (a << 24) | ((b & 0xFF) << 16) | ((g & 0xFF) << 8) | (r & 0xFF);
        break;
    }
    case 0x8000:
        self->mMatrix = *(Matrix*)value;
        break;
    default:
        return ActorDefaultMessage(self, message, value);
    }
    return 0;
}

SparkSource* NewSparkSource(Matrix* at, s32 speed, s32 count, s32 life, u32 color, s32 smokeLife, s32 smokeColor) {
    SparkSource* self = ActorNew(9, kActorNoLowMemory, sizeof(SparkSource), 0);

    if (self != NULL) {
        ActorSetFuncs(self, (ActorFunc)SparkSourceUpdate, (ActorFunc)SparkSourceEnd);
        self->mActor.mFlags |= 0x80;
        self->mActor.mSibling = NULL;
        self->mActor.mOwner = NULL;
        self->mActor.mChild = NULL;
        self->mActor.mMessage = ActorDefaultMessage;
        self->mMatrix = *at;
        self->mIsOn = 0;
        self->mCount = count;
        self->mColor = color;
        self->mSmokeColor = smokeColor;
        self->mAlpha = color >> 24;
        self->x60_ = 0;
        self->mLife = life;
        self->mSpeed = speed;
        self->mTarget = ViewGet(0)->mTarget;
        self->mSmoke = NewDriftSmoke(60, smokeLife, self->mSmokeColor);
        ActorLink(self, self->mSmoke);
        ActorSetMessage(self, SparkSourceMessage);
    }
    return self;
}
