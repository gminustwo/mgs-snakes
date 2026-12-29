#include "Game/SpriteFountain.h"
#include "Engine/Memory.h"
#include "Engine/Prim.h"
#include "Engine/Transform.h"
#include "Game/EffectMath.h"
#include "Game/SmokePlume.h"

/* Sprites that are thrown out of a place, always two close to each other. They turn, grow, slow down and fade. */

#define DEGREES(x) ((x) * 2048 / 180.0f)

#define BETWEEN(low, high) ((low) + ((high) - (low)) * Random01())

enum { kStaysOn = -1000 };

typedef struct Grain {
    Vec4 mPlace;                    /* 0x00 */
    Vec4 mSpeed;                    /* 0x10 */
    s16 mTurn;                      /* 0x20 */
    s16 mSpin;                      /* 0x22 */
    f32 mSize;                      /* 0x24 */
    f32 mGrow;                      /* 0x28 */
    s32 mLeft;                      /* 0x2C */
    s32 mLife;                      /* 0x30 */
    s32 mNumber;                    /* 0x34 */
    struct Grain* mNext;            /* 0x38 */
} Grain;
CHECK_SIZEOF(Grain, 0x3C);

typedef struct SpriteFountain {
    Actor mActor;                   /* 0x000 */
    u8 x30_[8];
    Grain* mMemory;                 /* 0x038 */
    Grain* mFirst;                  /* 0x03C */
    Grain* mFree;                   /* 0x040 */
    Vec4 mPlace;                    /* 0x044 */
    f32 mBack;                      /* 0x054 */
    f32 mGrow;                      /* 0x058  of the newest */
    s32 mLife;                      /* 0x05C  of the newest */
    u8 x60_[4];
    Matrix mMatrix;                 /* 0x064 */
    f32 mAlpha;                     /* 0x0A4 */
    s16 mPieces;                    /* 0x0A8 */
    s16 mPerPlace;                  /* 0x0AA */
    s16 mSame;                      /* 0x0AC  2: so many close to each other */
    s32 mTime;                      /* 0x0B0  below 0: off; 5 less every frame, but not kStaysOn */
    s32 mTimeAtFirst;               /* 0x0B4 */
    u8 xb8_[2];
    s16 mNew;                       /* 0x0BA  sprites a frame */
    f32 xbc_;                       /* 0x0BC */
    s16 mLifeMin, mLifeMax;         /* 0x0C0 */
    f32 mSpeedMin, mSpeedMax;       /* 0x0C4 */
    f32 mSizeMin, mSizeMax;         /* 0x0CC */
    f32 mGrowMin, mGrowMax;         /* 0x0D4 */
    u32 mColor;                     /* 0x0DC */
    s32 mStepR, mStepG, mStepB;     /* 0x0E0 */
    f32 mRise;                      /* 0x0EC */
    s32 mCount;                     /* 0x0F0 */
    s32 mPitch, mYaw;               /* 0x0F4  degrees */
    s32 mPitchMin, mPitchRange;     /* 0x0FC */
    s32 mYawMin, mYawRange;         /* 0x104 */
    u8 x10c_[0x10];
    Prim* mPrim;                    /* 0x11C */
    u8 mIsShown;                    /* 0x120 */
    f32* mAlphas;                   /* 0x124 */
    f32* mSlowing;                  /* 0x128 */
} SpriteFountain;
CHECK_SIZEOF(SpriteFountain, 0x12C);

