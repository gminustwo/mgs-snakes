#include "Engine/Actor.h"
#include "Engine/Matrix.h"
#include "Engine/ObjectDraw.h"
#include "Engine/Prim.h"
#include "Engine/Texture.h"
#include "Engine/Transform.h"
#include "Game/ArcDots.h"
#include "Game/Effects.h"
#include "Runtime/String.h"
#include "Sdk/MTX.h"

/* An electric arc from one place by way of another to a third, as Game/LongArc.c with half as many sprites. Both ends move with their
 * owners. */

enum { kPieces = 16, kPieceDots = 32, kDots = kPieces * kPieceDots };

typedef struct ShortArc {
    Actor mActor;                   /* 0x0000 */
    Prim* mPrim;                    /* 0x0030 */
    Vec4* mFrom;                    /* 0x0034 */
    Vec4 mMiddle;                   /* 0x0038 */
    Vec4* mTo;                      /* 0x0048 */
    ArcDot mDots[kDots];            /* 0x004C */
    s32 mAlpha;                     /* 0x804C */
    s32 mAlphaStep;                 /* 0x8050 */
    s32 mTime;                      /* 0x8054 */
    s32 mFrames;                    /* 0x8058 */
    f32 mSize;                      /* 0x805C  the sprites' */
} ShortArc;
CHECK_SIZEOF(ShortArc, 0x8060);

static void ShortArcUpdate(ShortArc* self) {
    Vec4 across, at, half, way, along, step, step2, other;
    s32 i, j, k, buffer;
    Vec4* point;
    PrimSprite* sprite;
    ArcDot* dot;

    dot = self->mDots;
    self->mPrim->mBuffer ^= 1;
    buffer = self->mPrim->mBuffer;
    sprite = self->mPrim->mVertices[buffer];
    PSVEC4Subtract(&self->mMiddle, self->mFrom, &half);
    PSVEC4Subtract(self->mTo, self->mFrom, &across);
    VecNormalize(&across, &across);
    PSVEC4Scale(&across, &along, PSVECDotProduct(&across, &half));
    PSVEC4Subtract(&half, &along, &other);
    PSVEC4Scale(&along, &step, 1.0f / 256.0f);
    PSVEC4Add(&along, self->mFrom, &along);
    PSVEC4Subtract(self->mTo, &self->mMiddle, &way);
    PSVEC4Scale(&across, &step2, PSVECDotProduct(&across, &way));
    PSVEC4Scale(&step2, &step2, 1.0f / 256.0f);
    for (i = 0; i < 2; i++) {
        point = self->mPrim->mPoints[buffer] + i * kPieces / 2 * kPieceDots;
        for (j = 0; j < kPieces / 2; j++) {
            for (k = 0; k < kPieceDots; k++, point++, sprite++, dot++) {
                if (i == 0 && j == 0 && k == 0) {
                    at = *self->mFrom;
                    PSVEC4Add(self->mFrom, &dot->mOffset, point);
                    PSVEC4Add(point, &dot->mSpeed, point);
                } else {
                    if (i < 2) {                /* always: the game's mistake */
                        PSVEC4Add(&at, &step, &at);
                    } else {
                        PSVEC4Add(&at, &step2, &at);
                    }
                    DotPlace(point, &at, &dot->mOffset, &dot->mShake, &dot->mSpeed);
                    PSVEC4Subtract(&dot->mShake, &dot->mShakeSpeed, &dot->mShake);
                    if (self->mTime < self->mFrames / 2) {
                        PSVEC4Scale(&dot->mOffset, &dot->mOffset, 1.03f);
                        PSVEC4Scale(&dot->mSpeed, &dot->mSpeed, 1.02f);
                    } else {
                        PSVEC4Scale(&dot->mOffset, &dot->mOffset, 0.99f);
                        PSVEC4Scale(&dot->mSpeed, &dot->mSpeed, 0.98f);
                    }
                    PSVEC4Scale(&dot->mShakeSpeed, &dot->mShakeSpeed, 0.97f);
                }
                sprite->a = self->mAlpha;
            }
        }
    }
    self->mAlpha -= self->mAlphaStep;
    if (++self->mTime >= self->mFrames) {
        ActorEnd(self);
    }
}

