#include "Engine/Actor.h"
#include "Engine/Matrix.h"
#include "Engine/Memory.h"
#include "Engine/Prim.h"
#include "Engine/Transform.h"
#include "Game/EffectMath.h"
#include "Game/PuffSource.h"
#include "Game/SmokePlume.h"

typedef struct SourcePuff {
    Vec4 mPlace;                    /* 0x00 */
    Vec4 mSpeed;                    /* 0x10 */
    s16 mAngle;                     /* 0x20 */
    s16 mSpin;                      /* 0x22 */
    f32 mSize;                      /* 0x24 */
    s16 mLeft;                      /* 0x28  of its life, 5 a frame */
    s16 mLife;                      /* 0x2A */
    struct SourcePuff* mNext;       /* 0x2C */
} SourcePuff;
CHECK_SIZEOF(SourcePuff, 0x30);

typedef struct PuffSource {
    Actor mActor;                   /* 0x00 */
    u8 x30_[8];
    SourcePuff* mPuffs;             /* 0x38 */
    SourcePuff* mFirst;             /* 0x3C  the ones that fly */
    SourcePuff* mFree;              /* 0x40 */
    Vec4 mPlace;                    /* 0x44 */
    f32 mRadius;                    /* 0x54 */
    f32 mGrowth;                    /* 0x58  one of the possible ones, not used */
    s32 mLife;                      /* 0x5C  the same */
    u8 x60_[4];
    Matrix mMatrix;                 /* 0x64 */
    f32 mAlpha;                     /* 0xA4 */
    s16 mGroups;                    /* 0xA8 */
    s16 mInGroup;                   /* 0xAA */
    s16 mTogether;                  /* 0xAC  so many come out at one place */
    u8 xae_[2];
    s32 mTime;                      /* 0xB0 */
    s32 mWholeTime;                 /* 0xB4 */
    u8 xb8_[2];
    s16 mCount;                     /* 0xBA */
    f32 mAngle;                     /* 0xBC */
    s16 mLifeLow, mLifeHigh;        /* 0xC0 */
    f32 mSpeedLow, mSpeedHigh;      /* 0xC4 */
    f32 mSizeLow, mSizeHigh;        /* 0xCC */
    f32 mGrowthLow, mGrowthHigh;    /* 0xD4 */
    u32 mColor;                     /* 0xDC */
    s32 mStepR, mStepG, mStepB;     /* 0xE0 */
    f32 mRise;                      /* 0xEC */
    s32 mFlying;                    /* 0xF0 */
    s32 mPitch, mYaw;               /* 0xF4  degrees */
    s32 mPitchLow, mPitchRange;     /* 0xFC */
    s32 mYawLow, mYawRange;         /* 0x104 */
    u8 x10c_[0x10];
    Prim* mPrim;                    /* 0x11C */
    u8 mIsOn;                       /* 0x120 */
    f32* mAlphas;                   /* 0x124 */
    f32* mSpeeds;                   /* 0x128 */
    Vec4 mWind;                     /* 0x12C  follows the wind slowly */
} PuffSource;
CHECK_SIZEOF(PuffSource, 0x13C);
CHECK_OFFSETOF(PuffSource, mWind, 0x12C);

/* from a header of the original: several files begin with them */
static const f32 kNone = 0.0f;
static const f32 kPi = 3.1415927f;
static const f32 kHalfTurn = 2048.0f;
#define PI 3.1415937f               /* and this is what the rest of the file has */
#define kPuffForever -1000

