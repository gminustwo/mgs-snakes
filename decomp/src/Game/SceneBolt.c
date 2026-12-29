#include "Engine/Actor.h"
#include "Engine/Matrix.h"
#include "Engine/System.h"
#include "Game/PairEffects.h"
#include "Game/PairMath.h"

/* Strikes a bolt between two places when a cutscene says so, with a flash and sparks at each end (Game/Bolt.c, Game/BoltFlash.c and
   Game/BoltSparks.c). */

#ifndef __MWERKS__
#define fmaf __builtin_fmaf
#endif

/* what the parts are made with; the scene gives lengths, which are kept as parts of the way between the two places */
typedef struct BoltShape {
    s32 mCount;                     /* 0x00  bends */
    f32 mBend;                      /* 0x04 */
    f32 mWidth;                     /* 0x08 */
    f32 mWait;                      /* 0x0C */
    f32 mLife;                      /* 0x10 */
    u32 mColor;                     /* 0x14 */
} BoltShape;
CHECK_SIZEOF(BoltShape, 0x18);

typedef struct FlashShape {
    f32 mSize;                      /* 0x00 */
    f32 mLife;                      /* 0x04 */
    u32 mColor;                     /* 0x08 */
} FlashShape;
CHECK_SIZEOF(FlashShape, 0xC);

typedef struct SparkShape {
    s32 mCount;                     /* 0x00 */
    f32 mReach;                     /* 0x04 */
    f32 mSize;                      /* 0x08 */
    f32 mLife;                      /* 0x0C */
    u32 mColor;                     /* 0x10 */
} SparkShape;
CHECK_SIZEOF(SparkShape, 0x14);

typedef struct SceneBolt {
    Actor mActor;                   /* 0x00 */
    Matrix mAt;                     /* 0x30 */
    Vec4 mOffset;                   /* 0x70  of the other end */
    f32 mLength;                    /* 0x80 */
    s32 mPhase;                     /* 0x84 */
    BoltShape mBoltShape;           /* 0x88 */
    FlashShape mFlashShape;         /* 0xA0 */
    SparkShape mSparkShape;         /* 0xAC */
    void* mBolt;                    /* 0xC0 */
    void* mFlashes[2];              /* 0xC4 */
    void* mSparks[2];               /* 0xCC */
    f32 mTime;                      /* 0xD4 */
} SceneBolt;
CHECK_SIZEOF(SceneBolt, 0xD8);

enum { kSceneBoltRests, kSceneBoltStrikes, kSceneBoltShows };       /* mPhase */

/* the messages; a color is red, green, blue and alpha */
enum {
    kSceneBoltStrike,
    kSceneBoltStop,
    kSceneBoltShape,                /* bends, height of the arch, width, life, color */
    kSceneBoltFlash,                /* size, life, color */
    kSceneBoltSparks,               /* count, reach, size, life, color */
    kSceneBoltPlace = 0x8000        /* a matrix */
};

/* how long a vector is */
static f32 VecSize(const register Vec4* v) {
#ifdef __MWERKS__
    register f32 root, z, part;
    register f32 half = 0.5f, three = 3.0f;
    register f32 xy;

    asm {
        psq_l xy, 0(v), 0, 0
        ps_mul xy, xy, xy
        psq_l z, 8(v), 1, 0
        ps_madd z, z, z, xy
        ps_sum0 z, z, z, xy
        frsqrte root, z
        fmuls part, root, root
        fmuls root, root, half
        fnmsubs part, z, part, three
        fmuls root, root, part
        fmuls root, root, z
    }
    return root;
#else
    f32 square = fmaf(v->z, v->z, v->x * v->x) + v->y * v->y;
    f32 root = __builtin_ppc_frsqrte(square);
    f32 part = -fmaf(square, root * root, -3.0f);

    return root * 0.5f * part * square;
#endif
}

static void SceneBoltStop(SceneBolt* self) {
    if (self->mBolt != NULL) {
        ActorEnd(self->mBolt);
        self->mBolt = NULL;
    }
    if (self->mFlashes[0] != NULL) {
        ActorEnd(self->mFlashes[0]);
        self->mFlashes[0] = NULL;
    }
    if (self->mFlashes[1] != NULL) {
        ActorEnd(self->mFlashes[1]);
        self->mFlashes[1] = NULL;
    }
    if (self->mSparks[0] != NULL) {
        ActorEnd(self->mSparks[0]);
        self->mSparks[0] = NULL;
    }
    if (self->mSparks[1] != NULL) {
        ActorEnd(self->mSparks[1]);
        self->mSparks[1] = NULL;
    }
}

