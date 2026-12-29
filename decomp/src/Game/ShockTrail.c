#include "Engine/Actor.h"
#include "Engine/Matrix.h"
#include "Engine/ObjectDraw.h"
#include "Engine/System.h"
#include "Game/PairEffects.h"
#include "Game/PairMath.h"
#include "Game/PairSine.h"

/* A cutscene's row of blasts: from one place to another, with dust, a ring of puffs and spirals (Game/DustBlast.c, Game/RingPuffs.c and
   Game/SpiralPuffs.c) every so often. */

#ifndef __MWERKS__
#define fmaf __builtin_fmaf
#endif

#define PI PAIR_PI

/* what one of the three effects of a blast is made with */
typedef struct BlastPart {
    s32 mLife;                      /* 0x00 */
    f32 mSize;                      /* 0x04 */
    f32 mHeight;                    /* 0x08  the spirals have none */
    u32 mColor;                     /* 0x0C */
} BlastPart;
CHECK_SIZEOF(BlastPart, 0x10);

typedef struct ShockTrail {
    Actor mActor;                   /* 0x00 */
    Matrix mAt;                     /* 0x30  where it starts */
    Vec4 mGoal;                     /* 0x70 */
    Vec4 mOffset;                   /* 0x80  of the goal, from the matrix that it was given */
    f32 mLife;                      /* 0x90 */
    f32 mTime;                      /* 0x94 */
    f32 mStep;                      /* 0x98  the time between two blasts */
    s32 mIsRunning;                 /* 0x9C */
    BlastPart mDust;                /* 0xA0 */
    BlastPart mRing;                /* 0xB0 */
    BlastPart mSpirals;             /* 0xC0 */
} ShockTrail;
CHECK_SIZEOF(ShockTrail, 0xD0);

/* the messages */
enum {
    kTrailDust,                     /* life, size, height, red, green, blue, alpha */
    kTrailRing,                     /* the same */
    kTrailSpirals,                  /* the same without a height */
    kTrailStart,
    kTrailStop,
    kTrailPlace = 0x8000            /* a matrix */
};

/* fn_7F115518 with the parameters changed over */
static void TurnX(register Matrix* to, const register Matrix* from, f32 angle) {
    f32 pair[4];
    register f32* turn = pair;              /* sine, cosine */

    PairSineAndCosine(turn, angle);
#ifdef __MWERKS__
    asm volatile {
        psq_l f2, 0(turn), 0, 0
        psq_l f4, 0(from), 1, 0
        ps_merge10 f3, f2, f2
        psq_l f0, 4(from), 0, 0
        ps_neg f2, f2
        psq_st f4, 0(to), 1, 0
        psq_l f4, 12(from), 0, 0
        ps_muls0 f1, f3, f0
        ps_merge00 f2, f2, f3
        ps_madds1 f1, f2, f0, f1
        psq_l f0, 20(from), 0, 0
        psq_st f1, 4(to), 0, 0
        ps_muls0 f1, f3, f0
        psq_st f4, 12(to), 0, 0
        ps_madds1 f1, f2, f0, f1
        psq_l f0, 36(from), 0, 0
        psq_l f4, 28(from), 0, 0
        psq_st f1, 20(to), 0, 0
        ps_muls0 f1, f3, f0
        psq_st f4, 28(to), 0, 0
        psq_l f4, 44(from), 0, 0
        ps_madds1 f1, f2, f0, f1
        psq_l f0, 52(from), 0, 0
        psq_st f4, 44(to), 0, 0
        psq_l f4, 60(from), 1, 0
        psq_st f1, 36(to), 0, 0
        ps_muls0 f1, f3, f0
        psq_st f4, 60(to), 1, 0
        ps_madds1 f1, f2, f0, f1
        psq_st f1, 52(to), 0, 0
    }
#else
    {
        s32 i;

        for (i = 0; i < 4; i++) {
            const Vec4* row = &from->mRow[i];
            f32 y = row->y, z = row->z;

            to->mRow[i].x = row->x;
            to->mRow[i].w = row->w;
            to->mRow[i].y = fmaf(-turn[0], z, turn[1] * y);
            to->mRow[i].z = fmaf(turn[1], z, turn[0] * y);
        }
    }
#endif
}