static void PuffSourceMove(PuffSource* self) {
    SourcePuff* puff;
    SourcePuff* before = NULL;
    s32 count = 0;
    PrimSprite* sprite = NULL;
    Vec4* point = NULL;
    s32 number = 0;
    SourcePuff* next;
    u32 color;
    s32 alpha;
    f32 part, fade, slow, angle, rise;
    Vec4 wind, by;

    EffectScale(&wind, &lbl_7F47ED28, 20.0f / lbl_7F47ED40);
    wind.y = kNone;
    self->mWind.x = 0.98f * self->mWind.x + 0.02f * wind.x;
    self->mWind.y = 0.98f * self->mWind.y + 0.02f * wind.y;
    self->mWind.z = 0.98f * self->mWind.z + 0.02f * wind.z;
    puff = self->mFirst;
    if (puff != NULL) {
        self->mPrim->mBuffer ^= 1;
        point = self->mPrim->mPoints[self->mPrim->mBuffer];
        sprite = self->mPrim->mVertices[self->mPrim->mBuffer];
    }
    while (puff != NULL) {
        part = (f32)(puff->mLife - puff->mLeft) / (f32)puff->mLife;
        fade = CurveAt(self->mAlphas, part);
        slow = CurveAt(self->mSpeeds, part);
        next = puff->mNext;
        color = self->mColor;
        angle = PI * puff->mAngle / kHalfTurn - PI;
        alpha = (s32)(color >> 24) * fade;
        if (self->mIsOn == 1) {
            puff->mPlace.x += puff->mSpeed.x * EffectSpeed();
            puff->mPlace.y += puff->mSpeed.y * EffectSpeed();
            puff->mPlace.z += puff->mSpeed.z * EffectSpeed();
            puff->mSpeed.x *= slow;
            puff->mSpeed.y *= slow;
            puff->mSpeed.z *= slow;
            rise = part * (self->mRise * (0.2f + 0.8f * RandomBothWays()));
            puff->mPlace.y += rise * EffectSpeed();
            rise = EffectSpeed();
            slow = 1.0f + 0.2f * RandomBothWays();
            EffectScale(&by, &self->mWind, slow * rise);
            EffectAdd(&puff->mPlace, &puff->mPlace, &by);
            puff->mAngle += puff->mSpin;
            puff->mAngle = (s16)((puff->mAngle & 0xFFFF) << 4) >> 4;
            puff->mSize += self->mGrowthLow + (self->mGrowthHigh - self->mGrowthLow) * Random01();
            *point = puff->mPlace;
            sprite->r = (color & 0xFF) + self->mStepR * (number % self->mTogether);
            sprite->g = (color >> 8 & 0xFF) + self->mStepG * (number % self->mTogether);
            sprite->b = (color >> 16 & 0xFF) + self->mStepB * (number % self->mTogether);
            sprite->a = alpha;
            sprite->mWidth = puff->mSize * cosf(angle);
            sprite->mHeight = puff->mSize * sinf(angle);
        } else {
            *point = lbl_7F493220;
            sprite->r = 0;
            sprite->g = 0;
            sprite->b = 0;
            sprite->a = 0;
            sprite->mWidth = 0;
            sprite->mHeight = 0;
        }
        puff->mLeft = puff->mLeft - 5.0f * EffectSpeed();
        if (self->mIsOn == 0 || puff->mLeft < 0) {
            self->mFlying--;
            if (before != NULL) {
                before->mNext = next;
            } else {
                self->mFirst = puff->mNext;
            }
            puff->mNext = self->mFree;
            self->mFree = puff;
        } else {
            before = puff;
        }
        puff = next;
        point++;
        sprite++;
        count++;
        number++;
    }
    if (count != 0) {
        while (count < self->mGroups * self->mInGroup) {
            sprite->r = 0;
            sprite->g = 0;
            sprite->b = 0;
            sprite->a = 0;
            sprite->mWidth = 0;
            sprite->mHeight = 0;
            sprite++;
            count++;
        }
        self->mPrim->mFlags &= ~kPrimHidden;
    } else {
        self->mPrim->mFlags |= kPrimHidden;
    }
}

/* These five take where the result goes first. */
static void MatrixTurnXTo(Matrix* to, Matrix* from, f32 angle);
static void MatrixTurnYTo(Matrix* to, Matrix* from, f32 angle);
static void MatrixTurnZTo(Matrix* to, Matrix* from, f32 angle);
static void MatrixClear(Matrix* to);
static void MatrixApplyTo(Vec4* to, Matrix* by, Vec4* from);

#define RADIANS(x) (kPi * (s16)(x) / kHalfTurn)