static void SpriteFountainDraw(SpriteFountain* self) {
    Grain* grain = self->mFirst;
    Grain* before = NULL;
    s32 count = 0;
    PrimSprite* vertex = NULL;
    Vec4* point = NULL;
    s32 number = 0;
    Grain* next;
    u32 color;
    s32 alpha;
    f32 age, slower, fade, angle, low;
    f32 rise;

    if (grain != NULL) {
        self->mPrim->mBuffer ^= 1;
        point = self->mPrim->mPoints[self->mPrim->mBuffer];
        vertex = self->mPrim->mVertices[self->mPrim->mBuffer];
    }
    while (grain != NULL) {
        age = (f32)(grain->mLife - grain->mLeft) / (f32)grain->mLife;
        fade = CurveAt(self->mAlphas, age);
        slower = CurveAt(self->mSlowing, age);
        color = self->mColor;
        next = grain->mNext;
        angle = 3.1415937f * grain->mTurn / 2048.0f - 3.1415937f;
        alpha = (s32)(color >> 24) * fade;
        if (self->mIsShown == 1) {
            grain->mPlace.x += grain->mSpeed.x * EffectSpeed();
            grain->mPlace.y += grain->mSpeed.y * EffectSpeed();
            grain->mPlace.z += grain->mSpeed.z * EffectSpeed();
            grain->mSpeed.x *= slower;
            grain->mSpeed.y *= slower;
            grain->mSpeed.z *= slower;
            rise = age * (self->mRise * (0.8f * RandomBothWays() + 0.2f));
            grain->mPlace.y += rise;
            grain->mTurn += grain->mSpin;
            grain->mTurn = (s16)((u16)grain->mTurn << 4) >> 4;
            grain->mSize += BETWEEN(self->mGrowMin, self->mGrowMax);
            *point = grain->mPlace;
            vertex->r = (color & 0xFF) + self->mStepR * (number % self->mSame);
            vertex->g = (color >> 8 & 0xFF) + self->mStepG * (number % self->mSame);
            vertex->b = (color >> 16 & 0xFF) + self->mStepB * (number % self->mSame);
            vertex->a = alpha;
            vertex->mWidth = grain->mSize * cosf(angle);
            vertex->mHeight = grain->mSize * sinf(angle);
        } else {
            *point = lbl_7F493220;
            vertex->r = 0;
            vertex->g = 0;
            vertex->b = 0;
            vertex->a = 0;
            vertex->mWidth = 0;
            vertex->mHeight = 0;
        }
        grain->mLeft -= 5.0f * EffectSpeed();
        if (self->mIsShown == 0 || grain->mLeft < 0) {
            self->mCount--;
            if (before != NULL) {
                before->mNext = next;
            } else {
                self->mFirst = grain->mNext;
            }
            grain->mNext = self->mFree;
            self->mFree = grain;
        } else {
            before = grain;
        }
        grain = next;
        point++;
        vertex++;
        count++;
        number++;
    }
    if (count != 0) {
        for (; count < self->mPieces * self->mPerPlace; count++) {
            vertex->r = 0;
            vertex->g = 0;
            vertex->b = 0;
            vertex->a = 0;
            vertex->mWidth = 0;
            vertex->mHeight = 0;
            vertex++;
        }
        self->mPrim->mFlags &= ~kPrimHidden;
    } else {
        self->mPrim->mFlags |= kPrimHidden;
    }
}

static void SpriteFountainMakeNew(SpriteFountain* self) {
    s32 n, i, k;
    s32 number = 0;
    s32 rounds;
    Grain* grain;
    f32 pitchTurn, yawTurn;
    f32 pitch, yaw, speed, size;
    Vec4 place;
    Vec4 way;
    Vec4 from;
    Vec4 wind;
    Angles angles;
    Angles turn;

    yaw = Atan2F(self->mMatrix.mRow[2].x, self->mMatrix.mRow[2].z);
    pitch = Atan2F(self->mMatrix.mRow[2].y,
                   EffectRoot(self->mMatrix.mRow[2].x * self->mMatrix.mRow[2].x + self->mMatrix.mRow[2].z * self->mMatrix.mRow[2].z));
    self->mLife = BETWEEN(self->mLifeMin, self->mLifeMax);
    self->mPlace = self->mMatrix.mRow[3];
    rounds = self->mNew / self->mSame / self->mPerPlace;
    for (i = 0; i < rounds; i++) {
        for (k = 0; k < self->mPerPlace; k++) {
            speed = BETWEEN(self->mSpeedMin, self->mSpeedMax);
            size = BETWEEN(self->mSizeMin, self->mSizeMax);
            angles.x = 2048.0f * pitch / 3.1415927f + ((Random01() < 0.5f ? 1 : -1) * (DEGREES(self->mPitchRange) * Random01() + DEGREES(self->mPitchMin)) + DEGREES(self->mPitch));
            angles.y = 2048.0f * yaw / 3.1415927f + DEGREES(self->mYaw);
            if (angles.x < 0x400 || angles.x > 0xC00) {
                angles.y -= DEGREES(self->mYawRange) * Random01() + DEGREES(self->mYawMin);
            } else {
                angles.y += DEGREES(self->mYawRange) * Random01() + DEGREES(self->mYawMin);
            }
            angles.z = 0;
            way.x = 0.0f;
            way.y = 0.0f;
            way.z = speed;
            way.w = 1.0f;
            from.x = 0.0f;
            from.y = 0.0f;
            from.z = -self->mBack * Random01();
            from.w = 1.0f;
            turn.x = 2048.0f * Random01();
            turn.y = 4096.0f * Random01();
            turn.z = 0;
            self->mGrow = BETWEEN(self->mGrowMin, self->mGrowMax);
            for (n = 0; n < self->mSame; n++) {
                grain = self->mFree;
                if (grain == NULL) {
                    return;
                }
                self->mFree = grain->mNext;
                grain->mNext = self->mFirst;
                self->mFirst = grain;
                TransformMake(&lbl_7F493220, &angles);
                TransformPoints(&way, &grain->mSpeed, 1);
                place = self->mMatrix.mRow[3];
                TransformMake(&place, &turn);
                TransformPoints(&from, &grain->mPlace, 1);
                if (n > 0) {
                    wind = lbl_7F47ED28;
                    EffectDirection(&wind, &wind);
                    EffectScale(&wind, &wind, 100.0f);
                    EffectAdd(&grain->mPlace, &grain->mPlace, &wind);
                }
                grain->mLeft = grain->mLife = self->mLife;
                grain->mSize = size;
                grain->mGrow = self->mGrow;
                grain->mTurn = Random() >> 8 & 0xFFF;
                grain->mSpin = (Random() >> 8 & 0x3F) - 0x20;
                grain->mNumber = number;
                number++;
                self->mCount++;
            }
        }
    }
}

