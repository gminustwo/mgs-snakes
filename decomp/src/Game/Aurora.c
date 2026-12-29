#include "Engine/Actor.h"
#include "Engine/Memory.h"
#include "Engine/NameHash.h"
#include "Engine/ObjectDraw.h"
#include "Engine/Prim.h"
#include "Engine/Transform.h"
#include "Game/Aurora.h"
#include "Game/EffectMath.h"

enum {
    kAuroraPoints = 256,            /* of a curtain, lower and upper ones in turn */
    kAuroraFolds = 33,
    kAuroraMost = 10
};

/* A curtain is made of folds, each with a color, width and direction of its own. */
typedef struct Curtain {
    Vec4 mPoints[kAuroraPoints];    /* 0x0000 */
    s32 mRed[kAuroraFolds];         /* 0x1000 */
    s32 mGreen[kAuroraFolds];       /* 0x1084 */
    s32 mBlue[kAuroraFolds];        /* 0x1108 */
    s32 mAlpha[kAuroraFolds];       /* 0x118C */
    s32 mWidth[kAuroraFolds];       /* 0x1210 */
    s32 mAngle[kAuroraFolds];       /* 0x1294 */
    s32 mBegin[kAuroraFolds];       /* 0x1318  its first point; one after the last fold: 256 */
    s32 mPeriod[kAuroraFolds];      /* 0x139C  how long its brightness takes from least to most, 5 a frame */
    s32 mFolds;                     /* 0x1420 */
    struct Curtain* mNext;          /* 0x1424 */
} Curtain;
CHECK_SIZEOF(Curtain, 0x1428);

typedef struct Aurora {
    Actor mActor;                   /* 0x00 */
    Curtain* mCurtains;             /* 0x30 */
    Curtain* mFirst;                /* 0x34  the ones that are seen */
    Curtain* mFree;                 /* 0x38 */
    Prim* mPrim;                    /* 0x3C */
    u8 x40_[4];
    Matrix mMatrix;                 /* 0x44 */
    s16 mTime;                      /* 0x84  5 less each frame */
    s16 mCount;                     /* 0x86 */
    s16 mGroups;                    /* 0x88 */
    s16 mInGroup;                   /* 0x8A */
    f32 mHeight;                    /* 0x8C */
    f32 mWidth;                     /* 0x90 */
    f32 mDepth;                     /* 0x94 */
    s32 mRed, mGreen, mBlue;        /* 0x98 */
    s32 mAlpha;                     /* 0xA4 */
    s32 mRange;                     /* 0xA8  of the colors */
    u8 mIsOn;                       /* 0xAC */
    s32 mMoved;                     /* 0xB0  so many curtains have a place in sSides */
    s32 mSeed;                      /* 0xB4 */
    s32 mClock;                     /* 0xB8  5 a frame, up to 30000 */
} Aurora;
CHECK_SIZEOF(Aurora, 0xBC);

/* from a header of the original: several files begin with them */
static const f32 kNone = 0.0f;
static const f32 kPi = 3.1415927f;
static const f32 kHalfTurn = 2048.0f;

static f32 sSides[20];              /* where the curtains are, -1 to 1 */
static f32 sDepths[20];             /* -0.5 to 0.5 */
static s32 sAngles[20] = {0, 10, -10, 5, -5, 0, 0, 20, -30, -20, 0, 10, -10, 5, -5, 0, 0, 20, -30, -20};     /* degrees */
static f32 sAlphas[21] = {0.0f, 0.2f, 0.4f, 0.6f, 0.8f, 1.0f, 1.0f, 1.0f, 1.2f, 1.4f, 1.4f, 1.2f, 1.0f, 1.0f, 1.0f, 0.8f, 0.6f, 0.4f, 0.2f,
                          0.0f, 0.0f};              /* from one end to the other */

#define IS_HIGH(aurora) ((aurora)->mHeight > 100.0f && (aurora)->mHeight < 100000.0f)

/* how far a color's part may go; never more than one of the two ends needs correcting */
#define COLOR_LIMITS(low, high)                             \
    if (high > 0xFF) {                                      \
        high = 0xFF;                                        \
    } else if (low < 0) {                                   \
        low = 0;                                            \
    }