static void PuffSourceEmit(PuffSource* self) {
    s32 k, turn;
    Matrix way;
    Vec4 to;
    f32 speed, size;
    Vec4 off;
    s32 angles[2];                  /* pitch, yaw */
    s32 sign;
    f32 part;
    s32 group, turns;
    SourcePuff* puff;
    Matrix at;

    Atan2F(self->mMatrix.mRow[2].x, self->mMatrix.mRow[2].z);
    Atan2F(self->mMatrix.mRow[2].y, EffectRoot(self->mMatrix.mRow[2].x * self->mMatrix.mRow[2].x +
                                                self->mMatrix.mRow[2].z * self->mMatrix.mRow[2].z));
    self->mLife = self->mLifeLow + (self->mLifeHigh - self->mLifeLow) * Random01();
    self->mPlace = self->mMatrix.mRow[3];
    turns = self->mCount / self->mTogether / self->mInGroup;
    for (turn = 0; turn < turns; turn++) {
        for (group = 0; group < self->mInGroup; group++) {
            speed = self->mSpeedLow + (self->mSpeedHigh - self->mSpeedLow) * Random01();
            size = self->mSizeLow + (self->mSizeHigh - self->mSizeLow) * Random01();
            sign = Random01() < 0.5f ? 1 : -1;
            part = ((self->mPitchLow * 2048) / 180.0f + (self->mPitchRange * 2048) / 180.0f * Random01());
            angles[0] = (s32)((self->mPitch * 2048) / 180.0f + part * sign);
            angles[1] = (s32)((self->mYaw * 2048) / 180.0f +
                        ((self->mYawLow * 2048) / 180.0f + (self->mYawRange * 2048) / 180.0f * Random01()));
            to.x = kNone;
            to.y = kNone;
            to.z = speed;
            to.w = 1.0f;
            off.x = kNone;
            off.y = kNone;
            off.z = self->mRadius * Random01();
            off.w = 1.0f;
            Random01();
            Random01();
            Random01();
            self->mGrowth = self->mGrowthLow + (self->mGrowthHigh - self->mGrowthLow) * Random01();
            for (k = 0; k < self->mTogether; k++) {
                puff = self->mFree;
                if (puff == NULL) {
                    return;
                }
                self->mFree = puff->mNext;
                puff->mNext = self->mFirst;
                self->mFirst = puff;
                MatrixClear(&way);
                MatrixTurnXTo(&way, &way, RADIANS(angles[0]));
                MatrixTurnYTo(&way, &way, kNone);
                MatrixTurnZTo(&way, &way, RADIANS(angles[1]));
                MatrixApplyTo(&puff->mSpeed, &way, &to);
                at = self->mMatrix;
                at.mRow[3].x = kNone;
                at.mRow[3].y = kNone;
                at.mRow[3].z = kNone;
                at.mRow[3].w = 1.0f;
                TransformSet(&at);
                TransformPoints(&puff->mSpeed, &puff->mSpeed, 1);
                MatrixClear(&way);
                MatrixTurnXTo(&way, &way, RADIANS(angles[0]));
                MatrixTurnYTo(&way, &way, kNone);
                MatrixTurnZTo(&way, &way, RADIANS(angles[1]));
                MatrixApplyTo(&puff->mPlace, &way, &off);
                at = self->mMatrix;
                TransformSet(&at);
                TransformPoints(&puff->mPlace, &puff->mPlace, 1);
                if (k > 0) {
                    Vec4 beside = lbl_7F47ED28;

                    EffectDirection(&beside, &beside);
                    EffectScale(&beside, &beside, 100.0f);
                    EffectAdd(&puff->mPlace, &puff->mPlace, &beside);
                }
                puff->mLeft = puff->mLife = (s32)(self->mLifeLow + (self->mLifeHigh - self->mLifeLow) * Random01());
                puff->mSize = size;
                puff->mAngle = Random() >> 8 & 0xFFF;
                puff->mSpin = (Random() >> 8 & 0xF) - 8;
                self->mFlying++;
            }
        }
    }
}

