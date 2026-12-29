#include "Engine/Actor.h"
#include "Engine/Channel.h"
#include "Engine/Message.h"
#include "Engine/Pad.h"
#include "Engine/Refraction.h"
#include "Engine/Transform.h"
#include "Engine/Vector.h"
#include "Game/Body.h"
#include "Game/BodyArcs.h"
#include "Game/Control.h"
#include "Game/Effects.h"
#include "Game/MantisThing.h"
#include "Game/SoundPlace.h"
#include "Game/Target.h"

/* What Psycho Mantis throws at Snake: a ball that bends the light. It grows at his hand, flies to where Snake was, and bursts there with
 * sparks and a light. */

enum { kBallGrows, kBallFlies, kBallBursts };       /* MantisBall.mState */

typedef struct MantisBall {
    struct Actor* mNext;            /* 0x000  an Actor's first fields */
    u8 mActor[0x1C];
    Control mControl;               /* 0x020 */
    u8 x100_[0xB0];                 /* 0x100  goes with the control */
    Body mBody;                     /* 0x1B0 */
    u8 x1dc_[4];
    Target mTarget;                 /* 0x1E0 */
    TargetDamage mDamage;           /* 0x2A0 */
    Matrix* mFrom;                  /* 0x2C0  where it grows */
    s32 mState;                     /* 0x2C4 */
    s32 mYaw;                       /* 0x2C8 */
    s32 mSpeed;                     /* 0x2CC */
    s32 mTime;                      /* 0x2D0  of the state */
    s32 mLife;                      /* 0x2D4 */
    Vec4 mScale;                    /* 0x2D8 */
    s32 mIsBent;                    /* 0x2E8  1: the refraction has it */
    s32 mHasHit;                    /* 0x2EC  1: it hit Snake */
    s32 x2f0_;                      /* 0x2F0 */
    u8 x2f4_[0xC];
} MantisBall;
CHECK_OFFSETOF(MantisBall, mTarget, 0x1E0);
CHECK_SIZEOF(MantisBall, 0x300);

typedef void (*BallFunc)(MantisBall* self, s32 time);

enum { kSnakeName = 0xF6D542 };                                         /* his target's, a guess */

void* fn_7F181458(const Vec4* at, s32 r4, s32 r5, s32 r6, s32 r7);      /* a flash (a guess) */


static void BallScale(Matrix* matrix, const Vec4* scale) {
    matrix->mRow[0].x *= scale->x;
    matrix->mRow[1].x *= scale->x;
    matrix->mRow[2].x *= scale->x;
    matrix->mRow[0].y *= scale->y;
    matrix->mRow[1].y *= scale->y;
    matrix->mRow[2].y *= scale->y;
    matrix->mRow[0].z *= scale->z;
    matrix->mRow[1].z *= scale->z;
    matrix->mRow[2].z *= scale->z;
}

/* Sets its step towards Snake's head and turns it as it was told. */
static void BallAim(MantisBall* self) {
    Vec4 to;
    Vec4 from;
    Vec4 way;
    f32 length;
    f32 yaw;
    f32 x, z;

    to.x = SnakeActorPtr->mObject->mParts[12].mMatrix.mRow[3].x;
    to.y = SnakeActorPtr->mObject->mParts[12].mMatrix.mRow[3].y;
    to.z = SnakeActorPtr->mObject->mParts[12].mMatrix.mRow[3].z;
    from = self->mControl.mPosition;
    VecSubtract(&to, &from, &way);
    VecSetLength(&way, &to, VecLength(&way), self->mSpeed);
    x = to.x * to.x;
    z = to.z * to.z;
    length = SqrtAbs(x + z);
    yaw = self->mYaw;
    self->mControl.mStep.x = length * AngleSin(yaw) / 4096.0f;
    self->mControl.mStep.z = length * AngleCos(yaw) / 4096.0f;
    self->mControl.mStep.y = to.y;
    self->mControl.mRotation = gNoAngles;
    self->mControl.mTurn = self->mControl.mRotation;
    self->mControl.mRotation.y = self->mControl.mTurn.y = yaw;
}

