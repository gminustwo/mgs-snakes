#include "Engine/Actor.h"
#include "Engine/Memory.h"
#include "Engine/Prim.h"
#include "Engine/Texture.h"
#include "Engine/Transform.h"
#include "Game/EffectMath.h"
#include "Game/SmokePlume.h"
#include "Game/SpreadEffects.h"

/* Turning, growing pictures thrown out all around a place, two after another in each direction, that fade away. */

#define PI 3.1415937f

typedef struct Bit {
    Vec4 mPlace;                    /* 0x00 */
    Vec4 mVelocity;                 /* 0x10 */
    s16 mTurn;                      /* 0x20 */
    s16 mSpin;                      /* 0x22  in a frame, -8 to 7 */
    f32 mSize;                      /* 0x24 */
    f32 mGrowth;                    /* 0x28 */
    s32 mLife;                      /* 0x2C  1/300 s */
    s32 mFullLife;                  /* 0x30 */
    s32 mNumber;                    /* 0x34  of those made in one frame: the later, the less it is seen */
    struct Bit* mNext;              /* 0x38 */
} Bit;
CHECK_SIZEOF(Bit, 0x3C);

typedef struct SpinBits {
    Actor mActor;                   /* 0x00 */
    u8 x30_[8];
    Bit* mBits;                     /* 0x38 */
    Bit* mUsed;                     /* 0x3C */
    Bit* mUnused;                   /* 0x40 */
    Vec4 mPlace;                    /* 0x44 */
    f32 mRadius;                    /* 0x54 */
    f32 mGrowth;                    /* 0x58 */
    s32 mLife;                      /* 0x5C */
    u8 x60_[4];
    Matrix mAt;                     /* 0x64 */
    f32 mAlpha;                     /* 0xA4  nobody here reads it */
    s16 mPieces;                    /* 0xA8 */
    s16 mPoints;                    /* 0xAA  of a piece, and directions in a round */
    s16 mRow;                       /* 0xAC  how many go the same way */
    s16 mTime;                      /* 0xAE  as long as it is 0 or more, new ones come; -1: none */
    u8 xb0_[2];
    s16 mCount;                     /* 0xB2  new ones in a frame */
    f32 mAngle;                     /* 0xB4  nobody here reads it */
    s16 mLifeMin, mLifeMax;         /* 0xB8 */
    f32 mSpeedMin, mSpeedMax;       /* 0xBC */
    f32 mSizeMin, mSizeMax;         /* 0xC4 */
    f32 mGrowMin, mGrowMax;         /* 0xCC */
    u32 mColor;                     /* 0xD4 */
    s32 mRedStep;                   /* 0xD8  how much one in a row differs from the next */
    s32 mGreenStep;                 /* 0xDC */
    s32 mBlueStep;                  /* 0xE0 */
    f32 mRise;                      /* 0xE4 */
    s32 mAlive;                     /* 0xE8 */
    Vec4 mDirection;                /* 0xEC */
    Prim* mPrim;                    /* 0xFC */
} SpinBits;
CHECK_SIZEOF(SpinBits, 0x100);

static void SpinBitsMove(SpinBits* self) {
    Bit* bit = self->mUsed;
    Bit* before = NULL;
    s32 count = 0;
    PrimSprite* sprite = NULL;
    Vec4* point = NULL;
    s32 number = 0;
    Bit* next;
    u32 alpha;
    s32 left;
    u32 color;
    s32 r, g, b;
    f32 life, angle;

    if (bit != NULL) {
        self->mPrim->mBuffer ^= 1;
        point = self->mPrim->mPoints[self->mPrim->mBuffer];
        sprite = self->mPrim->mVertices[self->mPrim->mBuffer];
    }
    while (bit != NULL) {
        Vec4 pull;

        next = bit->mNext;
        life = bit->mFullLife / 5;
        color = self->mColor;
        left = 32.0f * (bit->mLife / 5) / life;
        angle = PI * bit->mTurn / 2048.0f - PI;
        left -= bit->mNumber >> 1;
        alpha = left < 0 ? 0 : left;
        bit->mPlace.x += bit->mVelocity.x * EffectSpeed();
        bit->mPlace.y += bit->mVelocity.y * EffectSpeed();
        bit->mPlace.z += bit->mVelocity.z * EffectSpeed();
        bit->mVelocity.x *= 0.99f;
        bit->mVelocity.y *= 0.99f;
        bit->mVelocity.z *= 0.99f;
        bit->mVelocity.y += self->mRise / (bit->mSize / life);
        pull = self->mDirection;
        EffectScale(&pull, &pull, 0.0001f * EffectSpeed());
        EffectAdd(&bit->mVelocity, &bit->mVelocity, &pull);
        if (bit->mFullLife - bit->mLife >= 0) {        /* always */
            Vec4 wind = lbl_7F47ED28;

            EffectScale(&wind, &wind, 0.0001f * EffectSpeed());
            EffectAdd(&bit->mVelocity, &bit->mVelocity, &wind);
        }
        bit->mTurn = bit->mSpin * EffectSpeed() + bit->mTurn;
        bit->mTurn = (s16)((bit->mTurn & 0xFFFF) << 4) >> 4;
        bit->mSize += bit->mGrowth * EffectSpeed();
        r = color & 0xFF;
        g = color >> 8 & 0xFF;
        b = color >> 16 & 0xFF;
        *point = bit->mPlace;
        sprite->r = r + self->mRedStep * (number % self->mRow);
        sprite->g = g + self->mGreenStep * (number % self->mRow);
        sprite->b = b + self->mBlueStep * (number % self->mRow);
        sprite->a = alpha;
        sprite->mWidth = bit->mSize * cosf(angle);
        sprite->mHeight = bit->mSize * sinf(angle);
        bit->mLife -= 5.0f * EffectSpeed();
        if (bit->mLife < 0) {
            self->mAlive--;
            if (before != NULL) {
                before->mNext = next;
            } else {
                self->mUsed = bit->mNext;
            }
            bit->mNext = self->mUnused;
            self->mUnused = bit;
        } else {
            before = bit;
        }
        bit = next;
        point++;
        sprite++;
        count++;
        number++;
    }
    if (count != 0) {
        for (; count < self->mPieces * self->mPoints; count++) {
            sprite->r = 0;
            sprite->g = 0;
            sprite->b = 0;
            sprite->a = 0;
            sprite->mWidth = 0;
            sprite->mHeight = 0;
            sprite++;
        }
        self->mPrim->mFlags &= ~kPrimHidden;
    } else {
        self->mPrim->mFlags |= kPrimHidden;
    }
}