static void MatrixApplyTo(Vec4* to, Matrix* by, Vec4* from) {
    f32 x, y, z, w;

    x = by->mRow[0].x * from->x + by->mRow[1].x * from->y + by->mRow[2].x * from->z + by->mRow[3].x * from->w;
    y = by->mRow[0].y * from->x + by->mRow[1].y * from->y + by->mRow[2].y * from->z + by->mRow[3].y * from->w;
    z = by->mRow[0].z * from->x + by->mRow[1].z * from->y + by->mRow[2].z * from->z + by->mRow[3].z * from->w;
    w = by->mRow[0].w * from->x + by->mRow[1].w * from->y + by->mRow[2].w * from->z + by->mRow[3].w * from->w;
    to->x = x;
    to->y = y;
    to->z = z;
    to->w = w;
}

static void MatrixTurnZTo(Matrix* to, Matrix* from, f32 angle) {
    MatrixTurnZ(from, to, angle);
}

static void MatrixTurnYTo(Matrix* to, Matrix* from, f32 angle) {
    MatrixTurnY(from, to, angle);
}

static void MatrixTurnXTo(Matrix* to, Matrix* from, f32 angle) {
    MatrixTurnX(from, to, angle);
}

static void MatrixClear(Matrix* to) {
    PSMTX44Identity(to);
}

static void PuffSourceUpdate(PuffSource* self) {
    if (self->mTime < 0 && self->mTime != kPuffForever) {
        self->mTime = -1;
    } else {
        PuffSourceEmit(self);
        if (self->mTime != kPuffForever) {
            self->mTime -= 5;
        }
    }
    PuffSourceMove(self);
}

static void PuffSourceEnd(PuffSource* self) {
    if (self->mPrim != NULL) {
        self->mPrim = fn_7F1C6BB4(self->mPrim);
    }
    if (self->mPuffs != NULL) {
        MemoryFreeLater(self->mPuffs);
    }
}

static void PuffsJoin(SourcePuff* puff, s32 count) {
    s32 i;

    for (i = 0; i < count - 1; i++) {
        puff->mNext = puff + 1;
        puff++;
    }
    puff->mNext = NULL;
}

static void PuffSourceFill(Prim* prim, Texture* texture, s32 count) {
    Vec4* point0 = prim->mPoints[0];
    Vec4* point1 = prim->mPoints[1];
    PrimSprite* sprite0 = prim->mVertices[0];
    PrimSprite* sprite1 = prim->mVertices[1];
    s32 i;

    for (i = 0; i < count; i++) {
        *point0++ = lbl_7F493220;
        *point1++ = lbl_7F493220;
        sprite0->r = sprite1->r = 0;
        sprite0->g = sprite1->g = 0;
        sprite0->b = sprite1->b = 0;
        sprite0->a = sprite1->a = 0;
        sprite0->u0 = sprite1->u0 = 0;
        sprite0->v0 = sprite1->v0 = 0;
        sprite0->u1 = sprite1->u1 = 0x1000;
        sprite0->v1 = sprite1->v1 = 0x1000;
        sprite0->mWidth = sprite1->mWidth = 0;
        sprite0->mHeight = sprite1->mHeight = 0;
        sprite0++;
        sprite1++;
    }
}

static s32 PuffSourceInit(PuffSource* self, s32 name, s32 blend) {
    Texture* texture;
    Prim* prim;

    texture = TextureFind(name);
    if (texture == NULL) {
        return -1;
    }
    if (self->mGroups * self->mInGroup < 2) {
        return -1;
    }
    self->mPuffs = GV_AllocMemory(sizeof(SourcePuff) * self->mTogether * self->mGroups * self->mInGroup);
    if (self->mPuffs == NULL) {
        return -1;
    }
    PuffsJoin(self->mPuffs, self->mTogether * self->mGroups * self->mInGroup);
    self->mFirst = NULL;
    self->mFree = self->mPuffs;
    prim = self->mPrim = PrimNew(0xA0005, self->mTogether * self->mGroups, self->mInGroup, 0);
    if (prim == NULL) {
        return -1;
    }
    prim->mFlags |= 0x3000;
    prim->mPriority = -10000;
    prim->mFlags |= 0xE000;
    PrimSetTexture(prim, texture);
    prim->mAlpha = BlendOf(blend);
    PuffSourceFill(prim, texture, self->mTogether * self->mGroups * self->mInGroup);
    return 0;
}