static void ShockTrailUpdate(ShockTrail* self) {
    if (self->mIsRunning) {
        f32 before = self->mTime;

        self->mTime += 5.0f * lbl_7F47E5D0;
        if (self->mLife < self->mTime) {
            self->mIsRunning = 0;
        } else if ((s32)(before / self->mStep) < (s32)(self->mTime / self->mStep)) {
            Matrix at = self->mAt;
            Vec4* place = &at.mRow[3];

            PairSubtract(place, &self->mGoal, &self->mAt.mRow[3]);
            PairScale(place, place, self->mTime / self->mLife);
            PairAdd(place, &self->mAt.mRow[3], place);
            NewDustBlast(&at, self->mDust.mLife, self->mDust.mSize, self->mDust.mHeight, self->mDust.mColor);
            NewRingPuffs(&at, self->mRing.mLife, self->mRing.mSize, self->mRing.mHeight, self->mRing.mColor);
            NewSpiralPuffs(&at, self->mSpirals.mLife, self->mSpirals.mSize, self->mSpirals.mColor);
        }
    }
}

static void ShockTrailEnd(ShockTrail* self) {
}

static s32 ShockTrailMessage(ShockTrail* self, s32 message, void* value) {
    s32* values = value;

    switch (message) {
    case kTrailDust:
        self->mDust.mLife = values[1];
        self->mDust.mSize = values[2];
        self->mDust.mHeight = values[3];
        self->mDust.mColor = values[4] | values[5] << 8 | values[6] << 16 | values[7] << 24;
        break;
    case kTrailRing:
        self->mRing.mLife = values[1];
        self->mRing.mSize = values[2];
        self->mRing.mHeight = values[3];
        self->mRing.mColor = values[4] | values[5] << 8 | values[6] << 16 | values[7] << 24;
        break;
    case kTrailSpirals:
        self->mSpirals.mLife = values[1];
        self->mSpirals.mSize = values[2];
        self->mSpirals.mColor = values[3] | values[4] << 8 | values[5] << 16 | values[6] << 24;
        break;
    case kTrailStart:
        if (self->mIsRunning != 1) {
            self->mTime = 0.0f;
            self->mIsRunning = 1;
        }
        break;
    case kTrailStop:
        self->mIsRunning = 0;
        break;
    case kTrailPlace: {
        Matrix turned;

        PairApply(&self->mGoal, value, &self->mOffset);
        TurnX(&turned, &kIdentity, PI / 2.0f);
        PSMTX44Concat(&turned, value, &self->mAt);
        break;
    }
    default:
        return ActorDefaultMessage(self, message, (s32)value);
    }
    return 0;
}

static const BlastPart kParts[3] = {
    {60, 60.0f, 360.0f, 0x40FFC0FF},
    {80, 50.0f, 100.0f, 0x40000000},
    {120, 200.0f, 0.0f, 0x18181818}
};

static s32 ShockTrailInit(ShockTrail* self, const Matrix* at, const Vec4* offset) {
    Matrix turned;

    TurnX(&turned, &kIdentity, PI / 2.0f);
    PSMTX44Concat(&turned, at, &self->mAt);
    self->mOffset = *offset;
    self->mOffset.w = 1.0f;
    PairApply(&self->mGoal, at, offset);
    self->mTime = 0.0f;
    self->mIsRunning = 0;
    self->mDust = kParts[0];
    self->mRing = kParts[1];
    self->mSpirals = kParts[2];
    return 0;
}

void* NewShockTrail(const Matrix* at, const Vec4* offset, f32 life, f32 step) {
    ShockTrail* self = ActorNew(6, kActorNoLowMemory, sizeof(ShockTrail), 0);

    if (self != NULL) {
        ActorSetFuncs(self, (ActorFunc)ShockTrailUpdate, (ActorFunc)ShockTrailEnd);
        self->mActor.mFlags |= 0x80;
        self->mActor.mSibling = NULL;
        self->mActor.mOwner = NULL;
        self->mActor.mChild = NULL;
        self->mActor.mMessage = ActorDefaultMessage;
        self->mLife = life;
        self->mStep = step;
        if (ShockTrailInit(self, at, offset) < 0) {
            ActorEnd(self);
            return NULL;
        }
        ActorSetMessage(self, (ActorMessageFunc)ShockTrailMessage);
    }
    return self;
}