#ifdef __MWERKS__
#define ABS(x) __abs(x)
#else
#define ABS(x) __builtin_abs(x)
#endif

/* The angles that make a matrix. */
static void BallAngles(const Matrix* matrix, Angles* to) {
    s32 sine = -matrix->mRow[1].z;
    s32 cosine = SqrtAbs(0x1000000 - sine * sine);

    if (cosine < 0x80) {
        to->x = sine > 0 ? 0x400 : 0xC00;
        to->y = YawOf(-matrix->mRow[2].x, matrix->mRow[0].x);
        to->z = 0;
    } else {
        to->x = YawOf(sine, cosine) & 0xFFF;
        to->y = YawOf(4096.0f * matrix->mRow[0].z / cosine, 4096.0f * matrix->mRow[2].z / cosine) & 0xFFF;
        to->z = YawOf(4096.0f * matrix->mRow[1].x / cosine, 4096.0f * matrix->mRow[1].y / cosine) & 0xFFF;
    }
    if (ABS(to->z) > 0x400) {
        to->z = (to->z + 0x800) & 0xFFF;
        to->y = (to->y + 0x800) & 0xFFF;
        to->x = (0x800 - to->x) & 0xFFF;
    }
}

static void BallGrow(MantisBall* self, s32 time) {
    Matrix* from;

    if (*lbl_805577F8 & 4) {
        ActorEnd(self);
        return;
    }
    if (time == 0) {
        SoundPlayAt(0x6D5, &self->mControl.mPosition, 1);
    }
    from = self->mFrom;
    self->mControl.mPosition.x = from->mRow[3].x;
    self->mControl.mPosition.y = from->mRow[3].y;
    self->mControl.mPosition.z = from->mRow[3].z;
    BallAngles(from, &self->mControl.mRotation);
    self->mControl.mTurn = self->mControl.mRotation;
    TransformSet(from);
    TransformToObject(self->mBody.mObject);
    self->mScale.x += 0.06;
    self->mScale.y += 0.06;
    self->mScale.z += 0.06;
    BallScale(&self->mBody.mObject->mMatrix, &self->mScale);
    if (time == 46) {
        self->mTime = 0;
        self->mState++;
    }
}

/* A spark from it to one of Snake's bones. */
static void BallSparkTo(const Vec4* at, s32 bone) {
    Vec4 middle;
    Vec4 to;
    f32 size = 15.0f * RandomBothWays() + 30.0f;
    Vec4 color = {30.0f, 100.0f, 190.0f, 255.0f};

    to.x = SnakeActorPtr->mObject->mParts[bone].mMatrix.mRow[3].x;
    to.y = SnakeActorPtr->mObject->mParts[bone].mMatrix.mRow[3].y;
    to.z = SnakeActorPtr->mObject->mParts[bone].mMatrix.mRow[3].z;
    to.w = 1.0f;
    PSVEC4Add(&to, at, &middle);
    PSVEC4Scale(&middle, &middle, 0.5f);
    middle.x += 150.0f * RandomBothWays() + 50.0f;
    middle.y += 150.0f * RandomBothWays() + 100.0f;
    middle.z += 150.0f * RandomBothWays() + 50.0f;
    fn_7F188BE8(at, &middle, &to, size, 1.0f, &color, 0, 10);
}

enum { kSparks = 30 };

static s32 sSpark;