static void CurtainFlicker(Curtain* curtain, Aurora* self) {
    s32 rangeA, highA, lowA;
    s32 fold, highR, lowR, highG, lowG, highB, lowB;
    f32 part;

    rangeA = self->mRange >> 1;
    highR = self->mRed + (self->mRange >> 1);
    lowR = self->mRed - (self->mRange >> 1);
    highG = self->mGreen + (self->mRange >> 1);
    lowG = self->mGreen - (self->mRange >> 1);
    highB = self->mBlue + (self->mRange >> 1);
    lowB = self->mBlue - (self->mRange >> 1);
    COLOR_LIMITS(lowR, highR);
    COLOR_LIMITS(lowG, highG);
    COLOR_LIMITS(lowB, highB);
    if (rangeA > 12) {
        rangeA = 12;
    }
    highA = self->mAlpha + rangeA;
    lowA = self->mAlpha - rangeA;
    COLOR_LIMITS(lowA, highA);
    for (fold = 0; fold < curtain->mFolds; fold++) {
        curtain->mRed[fold] += RandomNext01(&self->mSeed) >= 0.5f ? 1 : -1;
        curtain->mGreen[fold] += RandomNext01(&self->mSeed) >= 0.5f ? 1 : -1;
        curtain->mBlue[fold] += (RandomNext01(&self->mSeed) >= 0.5f ? 1 : -1) * 2;
        if (curtain->mRed[fold] > highR) {
            curtain->mRed[fold] = highR;
        }
        if (curtain->mGreen[fold] > highG) {
            curtain->mGreen[fold] = highG;
        }
        if (curtain->mBlue[fold] > highB) {
            curtain->mBlue[fold] = highB;
        }
        if (curtain->mRed[fold] < lowR) {
            curtain->mRed[fold] = lowR;
        }
        if (curtain->mGreen[fold] < lowG) {
            curtain->mGreen[fold] = lowG;
        }
        if (curtain->mBlue[fold] < lowB) {
            curtain->mBlue[fold] = lowB;
        }
        if (fold != 0 && fold < curtain->mFolds) {
            part = (f32)(self->mClock % curtain->mPeriod[fold]) / (f32)curtain->mPeriod[fold];
            if (fold % 2 == 0) {
                part = 1.0f - part;
            }
            curtain->mAlpha[fold] = self->mAlpha + (highA - lowA) * sinf(kPi * part);
        }
    }
}