static void SpriteFountainUpdate(SpriteFountain* self) {
    if (self->mTime < 0 && self->mTime != kStaysOn) {
        self->mTime = -1;
    } else {
        SpriteFountainMakeNew(self);
        if (self->mTime != kStaysOn) {
            self->mTime -= 5;
        }
    }
    SpriteFountainDraw(self);
}

static void SpriteFountainEnd(SpriteFountain* self) {
    if (self->mPrim != NULL) {
        self->mPrim = fn_7F1C6BB4(self->mPrim);
    }
    if (self->mMemory != NULL) {
        MemoryFreeLater(self->mMemory);
    }
}

static void SpriteFountainMakeList(Grain* grain, s32 count) {
    s32 i;

    for (i = 0; i < count - 1; i++) {
        grain->mNext = grain + 1;
        grain++;
    }
    grain->mNext = NULL;
}

static void SpriteFountainMakeVertices(Prim* prim, Texture* texture, s32 count) {
    s32 i;
    Vec4* point0 = prim->mPoints[0];
    Vec4* point1 = prim->mPoints[1];
    PrimSprite* vertex0 = prim->mVertices[0];
    PrimSprite* vertex1 = prim->mVertices[1];

    for (i = 0; i < count; i++) {
        *point0++ = lbl_7F493220;
        *point1++ = lbl_7F493220;
        vertex0->r = vertex1->r = 0;
        vertex0->g = vertex1->g = 0;
        vertex0->b = vertex1->b = 0;
        vertex0->a = vertex1->a = 0;
        vertex0->u0 = vertex1->u0 = 0;
        vertex0->v0 = vertex1->v0 = 0;
        vertex0->u1 = vertex1->u1 = 0x1000;
        vertex0->v1 = vertex1->v1 = 0x1000;
        vertex0->mWidth = vertex1->mWidth = 0;
        vertex0->mHeight = vertex1->mHeight = 0;
        vertex0++;
        vertex1++;
    }
}

static s32 SpriteFountainInit(SpriteFountain* self, s32 name, s32 blend) {
    Prim* prim;
    Texture* texture = TextureFind(name);

    if (texture == NULL) {
        return -1;
    }
    if (self->mPieces * self->mPerPlace < 2) {
        return -1;
    }
    self->mMemory = GV_AllocMemory(self->mPerPlace * (self->mPieces * (self->mSame * sizeof(Grain))));
    if (self->mMemory == NULL) {
        return -1;
    }
    SpriteFountainMakeList(self->mMemory, self->mPerPlace * (self->mSame * self->mPieces));
    self->mFirst = NULL;
    self->mFree = self->mMemory;
    prim = self->mPrim = PrimNew(0x20000 | kPrimBlended | kPrimSpritesTurned, self->mSame * self->mPieces, self->mPerPlace, 0);
    if (prim == NULL) {
        return -1;
    }
    prim->mFlags |= 0x3000;
    prim->mPriority = -10000;
    prim->mFlags |= 0xE000;
    PrimSetTexture(prim, texture);
    prim->mAlpha = BlendOf(blend);
    SpriteFountainMakeVertices(prim, texture, self->mPerPlace * (self->mSame * self->mPieces));
    return 0;
}

