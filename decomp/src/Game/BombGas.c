#include "Engine/Actor.h"
#include "Engine/Matrix.h"
#include "Engine/NameHash.h"
#include "Engine/Prim.h"
#include "Engine/System.h"
#include "Engine/Transform.h"
#include "Game/SceneActors.h"
#include "Runtime/String.h"
#include "Sdk/MTX.h"

/* Gas out of a bomb or a hole ("bombgas6_alp"): up to 64 puffs that are left behind along the way of its place, drift against it, grow and
 * fade, the oldest first. */

enum { kGasPuffs = 64 };

typedef struct GasPuff {
    Vec4 mVelocity;                 /* 0x00 */
    f32 mSize;                      /* 0x10  when it was new */
    f32 mCos, mSin;                 /* 0x14  how its picture lies */
} GasPuff;
CHECK_SIZEOF(GasPuff, 0x1C);

typedef struct BombGas {
    Actor mActor;                   /* 0x000 */
    u8 x30_[8];
    Prim* mPrim;                    /* 0x038 */
    Vec4 mWay;                      /* 0x03C  the direction its place moves in */
    Vec4 mBefore;                   /* 0x04C  its place in the last frame */
    f32 mSize;                      /* 0x05C  half of what a new puff has */
    f32 mSizeNow;                   /* 0x060  goes up and down around it */
    f32 mSizeOld;                   /* 0x064  that of the oldest */
    f32 mRise;                      /* 0x068  added to their speed */
    f32 mAlpha;                     /* 0x06C */
    f32 mSpeed;                     /* 0x070 */
    Angles mAngles;                 /* 0x074  wander about; only the matrix nobody uses has them */
    s32 mTurnX, mTurnY;             /* 0x07C  0: either way, 1: back from above, 2: back from below */
    s32 mNext;                      /* 0x084  the puff to be used next */
    s32 mAge;                       /* 0x088 */
    s32 mIsFull;                    /* 0x08C  all have been used */
    s32 x90_;                       /* 0x090 */
    s32 mIsEnding;                  /* 0x094 */
    f32 mSpeedFade;                 /* 0x098 */
    f32 mAlphaFade;                 /* 0x09C */
    GasPuff mPuffs[kGasPuffs];      /* 0x0A0 */
    Matrix mMatrix;                 /* 0x7A0 */
    u8 x7e0_[0x10];
    Vec4 x7f0_;                     /* 0x7F0 */
    s32 mLife;                      /* 0x800 */
    s32 mFade;                      /* 0x804  frames it takes to go */
} BombGas;
CHECK_SIZEOF(BombGas, 0x808);
CHECK_OFFSETOF(BombGas, mPuffs, 0xA0);

#define GAS_ANGLE(angle, turn)                  \
    switch (turn) {                             \
    case 0:                                     \
        angle += (Random() & 31) - 16;          \
        break;                                  \
    case 1:                                     \
        angle += (Random() & 31) - 24;          \
        if (angle <= 64) {                      \
            turn = 0;                           \
        }                                       \
        break;                                  \
    case 2:                                     \
        angle += (Random() & 31) - 8;           \
        if (angle >= -64) {                     \
            turn = 0;                           \
        }                                       \
        break;                                  \
    }                                           \
    if (angle > 256) {                          \
        angle = 256;                            \
        turn = 1;                               \
    } else if (angle < -256) {                  \
        angle = -256;                           \
        turn = 2;                               \
    }