static void AuroraDraw(Aurora* self) {
    Curtain* curtain;
    Curtain* before = NULL;
    s32 count = 0;
    PrimVertex* vertex = NULL;
    Vec4* point = NULL;
    s32 i;
    Curtain* next;
    s32 end, fold;
    f32 part, rest, alpha;

    curtain = self->mFirst;
    if (curtain != NULL) {
        self->mPrim->mBuffer ^= 1;
        point = self->mPrim->mPoints[self->mPrim->mBuffer];
        vertex = self->mPrim->mVertices[self->mPrim->mBuffer];
    }
    while (curtain != NULL) {
        next = curtain->mNext;
        if (self->mIsOn == 1) {
            Matrix at;              /* nothing comes of these two */
            Vec4 first;

            fold = 0;
            at = self->mMatrix;
            ((Vec4*)&at)[3] = lbl_7F493220;
            first.x = kNone;
            first.y = kNone;
            first.z = kNone;
            first.w = 1.0f;
            CurtainFlicker(curtain, self);
            *(Vec4*)&first = curtain->mPoints[0];
            end = 0;
            for (i = 0; i < kAuroraPoints; i++) {
                if (i == end) {
                    fold++;
                    end = curtain->mBegin[fold];
                }
                part = (f32)(i % (end - curtain->mBegin[fold - 1])) / (f32)(end - curtain->mBegin[fold - 1]);
                alpha = CurveAt(sAlphas, (f32)(i % 64) / 64.0f);
                rest = 1.0f - part;
                *point++ = curtain->mPoints[i];
                vertex->r = curtain->mRed[fold - 1] * rest + curtain->mRed[fold] * part;
                vertex->g = curtain->mGreen[fold - 1] * rest + curtain->mGreen[fold] * part;
                vertex->b = curtain->mBlue[fold - 1] * rest + curtain->mBlue[fold] * part;
                if (IS_HIGH(self)) {
                    vertex->a = alpha * (curtain->mAlpha[fold - 1] * rest + curtain->mAlpha[fold] * part);
                } else {
                    vertex->a = curtain->mAlpha[fold - 1] * rest + alpha * (curtain->mAlpha[fold] * part);
                }
                vertex++;
            }
        } else {
            for (i = 0; i < kAuroraPoints; i++) {
                *point++ = lbl_7F493220;
                vertex->r = 0;
                vertex->g = 0;
                vertex->b = 0;
                vertex->a = 0;
                vertex++;
            }
        }
        if (self->mIsOn == 0) {
            if (before != NULL) {
                before->mNext = next;
            } else {
                self->mFirst = curtain->mNext;
            }
            curtain->mNext = self->mFree;
            self->mFree = curtain;
        } else {
            before = curtain;
        }
        curtain = next;
        count++;
    }
    if (count != 0) {
        while (count < self->mGroups * self->mInGroup / kAuroraPoints) {
            for (i = 0; i < kAuroraPoints; i++) {
                vertex->r = 0;
                vertex->g = 0;
                vertex->b = 0;
                vertex->a = 0;
                vertex++;
                *point++ = lbl_7F493220;
            }
            count++;
        }
        self->mPrim->mFlags &= ~kPrimHidden;
    } else {
        self->mPrim->mFlags |= kPrimHidden;
    }
}