static void ShortArcEnd(ShortArc* self) {
    if (self->mPrim != NULL) {
        self->mPrim = fn_7F1C6BB4(self->mPrim);
    }
}

static s32 ShortArcMakePrim(ShortArc* self, Prim* prim, Texture* texture, const Vec4* color) {
    Matrix matrix;
    Vec4 at, half, way, across, along, step, step2, other;
    f32 bend[3];                    /* about the three axes, how it changes, and 1, -1: it is on its way back */
    f32 speed[3];
    s32 turning[3];
    Angles angles;
    s32 j, k, n, i, number;
    Vec4* point;
    PrimSprite* sprite;
    ArcDot* dot;
    s32 isRight;

    prim->mPriority = 0;
    PrimSetTexture(prim, texture);
    prim->mAlpha = 0x48;
    PSVEC4Subtract(&self->mMiddle, self->mFrom, &half);
    PSVEC4Subtract(self->mTo, self->mFrom, &across);
    VecNormalize(&across, &across);
    PSVEC4Scale(&across, &along, PSVECDotProduct(&across, &half));
    PSVEC4Subtract(&half, &along, &other);
    PSVEC4Scale(&along, &step, 1.0f / 256.0f);
    PSVEC4Add(&along, self->mFrom, &along);
    PSVEC4Subtract(self->mTo, &self->mMiddle, &way);
    PSVEC4Scale(&across, &step2, PSVECDotProduct(&across, &way));
    PSVEC4Scale(&step2, &step2, 1.0f / 256.0f);
    fn_7F1C6BF4(&across, &lbl_7F493220, &angles);
    TransformSet(&kIdentity);
    TransformTurn(&angles);
    angles.x = 0;
    angles.y = 0;
    angles.z = Random() & 0xFFF;
    TransformTurn(&angles);
    TransformGet2(&matrix);
    bend[0] = 0.0f;
    bend[1] = 0.0f;
    bend[2] = 0.0f;
    speed[0] = 0.0f;
    speed[1] = 0.0f;
    speed[2] = 0.0f;
    turning[0] = 0;
    turning[1] = 0;
    turning[2] = 0;
    isRight = (u8)(Random() & 1);
    dot = self->mDots;
    point = prim->mPoints[0];
    sprite = prim->mVertices[0];
    for (i = 0; i < 4; i++) {
        for (j = 0; j < kPieces / 4; j++) {
            for (k = 0; k < kPieceDots; k++) {
                *point = lbl_7F493220;
                sprite->u0 = 0;
                sprite->v0 = 0;
                sprite->u1 = 0x1000;
                sprite->v1 = 0x1000;
                sprite->mWidth = self->mSize;
                sprite->mHeight = self->mSize;
                sprite->r = color->x;
                sprite->g = color->y;
                sprite->b = color->z;
                sprite->a = color->w;
                point++;
                sprite++;
                if (k % 16 == 0) {
                    if (isRight) {
                        angles.z = (u32)Random() % 80 + 64;
                    } else {
                        angles.z = (u32)-Random() % 80 - 64;
                    }
                    angles.z /= 32.0f;
                    if (j + i * kPieces / 4 < kPieces * 3 / 4) {
                        for (n = 0; n < 3; n++) {
                            if (turning[n] == 1) {
                                speed[n] = -0.036f - 0.004f * RandomBothWays();
                                if (bend[n] + speed[n] < 0.25f) {
                                    turning[n] = 0;
                                }
                            } else if (turning[n] == -1) {
                                speed[n] = 0.004f * RandomBothWays() + 0.036f;
                                if (bend[n] + speed[n] > -0.25f) {
                                    turning[n] = 0;
                                }
                            } else {
                                speed[n] = 0.04f * RandomBothWays();
                                if (bend[n] + speed[n] > 0.3f) {
                                    turning[n] = 1;
                                } else if (bend[n] + speed[n] < -0.3f) {
                                    turning[n] = -1;
                                }
                            }
                            speed[n] *= 0.0625f;
                        }
                    } else {                    /* the last quarter straightens */
                        for (n = 0; n < 3; n++) {
                            if (bend[n] > 0.0f) {
                                speed[n] = -0.036f - 0.004f * RandomBothWays();
                            } else {
                                speed[n] = 0.004f * RandomBothWays() + 0.036f;
                            }
                            speed[n] *= 0.0625f;
                        }
                    }
                }
                number = k + (j * kPieceDots + i * kDots / 4);
                TransformSet(&matrix);
                TransformTurn(&angles);
                TransformGet2(&matrix);
                if (number == 0) {
                    at = *self->mFrom;
                    dot->mOffset = lbl_7F493220;
                    PSVEC4Scale(&matrix.mRow[0], &dot->mSpeed, 40.0f);
                    dot->mShake = lbl_7F493220;
                    dot->mShakeSpeed = lbl_7F493220;
                } else if (number < kDots / 2) {
                    PSVEC4Add(&at, &step, &at);
                    PSVEC4Scale(&other, &dot->mOffset, (0x10000 - (kDots / 2 - number) * (kDots / 2 - number)) / 65536.0f);
                    PSVEC4Scale(&matrix.mRow[0], &dot->mSpeed, 40.0f);
                } else {
                    PSVEC4Add(&at, &step2, &at);
                    PSVEC4Scale(&other, &dot->mOffset, (0x10000 - (number - kDots / 2) * (number - kDots / 2)) / 65536.0f);
                    PSVEC4Scale(&matrix.mRow[0], &dot->mSpeed, 40.0f);
                }
                dot->mShakeSpeed.x = 40.0f * bend[0];
                dot->mShakeSpeed.y = 40.0f * bend[1];
                dot->mShakeSpeed.z = 40.0f * bend[2];
                bend[0] += speed[0];
                bend[1] += speed[1];
                bend[2] += speed[2];
                PSVEC4Scale(&dot->mShakeSpeed, &dot->mShake, 17.5f);
                dot++;
            }
        }
    }
    memcpy(prim->mPoints[1], prim->mPoints[0], kDots * sizeof(Vec4));
    memcpy(prim->mVertices[1], prim->mVertices[0], kDots * sizeof(PrimSprite));
    prim->mFlags |= 0xE000;
    return 1;
}

