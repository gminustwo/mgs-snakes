#include "Engine/Actor.h"
#include "Engine/NameHash.h"
#include "Engine/ObjectDraw.h"
#include "Engine/Prim.h"
#include "Engine/Script.h"
#include "Engine/Texture.h"
#include "Engine/Transform.h"
#include "Engine/Matrix.h"
#include "Game/ArcDots.h"
#include "Game/Control.h"
#include "Game/Effects.h"
#include "Game/MantisThing.h"
#include "Game/SoundPlace.h"
#include "Runtime/String.h"
#include "Sdk/MTX.h"

/* A place of the map where lightning strikes over and over: from both sides to a point in the middle, four bolts of 128 sprites that
   drift, spread and fade. */

enum { kBolts = 4, kDots = 128 };

typedef struct BoltDot {
    Vec4 mOffset;                   /* 0x00  from the line it belongs to */
    Vec4 mSpread;                   /* 0x10  and to a side of it, another one for each dot */
    Vec4 mDrift;                    /* 0x20 */
    Vec4 mDriftStep;                /* 0x30 */
} BoltDot;
CHECK_SIZEOF(BoltDot, 0x40);

typedef struct Lightning {
    Actor mActor;                   /* 0x0000 */
    s32 mName;                      /* 0x0030 */
    s32 mMap;                       /* 0x0034 */
    Prim* mPrim;                    /* 0x0038 */
    Matrix mMatrix;                 /* 0x003C  where it is */
    f32 mWidth;                     /* 0x007C  half of it */
    f32 mHeight;                    /* 0x0080 */
    Vec4 mRight;                    /* 0x0084  this strike's one end, */
    Vec4 mMiddle;                   /* 0x0094 */
    Vec4 mLeft;                     /* 0x00A4  and the other */
    s32 mFrames;                    /* 0x00B4  it is still seen */
    s32 mWait;                      /* 0x00B8  to the next one */
    BoltDot mDots[kBolts * kDots];  /* 0x00BC */
    Vec4 mMax;                      /* 0x80BC  a box around it all */
    Vec4 mMin;                      /* 0x80CC */
    u8 x80dc_[0x10];
    s32 mLightFrames;               /* 0x80EC */
    s32 mAlpha;                     /* 0x80F0 */
    s32 mAlphaStep;                 /* 0x80F4 */
    Vec4 mColor;                    /* 0x80F8  0 to 255 */
    s32 mIsSeen;                    /* 0x8108 */
    s32 mIsNear;                    /* 0x810C  1: it is heard only as far away as mReach */
    f32 mReach;                     /* 0x8110 */
    s32 mSeed;                      /* 0x8114  its own random numbers */
    s32 mTime;                      /* 0x8118 */
} Lightning;
CHECK_OFFSETOF(Lightning, mMax, 0x80BC);
CHECK_SIZEOF(Lightning, 0x811C);

static u32 LightningRandom(Lightning* self, u32 count);