static void SceneBoltUpdate(SceneBolt* self) {
    switch (self->mPhase) {
    case kSceneBoltRests:
        return;
    case kSceneBoltStrikes: {
        Matrix at = self->mAt;
        Vec4* end = &at.mRow[3];

        PairApply(end, &self->mAt, &self->mOffset);
        self->mBolt = NewBolt(&self->mAt, end, self->mBoltShape.mCount, self->mBoltShape.mBend, self->mBoltShape.mWidth, self->mBoltShape.mWait,
                              self->mBoltShape.mLife, self->mBoltShape.mColor);
        self->mFlashes[0] = NewBoltFlash(&self->mAt, self->mFlashShape.mSize, self->mFlashShape.mLife, self->mFlashShape.mColor);
        self->mFlashes[1] = NewBoltFlash(&at, self->mFlashShape.mSize, self->mFlashShape.mLife, self->mFlashShape.mColor);
        self->mSparks[0] = NewBoltSparks(&self->mAt, self->mSparkShape.mCount, 0x606825, self->mSparkShape.mReach * self->mLength,
                                         self->mSparkShape.mSize, self->mSparkShape.mLife, self->mSparkShape.mColor);
        self->mSparks[1] = NewBoltSparks(&at, self->mSparkShape.mCount, 0x606825, self->mSparkShape.mReach * self->mLength,
                                         self->mSparkShape.mSize, self->mSparkShape.mLife, self->mSparkShape.mColor);
        self->mTime = 0.0f;
        self->mPhase = kSceneBoltShows;
        break;
    }
    case kSceneBoltShows:
        /* they end by themselves */
        self->mTime += 5.0f * lbl_7F47E5D0;
        if (self->mBoltShape.mWait + self->mBoltShape.mLife < self->mTime) {
            self->mBolt = NULL;
        }
        if (self->mFlashShape.mLife < self->mTime) {
            self->mFlashes[0] = NULL;
            self->mFlashes[1] = NULL;
        }
        if (self->mSparkShape.mLife < self->mTime) {
            self->mSparks[0] = NULL;
            self->mSparks[1] = NULL;
        }
        if (self->mBolt == NULL && self->mFlashes[0] == NULL && self->mSparks[0] == NULL) {
            self->mPhase = kSceneBoltRests;
        }
        break;
    }
}

static void SceneBoltEnd(SceneBolt* self) {
    SceneBoltStop(self);
}

static s32 SceneBoltMessage(SceneBolt* self, s32 message, void* value) {
    s32* values = value;

    switch (message) {
    case kSceneBoltStrike:
        self->mPhase = kSceneBoltStrikes;
        break;
    case kSceneBoltStop:
        SceneBoltStop(self);
        self->mPhase = kSceneBoltRests;
        break;
    case kSceneBoltShape:
        self->mBoltShape.mCount = values[1];
        self->mBoltShape.mBend = values[2] / self->mLength;
        self->mBoltShape.mWidth = values[3];
        self->mBoltShape.mLife = values[4];
        self->mBoltShape.mColor = values[5] | values[6] << 8 | values[7] << 16 | values[8] << 24;
        break;
    case kSceneBoltFlash:
        self->mFlashShape.mSize = values[1];
        self->mFlashShape.mLife = values[2];
        self->mFlashShape.mColor = values[3] | values[4] << 8 | values[5] << 16 | values[6] << 24;
        break;
    case kSceneBoltSparks:
        self->mSparkShape.mCount = values[1];
        self->mSparkShape.mReach = values[2] / self->mLength;
        self->mSparkShape.mSize = values[3];
        self->mSparkShape.mLife = values[4];
        self->mSparkShape.mColor = values[5] | values[6] << 8 | values[7] << 16 | values[8] << 24;
        break;
    case kSceneBoltPlace:
        self->mAt = *(const Matrix*)value;
        break;
    default:
        return ActorDefaultMessage(self, message, (s32)value);
    }
    return 0;
}

static const BoltShape kBoltShape = {20, 0.2f, 10.0f, 30.0f, 160.0f, 0xFFFFC080};
static const FlashShape kFlashShape = {500.0f, 120.0f, 0xFFFFC080};
static const SparkShape kSparkShape = {24, 0.3f, 30.0f, 120.0f, 0xFFFFC080};

static s32 SceneBoltInit(SceneBolt* self, const Matrix* at, const Vec4* offset) {
    self->mAt = *at;
    self->mOffset = *offset;
    self->mOffset.w = 1.0f;
    self->mLength = VecSize(offset);
    self->mPhase = kSceneBoltRests;
    self->mBoltShape = kBoltShape;
    self->mFlashShape = kFlashShape;
    self->mSparkShape = kSparkShape;
    return 0;
}

void* NewSceneBolt(const Matrix* at, const Vec4* offset) {
    SceneBolt* self = ActorNew(6, kActorNoLowMemory, sizeof(SceneBolt), 0);

    if (self != NULL) {
        ActorSetFuncs(self, (ActorFunc)SceneBoltUpdate, (ActorFunc)SceneBoltEnd);
        self->mActor.mFlags |= 0x80;
        self->mActor.mSibling = NULL;
        self->mActor.mOwner = NULL;
        self->mActor.mChild = NULL;
        self->mActor.mMessage = ActorDefaultMessage;
        if (SceneBoltInit(self, at, offset) < 0) {
            ActorEnd(self);
            return NULL;
        }
        ActorSetMessage(self, (ActorMessageFunc)SceneBoltMessage);
    }
    return self;
}