static void AuroraMake(Aurora* self) {
    Vec4 points[kAuroraPoints];
    Matrix at;
    Angles angles;
    f32 step, wide;
    f32 size, angle;
    s32 i, k;
    Curtain* curtain;
    s32 end, half, gap, sign, highR, lowR, highG, lowG, highB, lowB;

    if (self->mCount <= 1) {
        sDepths[0] = kNone;
    } else {
        step = 1.0f / (self->mCount - 1.0f);
        sDepths[0] = 0.5f;
        for (i = 1; i < self->mCount; i++) {
            sDepths[i] = sDepths[i - 1] - step;
        }
    }
    for (i = 0; i < self->mMoved; i++) {
        sSides[i] = 2.0f * RandomNext01(&self->mSeed) - 1.0f;
    }
    for (i = 0; i < self->mCount; i++) {
        RandomNext01(&self->mSeed);
        curtain = self->mFree;
        if (curtain == NULL) {
            break;
        }
        self->mFree = curtain->mNext;
        curtain->mNext = self->mFirst;
        self->mFirst = curtain;
        curtain->mFolds = end = 0;
        for (k = 0; k < kAuroraPoints; k++) {
            Vec4* point;
            Vec4 way;
            f32 part;

            half = k / 2;
            if (k == end) {
                highR = self->mRed + (self->mRange >> 1);
                lowR = self->mRed - (self->mRange >> 1);
                highG = self->mGreen + (self->mRange >> 1);
                lowG = self->mGreen - (self->mRange >> 1);
                highB = self->mBlue + (self->mRange >> 1);
                lowB = self->mBlue - (self->mRange >> 1);
                COLOR_LIMITS(lowR, highR);
                COLOR_LIMITS(lowG, highG);
                COLOR_LIMITS(lowB, highB);
                if (IS_HIGH(self)) {
                    gap = 34;
                    wide = 1.7f;
                } else {
                    gap = 16;
                    wide = 1.0f;
                }
                curtain->mWidth[curtain->mFolds] = self->mWidth / 20.0f * wide * (0.5f + RandomNext01(&self->mSeed));
                sign = RandomNext01(&self->mSeed) < 0.5f ? 1 : -1;
                size = 40.0f * RandomNext01(&self->mSeed) + 40.0f;     /* degrees */
                angle = size * sign;
                angle = kHalfTurn * angle;
                curtain->mAngle[curtain->mFolds] = angle / 180.0f;
                curtain->mBegin[curtain->mFolds] = end;
                end = curtain->mBegin[curtain->mFolds] + (gap + (RandomNext(&self->mSeed) & 7) * 2);
                curtain->mRed[curtain->mFolds] = lowR + (highR - lowR) * RandomNext01(&self->mSeed);
                curtain->mGreen[curtain->mFolds] = lowG + (highG - lowG) * RandomNext01(&self->mSeed);
                curtain->mBlue[curtain->mFolds] = lowB + (highB - lowB) * RandomNext01(&self->mSeed);
                curtain->mAlpha[curtain->mFolds] = self->mAlpha;
                curtain->mPeriod[curtain->mFolds] = 1800;
                curtain->mFolds++;
            }
            point = &points[k];
            part = (f32)(k - curtain->mBegin[curtain->mFolds - 1]) / (f32)(end - curtain->mBegin[curtain->mFolds - 1]);
            point->x = self->mWidth * (half / 64.0f) - self->mWidth / 2.0f;
            point->y = self->mHeight * (k % 2 != 0);
            point->z = kNone;
            point->w = 1.0f;
            way.x = kNone;
            way.y = kNone;
            way.z = 1.0f;
            way.w = 1.0f;
            angles.x = angles.y = angles.z = 0;
            angles.y = curtain->mAngle[curtain->mFolds - 1];
            TransformSet(&kIdentity);
            TransformTurnYXZ(&angles);
            TransformPoints(&way, &way, 1);
            EffectScale(&way, &way, curtain->mWidth[curtain->mFolds - 1] * sinf(kPi * part + (curtain->mFolds % 2 == 0 ? kPi : kNone)));
            EffectAdd(point, point, &way);
        }
        curtain->mBegin[curtain->mFolds] = kAuroraPoints;
        curtain->mRed[curtain->mFolds] = 55.0f + (f32)(200.0f * RandomNext01(&self->mSeed));
        curtain->mGreen[curtain->mFolds] = 55.0f + (f32)(200.0f * RandomNext01(&self->mSeed));
        curtain->mBlue[curtain->mFolds] = 55.0f + (f32)(200.0f * RandomNext01(&self->mSeed));
        curtain->mAlpha[curtain->mFolds] = 0;
        at = self->mMatrix;
        at.mRow[3].x += self->mWidth * sSides[i];
        at.mRow[3].z += self->mDepth * sDepths[i];
        TransformSet(&at);
        angles.x = angles.y = angles.z = 0;
        angles.y += sAngles[i] * 2048 / 180.0f;
        TransformTurnYXZ(&angles);
        TransformPoints(points, curtain->mPoints, kAuroraPoints);
    }
}

static s32 AuroraIsFull(Aurora* self) {
    Curtain* curtain;
    s32 used = 0;

    for (curtain = self->mFirst; curtain != NULL; curtain = curtain->mNext) {
        used += kAuroraPoints;
    }
    return used >= self->mGroups * self->mInGroup;
}

static void AuroraUpdate(Aurora* self) {
    if (self->mTime < 0) {
        self->mTime = -1;
    } else if (AuroraIsFull(self) == 0) {
        AuroraMake(self);
    }
    self->mTime -= 5;
    self->mClock += 5;
    if (self->mClock >= 30000) {
        self->mClock = 0;
    }
    AuroraDraw(self);
}

static void AuroraEnd(Aurora* self) {
    if (self->mPrim != NULL) {
        self->mPrim = fn_7F1C6BB4(self->mPrim);
    }
    if (self->mCurtains != NULL) {
        MemoryFreeLater(self->mCurtains);
    }
}

static void CurtainsJoin(Curtain* curtain, s32 count) {
    s32 i;

    for (i = 0; i < count - 1; i++) {
        curtain->mNext = curtain + 1;
        curtain++;
    }
    curtain->mNext = NULL;
}