static s32 ShortArcInit(ShortArc* self, Vec4* from, Vec4* by, Vec4* to, const Vec4* color, s32 frames, f32 size) {
    Prim* prim;
    Texture* texture;

    self->mFrom = from;
    self->mMiddle = *by;
    self->mTo = to;
    self->mFrames = frames;
    self->mTime = 0;
    self->mAlpha = color->w;
    self->mAlphaStep = (s32)color->w / self->mFrames;
    self->mSize = size;
    prim = self->mPrim = PrimNew(0xB0004, kPieces, kPieceDots, 0);
    if (prim == NULL) {
        return -1;
    }
    texture = TextureFind(0x606825);
    ShortArcMakePrim(self, prim, texture, color);
    return 0;
}

void* fn_7F1899C8(const Vec4* from, const Vec4* by, const Vec4* to, f32 size, const Vec4* color, s32 frames) {
    ShortArc* self = ActorNew(9, kActorNoLowMemory, sizeof(ShortArc), 0);

    if (self != NULL) {
        ActorSetFuncs(self, (ActorFunc)ShortArcUpdate, (ActorFunc)ShortArcEnd);
        self->mActor.mFlags |= 0x80;
        self->mActor.mSibling = NULL;
        self->mActor.mOwner = NULL;
        self->mActor.mChild = NULL;
        self->mActor.mMessage = ActorDefaultMessage;
        if (ShortArcInit(self, (Vec4*)from, (Vec4*)by, (Vec4*)to, color, frames, size) < 0) {
            ActorEnd(self);
            return NULL;
        }
    }
    return self;
}