static void LightningStrike(Lightning* self) {
    Matrix matrix;
    Vec4 at, half, way, across, along, step, step2, other;
    f32 bend[3];
    f32 speed[3];
    s32 turning[3];
    Angles angles, low, high;
    s32 isRight, first, m, n, i, k, number;
    Vec4* point;
    BoltDot* dot;

    self->mAlpha = 128;
    self->mAlphaStep = 128 / self->mFrames;
    self->mLightFrames = 4;
    self->mRight.x = self->mWidth;
    self->mRight.y = self->mHeight * RandomBothWays();
    self->mRight.z = -10.0f;
    self->mRight.w = 1.0f;
    self->mLeft.x = -self->mWidth;
    self->mLeft.y = self->mHeight * RandomBothWays();
    self->mLeft.z = -10.0f;
    self->mLeft.w = 1.0f;
    PSVEC4Add(&self->mRight, &self->mLeft, &self->mMiddle);
    PSVEC4Scale(&self->mMiddle, &self->mMiddle, 0.5f);
    self->mMiddle.z += 20.0f * RandomBothWays() + 120.0f;
    self->mMiddle.w = 1.0f;
    TransformSet(&self->mMatrix);
    TransformPoints(&self->mRight, &self->mRight, 3);
    PSVEC4Subtract(&self->mMiddle, &self->mRight, &half);
    PSVEC4Subtract(&self->mLeft, &self->mRight, &across);
    VecNormalize(&across, &across);
    PSVEC4Scale(&across, &along, PSVECDotProduct(&across, &half));
    PSVEC4Subtract(&half, &along, &other);
    PSVEC4Scale(&along, &step, 1.0f / 256.0f);
    PSVEC4Add(&along, &self->mRight, &along);
    PSVEC4Subtract(&self->mLeft, &self->mMiddle, &way);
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
    isRight = Random() & 1;
    dot = self->mDots;
    point = self->mPrim->mPoints[self->mPrim->mBuffer];
    for (i = 0; i < kBolts; i++) {
        first = i * (kBolts * kDots) / 4;
        for (k = 0; k < kDots; k++) {
            number = k + first;
            *point = lbl_7F493220;
            if (k % 16 == 0) {
                if (isRight) {
                    angles.z = (u32)Random() % 80 + 64;
                } else {
                    angles.z = (u32)-Random() % 80 - 64;
                }
                angles.z /= 32.0f;
                if (number < 384) {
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
                } else {
                    for (m = 0; m < 3; m++) {
                        if (bend[m] > 0.0f) {
                            speed[m] = -0.036f - 0.004f * RandomBothWays();
                        } else {
                            speed[m] = 0.004f * RandomBothWays() + 0.036f;
                        }
                        speed[m] *= 0.0625f;
                    }
                }
            }
            TransformSet(&matrix);
            TransformTurn(&angles);
            TransformGet2(&matrix);
            if (number == 0) {
                at = self->mRight;
                dot->mOffset = lbl_7F493220;
                PSVEC4Scale(&matrix.mRow[0], &dot->mSpread, 70.0f);
                dot->mDrift = lbl_7F493220;
                dot->mDriftStep = lbl_7F493220;
            } else if (number < 256) {
                PSVEC4Add(&at, &step, &at);
                PSVEC4Scale(&other, &dot->mOffset, (0x10000 - (256 - number) * (256 - number)) / 65536.0f);
                PSVEC4Scale(&matrix.mRow[0], &dot->mSpread, 70.0f);
            } else {
                PSVEC4Add(&at, &step2, &at);
                PSVEC4Scale(&other, &dot->mOffset, (0x10000 - (number - 256) * (number - 256)) / 65536.0f);
                PSVEC4Scale(&matrix.mRow[0], &dot->mSpread, 70.0f);
            }
            dot->mDriftStep.x = 20.0f * bend[0];
            dot->mDriftStep.y = 20.0f * bend[1];
            dot->mDriftStep.z = 20.0f * bend[2];
            bend[0] += speed[0];
            bend[1] += speed[1];
            bend[2] += speed[2];
            PSVEC4Scale(&dot->mDriftStep, &dot->mDrift, 17.5f);
            dot++;
            point++;
        }
    }
    switch (LightningRandom(self, 5)) {
    case 0:
        matrix = self->mMatrix;
        matrix.mRow[3] = self->mLeft;
        low.x = -0x200;
        low.y = -0x200;
        low.z = 1;
        high.x = 0x400;
        high.y = 0x400;
        high.z = 1;
        fn_7F1D4B50(20, &self->mMatrix, &low, &high, 1.0f, 25.0f * RandomBothWays() + 100.0f, 10.0f, 1.0f, &self->mColor, 15);
        if (self->mIsNear == 0) {
            SoundPlayAt(0x4E, &self->mLeft, 0);
        } else {
            PSVEC4Subtract(&self->mLeft, &gSnakePosition, &across);
            if (PSVECDotProduct(&across, &across) < self->mReach * self->mReach) {
                SoundPlayAt(0x4E, &self->mLeft, 0);
            }
        }
        break;
    case 1:
        matrix = self->mMatrix;
        matrix.mRow[3] = self->mRight;
        low.x = -0x200;
        low.y = -0x200;
        low.z = 1;
        high.x = 0x400;
        high.y = 0x400;
        high.z = 1;
        fn_7F1D4B50(20, &matrix, &low, &high, 1.0f, 25.0f * RandomBothWays() + 125.0f, 10.0f, 1.0f, &self->mColor, 15);
        if (self->mIsNear == 0) {
            SoundPlayAt(0x4E, &self->mRight, 0);
        } else {
            PSVEC4Subtract(&self->mRight, &gSnakePosition, &across);
            if (PSVECDotProduct(&across, &across) < self->mReach * self->mReach) {
                SoundPlayAt(0x4E, &self->mRight, 0);
            }
        }
        break;
    }
}

/* A random number below count. */
static u32 LightningRandom(Lightning* self, u32 count) {
    return (u32)RandomNext(&self->mSeed) % count;
}