void BombGasUpdate(BombGas* self) {
    Matrix turned;
    Vec4* from;
    Vec4 step, at, way;
    PrimSprite* picture;
    s32 buffer;
    Vec4* point;
    s32 count, last, age, alpha;
    f32 size, angle, drag;
    s32 k;
    Vec4* place;
    s32 i;
    GasPuff* fresh;
    PrimSprite* sprite;
    GasPuff* puff;

    puff = self->mPuffs;
    self->mPrim->mBuffer ^= 1;
    buffer = self->mPrim->mBuffer;
    point = self->mPrim->mPoints[buffer];
    from = self->mPrim->mPoints[1 - buffer];
    sprite = self->mPrim->mVertices[buffer];
    self->mLife--;
    if (self->mLife == 0) {
        self->mIsEnding = 1;
        self->mAlphaFade = self->mAlpha / (f32)self->mFade;
        self->mSpeedFade = self->mSpeed / (f32)self->mFade;
    }
    PSVEC4Subtract(&self->mMatrix.mRow[3], &self->mBefore, &self->mWay);
    if (PSVECDotProduct(&self->mWay, &self->mWay) > 0.0f) {
        VecNormalize(&self->mWay, &self->mWay);
    }
    last = self->mNext - 1;
    if (last < 0) {
        last = kGasPuffs - 1;
    }
    for (i = 0; i < kGasPuffs; point++, from++, sprite++, puff++, i++) {
        PSVEC4Scale(&puff->mVelocity, &step, lbl_7F47E5D0);
        PSVEC4Add(from, &step, point);
        puff->mVelocity.y += self->mRise * lbl_7F47E5D0;
        if (lbl_7F47E5D0 == 1.0f) {
            puff->mVelocity.x *= 0.98f;
            puff->mVelocity.z *= 0.98f;
        } else if (lbl_7F47E5D0 > 0.0f) {
            drag = powf(0.98f, lbl_7F47E5D0);
            puff->mVelocity.x *= drag;
            puff->mVelocity.z *= drag;
        }
        age = self->mNext - 1 - i;
        if (age < 0) {
            age += kGasPuffs;
        }
        if (self->mIsFull) {
            alpha = self->mAlpha * (f32)(kGasPuffs - age) / 64.0f;
        } else if (self->mNext == 0) {
            alpha = 0;
        } else if (i > self->mNext) {
            alpha = 0;
        } else {
            alpha = self->mAlpha * (f32)i / (f32)self->mNext;
        }
        sprite->a = alpha;
        if (sprite->a != 0) {
            size = puff->mSize * (f32)(kGasPuffs - age) / 64.0f + self->mSizeOld * (f32)age / 64.0f;
            sprite->mWidth = size * puff->mCos;
            sprite->mHeight = size * puff->mSin;
        } else {
            sprite->mWidth = 0;
            sprite->mHeight = 0;
        }
        if (i == last) {
            at = *point;
        }
    }
    if (!self->mIsEnding) {
        PSVEC4Subtract(&at, &self->mMatrix.mRow[3], &step);
        size = sqrt(PSVECDotProduct(&step, &step));
        count = size / (self->mSize / 2.0f);
        if (lbl_7F47E5D0 == 1.0f) {
            count++;
        } else if (lbl_7F47E5D0 == 0.0f) {
            count = 0;
        } else if (self->mAge % (s32)(1.0f / lbl_7F47E5D0) == 0) {
            count++;
        }
        if (count > 0) {
            PSVEC4Subtract(&self->mMatrix.mRow[3], &at, &way);
            PSVEC4Scale(&way, &way, 1.0f / (f32)count);
            self->mSizeNow *= 0.1f * RandomBothWays() + 1.0f;
            if ((u32)Random() % 120 == 0) {
                self->mSizeNow = 1.25f * self->mSize;
            }
            if (self->mSizeNow > 1.25f * self->mSize) {
                self->mSizeNow = 1.25f * self->mSize;
            } else if (self->mSizeNow < 0.8f * self->mSize) {
                self->mSizeNow = 0.8f * self->mSize;
            }
            GAS_ANGLE(self->mAngles.x, self->mTurnX)
            GAS_ANGLE(self->mAngles.y, self->mTurnY)
            TransformSet(&self->mMatrix);
            TransformTurn(&self->mAngles);
            TransformGet2(&turned);
            for (k = 0; k < count; k++) {
                place = &self->mPrim->mPoints[buffer][self->mNext];
                picture = &((PrimSprite*)self->mPrim->mVertices[buffer])[self->mNext];
                fresh = &self->mPuffs[self->mNext];

                *place = at;
                PSVEC4Scale(&way, &step, (f32)(k + 1));
                PSVEC4Add(place, &step, place);
                place->x += self->mSize / 4.0f * RandomBothWays();
                place->y += self->mSize / 4.0f * RandomBothWays();
                place->z += self->mSize / 4.0f * RandomBothWays();
                PSVEC4Scale(&self->mWay, &fresh->mVelocity, -self->mSpeed);
                fresh->mVelocity.y += self->mRise * (f32)(k + 1) / (f32)count;
                fresh->mSize = self->mSizeNow * (0.4f * RandomBothWays() + 1.2f);
                angle = 2.0f * 3.1415937f * RandomBothWays();
                fresh->mCos = SinFolded(3.1415927f / 2.0f + angle);
                fresh->mSin = SinFolded(angle);
                picture->mWidth = fresh->mSize * fresh->mCos;
                picture->mHeight = fresh->mSize * fresh->mSin;
                picture->a = (u16)(s32)self->mAlpha + (u32)Random() % 5;
                if (++self->mNext >= kGasPuffs) {
                    self->mIsFull = 1;
                    self->mNext = 0;
                }
            }
        }
    }
    if (self->mIsEnding) {
        self->mSpeed -= self->mSpeedFade;
        if (self->mSpeed < 0.0f) {
            self->mSpeed = 0.0f;
        }
        self->mRise -= 0.01f;
        if (self->mRise < 0.0f) {
            self->mRise = 0.0f;
        }
        self->mAlpha -= self->mAlphaFade;
        if (self->mAlpha < 0.0f) {
            self->mAlpha = 0.0f;
        }
    }
    self->mBefore = self->mMatrix.mRow[3];
    self->mAge++;
    if (self->mAlpha <= 0.0f) {
        ActorEnd(self);
    }
}