/* Where the sparks of a burst end, seen from its middle: 1 m away. */
static const Vec sBallSparkEnds[kSparks] = {
    {-556.592f, 573.450f, -601.133f},
    {-470.891f, -472.836f, 744.773f},
    {-29.285f, -65.910f, -997.396f},
    {525.544f, 386.260f, -758.028f},
    {792.775f, -528.101f, -304.331f},
    {263.168f, 920.940f, -287.424f},
    {-129.223f, -199.778f, -971.283f},
    {-715.590f, 352.299f, -603.171f},
    {681.918f, 383.098f, 623.075f},
    {-387.470f, 918.732f, -76.144f},
    {-151.514f, -182.261f, 971.506f},
    {-653.900f, -388.751f, -649.067f},
    {199.609f, -302.662f, 931.961f},
    {794.324f, 396.128f, -460.578f},
    {425.801f, -867.725f, -256.409f},
    {-871.129f, -204.623f, 446.389f},
    {-659.371f, 263.711f, -704.050f},
    {-269.106f, 246.453f, 931.044f},
    {-926.137f, -369.466f, 75.927f},
    {734.357f, 637.130f, -234.063f},
    {-427.174f, 594.384f, -681.344f},
    {-328.245f, 870.359f, 367.057f},
    {-910.493f, 381.339f, -159.947f},
    {-125.550f, 624.482f, -770.882f},
    {-215.114f, -213.954f, 952.864f},
    {-520.710f, -692.711f, 499.012f},
    {802.289f, 518.326f, 296.091f},
    {630.558f, 102.990f, 769.279f},
    {-175.656f, -940.937f, -289.453f},
    {-542.590f, 784.661f, 299.839f},
};

/* A spark in one of these directions, one after the other. (A random one was meant now and then: the "!" stands at the wrong place.) */
static void BallSpark(Vec4* at) {
    Vec4 middle;
    Vec4 to;
    Vec4 color = {30.0f, 100.0f, 190.0f, 255.0f};
    f32 size = 15.0f * RandomBothWays() + 15.0f;
    s32 i;

    if (!Random() & 3) {
        i = (u32)Random() % kSparks;
    } else {
        i = sSpark;
    }
    sSpark = i;
    sSpark++;
    sSpark = sSpark < 0 ? 0 : sSpark >= kSparks ? 0 : sSpark;
    to.x = at->x + sBallSparkEnds[sSpark].x;
    to.y = at->y + sBallSparkEnds[sSpark].y;
    to.z = at->z + sBallSparkEnds[sSpark].z;
    to.w = 1.0f;
    PSVEC4Add(&to, at, &middle);
    PSVEC4Scale(&middle, &middle, 0.5f);
    middle.x += 150.0f * RandomBothWays() + 50.0f;
    middle.y += 150.0f * RandomBothWays() + 100.0f;
    middle.z += 150.0f * RandomBothWays() + 50.0f;
    fn_7F188BE8(at, &middle, &to, size, 1.0f, &color, 0, 10);
}

/* A spark through it, 450 mm to both sides along one axis. */
#define SPARK_ALONG(axis)                                                                              \
    for (i = 0; i < 1; i++) {                                                                          \
        size = 10.0f * RandomBothWays() + 20.0f;                                                       \
        to.x = self->mBody.mObject->mMatrix.mRow[3].x;                                                 \
        to.y = self->mBody.mObject->mMatrix.mRow[3].y;                                                 \
        to.z = self->mBody.mObject->mMatrix.mRow[3].z;                                                 \
        to.w = self->mBody.mObject->mMatrix.mRow[3].w;                                                 \
        from = to;                                                                                     \
        to.axis += 450.0f;                                                                             \
        from.axis -= 450.0f;                                                                           \
        fn_7F188BE8(&to, &self->mBody.mObject->mMatrix.mRow[3], &from, size, 1.0f, &color, 0, 4);      \
        SoundPlayAt(0x54C, &self->mBody.mObject->mMatrix.mRow[3], 0);                                  \
        SoundPlayAt(0x4E, &self->mBody.mObject->mMatrix.mRow[3], 0);                                   \
    }