static s32 PuffSourceMessage(PuffSource* self, s32 message, s32 value) {
    PuffSourceStart* start = (PuffSourceStart*)value;

    switch (message) {
    case 0:
        self->mCount = start->mCount;
        if (self->mCount < self->mInGroup * 2) {
            self->mCount = self->mInGroup * 2;
        }
        self->mWholeTime = self->mTime = start->mTime;
        if (self->mTime <= 0 && self->mTime != kPuffForever) {
            self->mWholeTime = self->mTime = 1;
        }
        self->mAngle = kPi * start->mAngle / 180.0f;
        self->mLifeLow = start->mLife[0];
        self->mLifeHigh = start->mLife[1];
        if (self->mTime <= 0 && self->mTime != kPuffForever) {
            self->mWholeTime = self->mTime = 1;
        }
        self->mSpeedLow = start->mSpeed[0] / 100.0f;
        self->mSpeedHigh = start->mSpeed[1] / 100.0f;
        self->mPitch = start->mPitch;
        self->mYaw = start->mYaw;
        self->mPitchLow = start->mPitchOff[0];
        self->mPitchRange = start->mPitchOff[1];
        self->mYawLow = start->mYawOff[0];
        self->mYawRange = start->mYawOff[1];
        self->mRadius = start->mRadius / 100.0f;
        self->mSizeLow = start->mSize[0] / 100.0f;
        self->mSizeHigh = start->mSize[1] / 100.0f;
        self->mGrowthLow = start->mGrowth[0] / 100.0f;
        self->mGrowthHigh = start->mGrowth[1] / 100.0f;
        self->mRise = start->mRise / 100.0f;
        self->mAlphas = start->mAlphas;
        self->mSpeeds = start->mSpeeds;
        self->mIsOn = 1;
        break;
    case 1:
        self->mIsOn = 0;
        break;
    case 2:
        self->mTime = -1;
        break;
    case 0x8000:
        self->mMatrix = *(Matrix*)value;
        break;
    default:
        return ActorDefaultMessage(self, message, value);
    }
    return 0;
}

/* how much can be added to or taken from a color's part that many times */
#define COLOR_STEP(to, part, times)            \
    now = part;                                \
    low = now / (times) - 1;                   \
    high = (0xFF - now) / (times) - 1;         \
    if (low < high) {                          \
        high = low;                            \
    }                                          \
    to = high

void* NewPuffSource(Matrix* at, s32 count, s32 groups, u32 color, s32 step, s32 texture, s32 blend) {
    PuffSource* self = ActorNew(9, kActorNoLowMemory, sizeof(PuffSource), 0);
    s32 high, low, now;

    if (self != NULL) {
        ActorSetFuncs(self, (ActorFunc)PuffSourceUpdate, (ActorFunc)PuffSourceEnd);
        self->mActor.mFlags |= 0x80;
        self->mActor.mSibling = NULL;
        self->mActor.mOwner = NULL;
        self->mActor.mChild = NULL;
        self->mActor.mMessage = ActorDefaultMessage;
        self->mPuffs = NULL;
        self->mPrim = NULL;
        self->mMatrix = *at;
        self->mTogether = 2;
        self->mGroups = (count + (s32)(groups - 1)) / groups;
        self->mInGroup = groups;
        self->mTime = -1;
        self->mWholeTime = -1;
        self->mAlpha = (s32)(color >> 24);
        self->mColor = color;
        self->mIsOn = 0;
        if (step == -1) {
            COLOR_STEP(self->mStepR, color & 0xFF, self->mTogether);
            COLOR_STEP(self->mStepG, color >> 8 & 0xFF, self->mTogether);
            COLOR_STEP(self->mStepB, color >> 16 & 0xFF, self->mTogether);
        } else {
            self->mStepR = step & 0xFF;
            self->mStepG = step >> 8 & 0xFF;
            self->mStepB = step >> 16 & 0xFF;
        }
        self->mFlying = 0;
        self->mWind = lbl_7F493220;
        if (PuffSourceInit(self, texture, blend) < 0) {
            ActorEnd(self);
            return NULL;
        }
        ActorSetMessage(self, (ActorMessageFunc)PuffSourceMessage);
    }
    return self;
}