void BombGasEnd(BombGas* self) {
    self->mPrim = fn_7F1C6BB4(self->mPrim);
}

s32 BombGasInitPrim(BombGas* self, Prim* prim, Texture* texture, s32 darkest, s32 brightest) {
    f32 range = brightest - darkest;
    s32 i;
    Vec4* point;
    PrimSprite* sprite;
    f32 gray;

    prim->mPriority = 0;
    PrimSetTexture(prim, texture);
    prim->mAlpha = 0x44;
    point = prim->mPoints[0];
    sprite = prim->mVertices[0];
    for (i = 0; i < kGasPuffs; i++) {
        *point = self->mMatrix.mRow[3];
        sprite->u0 = 0;
        sprite->v0 = 0;
        sprite->u1 = 4096;
        sprite->v1 = 4096;
        gray = range * (1.0f + RandomBothWays()) + (f32)darkest;
        sprite->r = gray;
        sprite->g = gray;
        sprite->b = gray;
        sprite->a = 0;
        sprite->mWidth = 0;
        sprite->mHeight = 0;
        point++;
        sprite++;
    }
    memcpy(prim->mPoints[1], prim->mPoints[0], kGasPuffs * sizeof(Vec4));
    memcpy(prim->mVertices[1], prim->mVertices[0], kGasPuffs * sizeof(PrimSprite));
    prim->mFlags |= 0xE000;
    return 1;
}

s32 BombGasInit(BombGas* self, Matrix at, s32 life, s32 fade, s32 darkest, s32 brightest, s32 alpha, f32 size, f32 speed) {
    Prim* prim;
    void* texture;

    self->mNext = 0;
    self->mAge = 0;
    self->mIsFull = 0;
    self->mMatrix = at;
    self->mBefore = self->mMatrix.mRow[3];
    self->mSize = 250.0f * size;
    self->mSizeNow = 250.0f * size;
    self->mSizeOld = 2000.0f * size;
    self->mSpeed = 50.0f * speed;
    self->mRise = 0.5f * speed;
    self->mAlpha = alpha;
    self->mLife = life;
    self->mFade = fade;
    self->mAngles.x = 0;
    self->mAngles.y = 0;
    self->mAngles.z = 0;
    self->mTurnX = 0;
    self->mTurnY = 0;
    self->x7f0_.x = 0.0f;
    self->x7f0_.y = 0.0f;
    self->x7f0_.z = 0.0f;
    self->x7f0_.w = 0.0f;
    prim = self->mPrim = PrimNew(0xA0005, 8, 8, 0);
    texture = TextureFind(NameHash("bombgas6_alp"));
    BombGasInitPrim(self, prim, texture, darkest, brightest);
    return 0;
}

void* NewBombGas(Matrix at, s32 life, s32 fade, s32 darkest, s32 brightest, s32 alpha, f32 size, f32 speed) {
    BombGas* self = ActorNew(9, kActorNoLowMemory, sizeof(BombGas), 0);

    if (self != NULL) {
        ActorSetFuncs(self, (ActorFunc)BombGasUpdate, (ActorFunc)BombGasEnd);
        self->mActor.mFlags |= 0x80;
        self->mActor.mSibling = NULL;
        self->mActor.mOwner = NULL;
        self->mActor.mChild = NULL;
        self->mActor.mMessage = ActorDefaultMessage;
        if (life < 20) {
            life = 20;
        }
        if (BombGasInit(self, at, life, fade, darkest, brightest, alpha, size, speed) < 0) {
            ActorEnd(self);
            return NULL;
        }
    }
    return self;
}