static void BallFly(MantisBall* self, s32 time) {
    Vec4 way;
    Vec4 to;
    Vec4 from;
    Vec4 color;
    f32 size;
    s32 phase;
    s32 hasHit;
    s32 i;

    color.x = 32.0f;
    color.y = 100.0f;
    color.z = 190.0f;
    color.w = 64.0f;
    if (time == 0) {
        SoundPlayAt(0x6D6, &self->mControl.mPosition, 1);
        BallAim(self);
    }
    fn_7F023170(&self->mControl);
    TransformToObject(self->mBody.mObject);
    BallScale(&self->mBody.mObject->mMatrix, &self->mScale);
    phase = time % 12;
    if (phase == 0) {
        SPARK_ALONG(x)
    }
    if (phase == 4) {
        SPARK_ALONG(y)
    }
    if (phase == 8) {
        SPARK_ALONG(z)
    }
    VecSubtract(&gSnakePosition, &self->mControl.mPosition, &way);
    for (i = 0; i < kPads; i++) {
        if (gPads[i].mFlags & 0x103) {
            break;
        }
    }
    VecLength(&way);
    hasHit = self->mHasHit;
    if (hasHit != 0) {
        Vec4* at = &self->mControl.mPosition;
        Message message;
        s32 words[1] = {0};

        NewBodyArcs(0x16CD42, SnakeActorPtr, 0x2064BF62, 180);
        message.mTo = 0x16CD42;
        message.mWordCount = 1;
        message.mWords = words;
        MessageSend(&message);
        SoundPlayAt(0x896, at, 1);
        BallSparkTo(at, 1);
        BallSparkTo(at, 4);
        BallSparkTo(at, 6);
        BallSparkTo(at, 9);
        BallSparkTo(at, 6);
        BallSparkTo(at, 12);
        BallSparkTo(at, 16);
        BallSparkTo(at, 20);
    }
    if (hasHit != 0 || self->mControl.mPosition.x < -7000.0f && lbl_805577C4.x > -6600.0f
        || self->mControl.mPosition.x > 5500.0f && lbl_805577C4.x < 4125.0f || self->mControl.mPosition.z > 4750.0f
        || self->mControl.mPosition.z < -4750.0f) {
        if (hasHit == 0) {
            SoundPlaySpaced(0x6D2, &self->mControl.mPosition, 1, 15);
        }
        self->mTime = 0;
        self->mState++;
        fn_7F181458(&self->mControl.mPosition, 100, 75, 50, 0);
    }
}

static void BallBurst(MantisBall* self, s32 time) {
    Lighting* lighting;

    if (time == 0) {
        LightSources* sources;
        Object* object;

        SoundPlayAt(0x895, &self->mControl.mPosition, 1);
        object = ChannelFindObject(gChannels, 0x8163EB);
        if (object != NULL) {
            lighting = LightingSpare();
            sources = &object->mLights;
            sources->mKinds[0] = kLightLamp;
            sources->mLights[0] = NULL;
            sources->mCount = 1;
            sources->mMode = 0;
            lighting->mX[0] = self->mControl.mPosition.x;
            lighting->mY[0] = self->mControl.mPosition.y;
            lighting->mZ[0] = self->mControl.mPosition.z;
            lighting->mPower[0] = 1000.0f;
            lighting->mColors[0].x = 200.0f;
            lighting->mColors[0].y = 10.0f;
            lighting->mColors[0].z = 50.0f;
            lighting->mColors[0].w = 255.0f;
            ObjectSetLights(object, lighting, sources);
        }
    }
    if (time == 10) {
        fn_7F181458(&self->mControl.mPosition, 12, 100, 255, 0);
    }
    if (time >= 30) {
        LightSources* sources;
        Object* object;

        object = ChannelFindObject(gChannels, 0x8163EB);
        if (object != NULL) {
            lighting = LightingSpare();
            sources = &object->mLights;
            sources->mCount = 0;
            sources->mMode = 0;
            lighting->mX[0] = 0.0f;
            lighting->mY[0] = 0.0f;
            lighting->mZ[0] = 0.0f;
            lighting->mPower[0] = 0.0f;
            lighting->mColors[0].x = 0.0f;
            lighting->mColors[0].y = 0.0f;
            lighting->mColors[0].z = 0.0f;
            lighting->mColors[0].w = 0.0f;
            ObjectSetLights(object, lighting, sources);
        }
        ActorEnd(self);
        return;
    }
    lighting = LightingSpare();
    if (lighting != NULL) {
        lighting->mPower[0] -= 33.0f;
        lighting->mPower[0] = lighting->mPower[0] > 0.0f ? lighting->mPower[0] : 0.0f;
    }
    LightAddPoint(&self->mControl.mPosition, 1000.0f, 2000.0f, 0xC80A3200, kLightObjects);
    if (!(Random() & 7) && time != 10) {
        if (self->mHasHit == 0) {
            BallSpark(&self->mControl.mPosition);
        }
        if (!(Random() & 1)) {
            BallSpark(&self->mControl.mPosition);
        }
    }
}