static void AuroraFill(Prim* prim, Texture* texture, s32 count) {
    s32 i, k, n;
    Vec4* point0 = prim->mPoints[0];
    Vec4* point1 = prim->mPoints[1];
    PrimVertex* vertex0 = prim->mVertices[0];
    PrimVertex* vertex1 = prim->mVertices[1];

    for (i = 0; i < count / kAuroraPoints; i++) {
        for (k = 0; k < 4; k++) {
            for (n = 0; n < 64; n++) {
                vertex1->u = vertex0->u = 4096.0f * (n / 2 / 32.0f / 4.0f + count * 0.25f);
                vertex1->v = vertex0->v = n % 2 ? 0x1000 : 0;
                vertex1->q = vertex0->q = 0x1000;
                vertex1->mFlags = vertex0->mFlags = n < 2 ? 0x8FFF : 0xFFF;
                vertex1->r = vertex0->r = 0;
                vertex1->g = vertex0->g = 0;
                vertex1->b = vertex0->b = 0;
                vertex1->a = vertex0->a = 0x20;
                vertex0++;
                vertex1++;
                *point0++ = lbl_7F493220;
                *point1++ = lbl_7F493220;
            }
        }
    }
}

static s32 AuroraInit(Aurora* self) {
    Texture* texture;
    Prim* prim;

    texture = TextureFind(NameHash("oarora00"));
    if (self->mGroups * self->mInGroup < 2) {
        return -1;
    }
    self->mCurtains = GV_AllocMemory(sizeof(Curtain) * self->mGroups * (self->mInGroup / 64));
    if (self->mCurtains == NULL) {
        return -1;
    }
    CurtainsJoin(self->mCurtains, self->mGroups * (self->mInGroup / 64));
    self->mFirst = NULL;
    self->mFree = self->mCurtains;
    prim = self->mPrim = PrimNew(0xB0002, self->mGroups, self->mInGroup, 0);
    if (prim == NULL) {
        return -1;
    }
    prim->mFlags |= 0x3000;
    prim->mFlags |= 0xE000;
    PrimSetTexture(prim, texture);
    prim->mAlpha = 0x48;
    AuroraFill(prim, texture, self->mGroups * self->mInGroup);
    return 0;
}

static s32 AuroraMessage(Aurora* self, s32 message, s32 value) {
    s32* from = (s32*)value;

    switch (message) {
    case 0:
        self->mCount = from[1];
        if (self->mCount > kAuroraMost) {
            self->mCount = kAuroraMost;
        }
        self->mHeight = from[2];
        self->mWidth = from[3] / 4.0f;
        self->mDepth = from[4];
        self->mRange = from[5];
        self->mMoved = from[6];
        if (self->mMoved > self->mCount) {
            self->mMoved = self->mCount;
        }
        self->mSeed = from[7];
        self->mTime = 1;
        self->mClock = 0;
        self->mIsOn = 1;
        break;
    case 2:
        self->mIsOn = 0;
        break;
    case 0x8000:
        self->mMatrix = *(Matrix*)value;
        break;
    default:
        return ActorDefaultMessage(self, message, value);
    }
    return 0;
}

void* NewAurora(Matrix* at, s32 count, u32 color) {
    Aurora* self = ActorNew(9, kActorNoLowMemory, sizeof(Aurora), 0);

    if (self != NULL) {
        self->mTime = -1;
        self->mClock = 0;
        self->mGroups = (count + 63) / 64;
        self->mInGroup = 64;
        self->mMatrix = *at;
        self->mRed = color & 0xFF;
        self->mGreen = color >> 8 & 0xFF;
        self->mBlue = color >> 16 & 0xFF;
        self->mAlpha = color >> 24;
        self->mIsOn = 0;
        self->mMoved = 0;
        self->mSeed = (u32)Random() >> 8;
        ActorSetFuncs(self, (ActorFunc)AuroraUpdate, (ActorFunc)AuroraEnd);
        self->mActor.mFlags |= 0x80;
        self->mActor.mSibling = NULL;
        self->mActor.mOwner = NULL;
        self->mActor.mChild = NULL;
        self->mActor.mMessage = ActorDefaultMessage;
        if (AuroraInit(self) < 0) {
            ActorEnd(self);
            return NULL;
        }
        ActorSetMessage(self, (ActorMessageFunc)AuroraMessage);
    }
    return self;
}