/* The next frame of a strike. */
static void LightningMove(Lightning* self) {
    Vec4 across, at;
    s32 buffer;
    Vec4 half, way;
    s32 i;
    Vec4 along;
    s32 k;
    Vec4 step, step2;
    Vec4* point;
    PrimSprite* sprite;
    Vec4 other;
    BoltDot* dot;

    dot = self->mDots;
    buffer = self->mPrim->mBuffer;
    sprite = self->mPrim->mVertices[buffer];
    PSVEC4Subtract(&self->mMiddle, &self->mRight, &half);
    PSVEC4Subtract(&self->mLeft, &self->mRight, &across);
    VecNormalize(&across, &across);
    PSVEC4Scale(&across, &along, PSVECDotProduct(&across, &half));
    PSVEC4Subtract(&half, &along, &other);
    PSVEC4Scale(&along, &step, 1.0f / 256.0f);
    PSVEC4Add(&along, &self->mRight, &along);
    PSVEC4Subtract(&self->mLeft, &self->mMiddle, &way);
    PSVEC4Scale(&across, &step2, PSVECDotProduct(&across, &way));
    PSVEC4Scale(&step2, &step2, 1.0f / 256.0f);
    point = self->mPrim->mPoints[buffer];
    for (i = 0; i < 2; i++) {
        for (k = 0; k < 256; k++, point++, sprite++, dot++) {
            if (i == 0 && k == 0) {
                at = self->mRight;
                PSVEC4Add(&self->mRight, &dot->mOffset, point);
                PSVEC4Add(point, &dot->mSpread, point);
            } else {
                if (i < 2) {            /* always: a mistake of the game's, the half after the middle has a step of its own */
                    PSVEC4Add(&at, &step, &at);
                } else {
                    PSVEC4Add(&at, &step2, &at);
                }
                DotPlace(point, &at, &dot->mOffset, &dot->mDrift, &dot->mSpread);
                PSVEC4Subtract(&dot->mDrift, &dot->mDriftStep, &dot->mDrift);
                if (self->mWait < self->mFrames / 2) {
                    PSVEC4Scale(&dot->mOffset, &dot->mOffset, 1.03f);
                    PSVEC4Scale(&dot->mSpread, &dot->mSpread, 1.02f);
                } else {
                    PSVEC4Scale(&dot->mOffset, &dot->mOffset, 0.99f);
                    PSVEC4Scale(&dot->mSpread, &dot->mSpread, 0.98f);
                }
                PSVEC4Scale(&dot->mDriftStep, &dot->mDriftStep, 0.97f);
            }
            sprite->a = self->mAlpha;
        }
    }
    self->mAlpha -= self->mAlphaStep;
}

static void LightningUpdate(Lightning* self) {
    Vec4 way;

    self->mPrim->mBuffer ^= 1;
    if (--self->mWait == 0) {
        self->mFrames = LightningRandom(self, 10) + 4;
        self->mWait = self->mFrames + LightningRandom(self, 90);
        if (!(ChannelsMissBoxAll(&kIdentity, &self->mMax, &self->mMin) & 0x1000)) {
            self->mIsSeen = 1;
            self->mPrim->mHidden &= ~0x3000;
            LightningStrike(self);
            if (self->mIsNear == 0) {
                SoundPlaySpaced(0x87A, &self->mMiddle, 0, 5);
            } else {
                PSVEC4Subtract(&self->mMiddle, &gSnakePosition, &way);
                if (PSVECDotProduct(&way, &way) < self->mReach * self->mReach) {
                    SoundPlaySpaced(0x87A, &self->mMiddle, 0, 5);
                }
            }
        } else if (self->mIsNear == 0) {
            SoundPlaySpaced(0x87A, &self->mMatrix.mRow[3], 0, 5);
            if ((u32)Random() % 3 != 0) {
                SoundPlayAt(0x879, &self->mMatrix.mRow[3], 0);
            }
        } else {
            PSVEC4Subtract(&self->mMatrix.mRow[3], &gSnakePosition, &way);
            if (PSVECDotProduct(&way, &way) < self->mReach * self->mReach) {
                SoundPlaySpaced(0x87A, &self->mMatrix.mRow[3], 0, 5);
                if ((u32)Random() % 3 != 0) {
                    SoundPlayAt(0x879, &self->mMatrix.mRow[3], 0);
                }
            }
        }
    } else if (self->mFrames > 0 && self->mIsSeen == 1) {
        LightningMove(self);
        self->mFrames--;
    } else {
        self->mIsSeen = 0;
        self->mPrim->mHidden |= 0x3000;
    }
    if (self->mLightFrames > 0) {
        f32 reach = 200.0f * RandomBothWays() + 1000.0f;
        f32 radius = 100.0f * RandomBothWays() + 500.0f;

        LightAddPoint(&self->mMiddle, radius, reach, (s32)self->mColor.z << 16 | ((s32)self->mColor.x | (s32)self->mColor.y << 8), 0x200);
        self->mLightFrames--;
    }
    self->mTime++;
}