/* A number between two others. */
#define SET_BETWEEN(to, min, max) \
    low = min;                    \
    to = ((max) - low) * Random01() + low

static void SpinBitsAdd(SpinBits* self) {
    Vec4 way;                       /* its w is never set */
    Vec4 at;
    Angles angles;
    s32 i, k;
    s32 number = 0;
    s32 rounds;
    f32 far;
    s32 n;
    Bit* bit;
    f32 step, low, pace, side, pitch, yaw, speed, life, size;

    self->mLife = (self->mLifeMax - self->mLifeMin) * Random01() + self->mLifeMin;
    life = self->mLife / 5;
    self->mPlace = self->mAt.mRow[3];
    self->mDirection = self->mAt.mRow[2];
    self->mDirection.x *= -1.0f;
    self->mDirection.y *= -1.0f;
    self->mDirection.z *= -1.0f;
    Atan2F(self->mDirection.y, self->mDirection.z);         /* nobody uses these two */
    Atan2F(self->mDirection.x, self->mDirection.z);
    rounds = self->mCount / self->mRow / self->mPoints;
    far = 0.75f * self->mRadius;
    step = 8.0f * self->mRadius / life;
    at = self->mPlace;
    way.x = 0.0f;
    way.y = 0.0f;
    way.z = far;
    SET_BETWEEN(self->mGrowth, self->mGrowMin, self->mGrowMax);
    for (i = 0; i < rounds; i++) {
        for (k = 0; k < self->mPoints; k++) {
            way.z = self->mRadius * Random01();
            angles.x = Random() >> 8 & 0x400;
            angles.y = Random() >> 8 & 0x1000;
            angles.z = 0;
            TransformMake(&self->mPlace, &angles);
            TransformPoints(&way, &at, 1);
            SET_BETWEEN(speed, self->mSpeedMin, self->mSpeedMax);
            SET_BETWEEN(size, self->mSizeMin, self->mSizeMax);
            pace = step * speed;
            for (n = 0; n < self->mRow; n++) {
                bit = self->mUnused;
                if (bit == NULL) {
                    return;
                }
                self->mUnused = bit->mNext;
                bit->mNext = self->mUsed;
                self->mUsed = bit;
                pitch = 30.0f + 120.0f * 3.1415927f / 180.0f * Random01();     /* degrees and radians: the game's mistake */
                yaw = 2.0f * PI * Random01();
                side = sinf(pitch);
                bit->mPlace.x = side * sinf(yaw);
                bit->mPlace.y = side * cosf(yaw);
                bit->mPlace.z = cosf(pitch);
                bit->mPlace.w = 1.0f;
                EffectScale(&bit->mVelocity, &bit->mPlace, pace);
                EffectScale(&bit->mPlace, &bit->mPlace, -(0.01f * self->mRadius));
                EffectAdd(&bit->mPlace, &at, &bit->mPlace);
                bit->mPlace.w = 1.0f;
                bit->mVelocity.w = 1.0f;
                Random01();
                bit->mLife = bit->mFullLife = self->mLife;
                bit->mSize = size;
                bit->mGrowth = self->mGrowth;
                bit->mTurn = Random() >> 8 & 0xFFF;
                bit->mSpin = (Random() >> 8 & 0xF) - 8;
                bit->mNumber = number++;
                self->mAlive++;
            }
        }
    }
}