static BallFunc sBallFuncs[3] = {BallGrow, BallFly, BallBurst};

static void BallUpdate(MantisBall* self) {
    s32 time;
    BallFunc* func;

    if (--self->mLife == 0) {
        ActorEnd(self);
        return;
    }
    time = self->mTime;
    func = &sBallFuncs[self->mState];
    if (time == 0) {
        self->mBody.mObject->mFlags &= ~0x3000;
    }
    self->mTime++;
    (*func)(self, time);
    TargetSetPlace(&self->mTarget, &self->mControl.mPosition, gCurrentMap);
    TargetAdd(&self->mTarget);
}

static void BallEnd(MantisBall* self) {
    if (self->mIsBent == 1) {
        RefractionRemove(self->mBody.mObject);
        self->mIsBent = 0;
    }
    fn_7F023E10(&self->mControl);
    fn_7F042AAC(&self->mBody);
    self->mHasHit = 0;
}

static void BallHit(Target* attack, Target* target, void* data);

static Vec4 sBallSize = {500.0f, 500.0f, 500.0f, 0.0f};

static void BallMakeTarget(MantisBall* self) {
    Target* target = &self->mTarget;
    Vec4 at = self->mControl.mPosition;

    TargetInit(target, kTargetAttacks | 0x81, self->mControl.mMap, 1, &sBallSize, &at);
    TargetSetDamage(target, &self->mDamage, 0, 0, 0, 4, &lbl_7F493220);
    TargetSetKind(target, 0x8203E0);
    TargetSetFunc(target, BallHit, self);
}

static void BallSetName(MantisBall* self) {
    self->x2f0_ = 0x26AE84;
}

static s32 BallInit(MantisBall* self, Matrix* from, s32 yaw) {
    Control* control = &self->mControl;
    Body* body;
    GXColor color = {0x28, 0x0A, 0x0A, 0x80};

    self->mControl.mPosition.x = from->mRow[3].x;
    self->mControl.mPosition.y = from->mRow[3].y;
    self->mControl.mPosition.z = from->mRow[3].z;
    BallAngles(from, &self->mControl.mRotation);
    self->mControl.mTurn = self->mControl.mRotation;
    fn_7F023F7C(control, 0, 300, 300);
    if (fn_7F022FB4(control, 0, 0, 0) < 0) {
        return -1;
    }
    self->mControl.mHeight = 500.0f;
    control->x9c_ |= 0x80;
    control->mFlags |= 0x100;
    control->xc0_ = 5;
    body = &self->mBody;
    fn_7F04272C(body, 0x4A93A, 0x12);
    body->mObject->mFlags |= 0x3000;
    BallMakeTarget(self);
    self->mSpeed = 108;
    self->mFrom = from;
    self->mState = kBallGrows;
    self->mYaw = yaw;
    self->mTime = 0;
    self->mLife = 512;
    self->mIsBent = 0;
    self->mHasHit = 0;
    self->mIsBent = RefractionAdd(self->mBody.mObject, color, 1);
    self->mScale.x = 1.5f;
    self->mScale.y = 1.5f;
    self->mScale.z = 1.5f;
    BallSetName(self);
    return 0;
}

void* NewMantisBall(Matrix* from, s32 yaw) {
    MantisBall* self = ActorNew(8, 0x2000, sizeof(MantisBall), 0);

    if (self != NULL) {
        ActorSetFuncs(self, (ActorFunc)BallUpdate, (ActorFunc)BallEnd);
        if (BallInit(self, from, yaw) < 0) {
            ActorEnd(self);
            return NULL;
        }
    }
    return self;
}

static void BallHit(Target* attack, Target* target, void* data) {
    if (target->mName == kSnakeName) {
        ((MantisBall*)data)->mHasHit = 1;
    }
}