static s32 SpriteFountainMessage(SpriteFountain* self, s32 message, FountainOrder* order) {
    switch (message) {
    case kFountainStart:
        self->mNew = order->mCount;
        if (self->mNew < self->mPerPlace * 2) {
            self->mNew = self->mPerPlace * 2;
        }
        self->mTimeAtFirst = self->mTime = order->mTime;
        if (self->mTime <= 0 && self->mTime != kStaysOn) {
            self->mTimeAtFirst = self->mTime = 1;
        }
        self->xbc_ = 3.1415927f * order->xc_ / 180.0f;
        self->mLifeMin = order->mLifeMin;
        self->mLifeMax = order->mLifeMax;
        if (self->mTime <= 0 && self->mTime != kStaysOn) {
            self->mTimeAtFirst = self->mTime = 1;
        }
        self->mSpeedMin = order->mSpeedMin / 100.0f;
        self->mSpeedMax = order->mSpeedMax / 100.0f;
        self->mPitch = order->mPitch;
        self->mYaw = order->mYaw;
        self->mPitchMin = order->mPitchMin;
        self->mPitchRange = order->mPitchRange;
        self->mYawMin = order->mYawMin;
        self->mYawRange = order->mYawRange;
        self->mBack = order->mBack / 100.0f;
        self->mSizeMin = order->mSizeMin / 100.0f;
        self->mSizeMax = order->mSizeMax / 100.0f;
        self->mGrowMin = order->mGrowMin / 100.0f;
        self->mGrowMax = order->mGrowMax / 100.0f;
        self->mRise = order->mRise / 100.0f;
        self->mAlphas = order->mAlphas;
        self->mSlowing = order->mSlowing;
        self->mIsShown = 1;
        break;
    case kFountainHide:
        self->mIsShown = 0;
        break;
    case kFountainEnd:
        self->mTime = -1;
        break;
    case kFountainPlace:
        self->mMatrix = *(Matrix*)order;
        break;
    default:
        return ActorDefaultMessage(self, message, (s32)order);
    }
    return 0;
}

void* NewSpriteFountain(Matrix* matrix, s32 count, s32 perPlace, s32 color, s32 step, s32 texture, s32 blend) {
    SpriteFountain* self = ActorNew(9, kActorNoLowMemory, sizeof(SpriteFountain), 0);
    s32 down, up;

    if (self != NULL) {
        ActorSetFuncs(self, (ActorFunc)SpriteFountainUpdate, (ActorFunc)SpriteFountainEnd);
        self->mActor.mFlags |= 0x80;
        self->mActor.mSibling = NULL;
        self->mActor.mOwner = NULL;
        self->mActor.mChild = NULL;
        self->mActor.mMessage = ActorDefaultMessage;
        self->mMemory = NULL;
        self->mPrim = NULL;
        self->mMatrix = *matrix;
        self->mSame = 2;
        self->mPieces = (count + perPlace - 1) / perPlace;
        self->mPerPlace = perPlace;
        self->mTimeAtFirst = self->mTime = -1;
        self->mAlpha = (s32)((u32)color >> 24);
        self->mColor = color;
        self->mIsShown = 0;
        if (step == -1) {
            down = (color & 0xFF) / self->mSame - 1;
            up = (255 - (color & 0xFF)) / self->mSame - 1;
            self->mStepR = down < up ? down : up;
            down = (color >> 8 & 0xFF) / self->mSame - 1;
            up = (255 - (color >> 8 & 0xFF)) / self->mSame - 1;
            self->mStepG = down < up ? down : up;
            down = (color >> 16 & 0xFF) / self->mSame - 1;
            up = (255 - (color >> 16 & 0xFF)) / self->mSame - 1;
            self->mStepB = down < up ? down : up;
        } else {
            self->mStepR = step & 0xFF;
            self->mStepG = step >> 8 & 0xFF;
            self->mStepB = step >> 16 & 0xFF;
        }
        self->mCount = 0;
        if (SpriteFountainInit(self, texture, blend) < 0) {
            ActorEnd(self);
            return NULL;
        }
        ActorSetMessage(self, (ActorMessageFunc)SpriteFountainMessage);
    }
    return self;
}