static void LightningEnd(Lightning* self) {
    self->mPrim = fn_7F1C6BB4(self->mPrim);
}

static s32 LightningMakePrim(Lightning* self) {
    Prim* prim = self->mPrim = PrimNew(0xB0004, 16, 32, 0);
    s32 i;
    Vec4* point;
    PrimSprite* sprite;
    Texture* texture = TextureFind(NameHash("flare0_msk"));
    s32 k;

    prim->mPriority = 0;
    PrimSetTexture(prim, texture);
    prim->mAlpha = 0x48;
    point = prim->mPoints[0];
    sprite = prim->mVertices[0];
    for (i = 0; i < kBolts; i++) {
        for (k = 0; k < kDots; k++) {
            *point = lbl_7F493220;
            point++;
            sprite->u0 = 0;
            sprite->v0 = 0;
            sprite->u1 = 0x1000;
            sprite->v1 = 0x1000;
            sprite->mWidth = 10;
            sprite->mHeight = 10;
            sprite->r = 0x20;
            sprite->g = 0x40;
            sprite->b = 0xFF;
            sprite->a = 0;
            sprite++;
        }
    }
    memcpy(prim->mPoints[1], prim->mPoints[0], kBolts * kDots * sizeof(Vec4));
    memcpy(prim->mVertices[1], prim->mVertices[0], kBolts * kDots * sizeof(PrimSprite));
    prim->mFlags |= 0xE000;
    return 1;
}

static void LightningInit(Lightning* self) {
    Vec4 place;
    Angles angles;

    if (ScriptFind('p') != NULL) {
        place.x = ScriptNextNumber();
        place.y = ScriptNextNumber();
        place.z = ScriptNextNumber();
        place.w = 1.0f;
    }
    if (ScriptFind('r') != NULL) {
        angles.x = ScriptNextNumber();
        angles.y = ScriptNextNumber();
        angles.z = ScriptNextNumber();
    }
    if (ScriptFind('w') != NULL) {
        self->mWidth = ScriptNextNumber();
        self->mWidth *= 0.5f;
    }
    if (ScriptFind('h') != NULL) {
        self->mHeight = ScriptNextNumber();
        self->mHeight *= 0.5f;
    }
    if (ScriptFind('m') != NULL) {
        self->mIsNear = ScriptNextNumber();
        if (self->mIsNear == 1 && ScriptFind('l') != NULL) {
            self->mReach = ScriptNextNumber();
        }
    } else {
        self->mIsNear = 0;
    }
    TransformMake(&place, &angles);
    TransformGet2(&self->mMatrix);
    self->mMax.x = 500.0f;
    self->mMax.y = 1000.0f;
    self->mMax.z = 1000.0f;
    self->mMax.w = 1.0f;
    TransformSet(&self->mMatrix);
    TransformPoints(&self->mMax, &self->mMax, 1);
    self->mMin.x = -500.0f;
    self->mMin.y = -1000.0f;
    self->mMin.z = -500.0f;
    self->mMin.w = 1.0f;
    TransformSet(&self->mMatrix);
    TransformPoints(&self->mMin, &self->mMin, 1);
    self->mColor.x = 32.0f;
    self->mColor.y = 100.0f;
    self->mColor.z = 190.0f;
    self->mColor.w = 64.0f;
    self->mWait = 1;
    self->mLightFrames = 0;
    self->mIsSeen = 0;
    self->mSeed = 0xBDB42F;
    self->mTime = 0;
    LightningMakePrim(self);
}

void* NewLightning(s32 name, s32 map) {
    Lightning* self = ActorNew(9, kActorNoLowMemory, sizeof(Lightning), 0);

    if (self != NULL) {
        ActorSetFuncs(self, (ActorFunc)LightningUpdate, (ActorFunc)LightningEnd);
        self->mActor.mFlags |= 0x80;
        self->mActor.mSibling = NULL;
        self->mActor.mOwner = NULL;
        self->mActor.mChild = NULL;
        self->mActor.mMessage = ActorDefaultMessage;
        self->mName = name;
        self->mMap = map;
        LightningInit(self);
    }
    return self;
}