static void SpinBitsUpdate(SpinBits* self) {
    if (self->mTime < 0) {
        self->mTime = -1;
    } else {
        SpinBitsAdd(self);
    }
    self->mTime -= 5;
    SpinBitsMove(self);
}

static void SpinBitsEnd(SpinBits* self) {
    if (self->mPrim != NULL) {
        self->mPrim = fn_7F1C6BB4(self->mPrim);
    }
    if (self->mBits != NULL) {
        MemoryFreeLater(self->mBits);
    }
}

static void BitsLink(Bit* bit, s32 count) {
    s32 i;

    for (i = 0; i < count - 1; i++) {
        bit->mNext = bit + 1;
        bit++;
    }
    bit->mNext = NULL;
}

static void SpinBitsMakePrim(Prim* prim, Texture* texture, s32 count) {
    s32 i;
    Vec4* point0 = prim->mPoints[0];
    Vec4* point1 = prim->mPoints[1];
    PrimSprite* sprite0 = prim->mVertices[0];
    PrimSprite* sprite1 = prim->mVertices[1];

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

static s32 SpinBitsInit(SpinBits* self) {
    Prim* prim;
    Texture* texture = TextureFind(0x9695E3);

    if (texture == NULL) {
        return -1;
    }
    if (self->mPieces * self->mPoints < 2) {
        return -1;
    }
    self->mBits = GV_AllocMemory(self->mPoints * (self->mPieces * (self->mRow * sizeof(Bit))));
    if (self->mBits == NULL) {
        return -1;
    }
    BitsLink(self->mBits, self->mPoints * (self->mRow * self->mPieces));
    self->mUsed = NULL;
    self->mUnused = self->mBits;
    prim = self->mPrim = PrimNew(0xA0005, self->mRow * self->mPieces, self->mPoints, 0);
    if (prim == NULL) {
        return -1;
    }
    prim->mFlags |= 0x3000;
    prim->mPriority = -10000;
    prim->mFlags |= 0xE000;
    PrimSetTexture(prim, texture);
    prim->mAlpha = 0x44;
    SpinBitsMakePrim(prim, texture, self->mPoints * (self->mRow * self->mPieces));
    return 0;
}

static s32 SpinBitsMessage(SpinBits* self, s32 message, s32 value) {
    s32* values = (s32*)value;

    switch (message) {
    case 0:
        self->mCount = values[1];
        if (self->mCount < 16) {
            self->mCount = 16;
        }
        self->mTime = values[2];
        self->mAngle = 3.1415927f * values[3] / 180.0f;
        self->mLifeMin = values[4];
        self->mLifeMax = values[5];
        self->mSpeedMin = values[6] / 100.0f;
        self->mSpeedMax = values[7] / 100.0f;
        if (self->mTime <= 0) {
            self->mTime = 1;
        }
        break;
    case 0x8000:
        self->mAt = *(Matrix*)value;
        break;
    default:
        return ActorDefaultMessage(self, message, value);
    }
    return 0;
}

/* The largest step that keeps a row's colors between 0 and 255. */
#define SET_STEP(step, value)                \
    down = (value) / self->mRow - 1;         \
    up = (255 - (value)) / self->mRow - 1;   \
    step = down < up ? down : up

void* NewSpinBits(const Matrix* at, s32 count, u32 color, f32 radius, f32 sizeMin, f32 sizeMax, f32 growMin, f32 growMax, f32 rise) {
    SpinBits* self = ActorNew(9, kActorNoLowMemory, sizeof(SpinBits), 0);
    s32 r, g, b;
    s32 down, up;

    if (self != NULL) {
        ActorSetFuncs(self, (ActorFunc)SpinBitsUpdate, (ActorFunc)SpinBitsEnd);
        self->mActor.mFlags |= 0x80;
        self->mActor.mSibling = NULL;
        self->mActor.mOwner = NULL;
        self->mActor.mChild = NULL;
        self->mActor.mMessage = ActorDefaultMessage;
        self->mBits = NULL;
        self->mPrim = NULL;
        self->mAt = *at;
        self->mRadius = radius;
        self->mRow = 2;
        self->mPieces = (count + 7) / 8;
        self->mPoints = 8;
        self->mTime = -1;
        self->mSizeMin = sizeMin;
        self->mSizeMax = sizeMax;
        self->mGrowMin = growMin;
        self->mGrowMax = growMax;
        self->mAlpha = (s32)(color >> 24 & 0xFF);
        self->mColor = color;
        r = color & 0xFF;
        SET_STEP(self->mRedStep, r);
        g = color >> 8 & 0xFF;
        SET_STEP(self->mGreenStep, g);
        b = color >> 16 & 0xFF;
        SET_STEP(self->mBlueStep, b);
        self->mRise = rise;
        self->mAlive = 0;
        if (SpinBitsInit(self) < 0) {
            ActorEnd(self);
            return NULL;
        }
        ActorSetMessage(self, (ActorMessageFunc)SpinBitsMessage);
    }
    return self;
}
