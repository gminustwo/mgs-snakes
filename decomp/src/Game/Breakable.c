#include "Engine/Actor.h"
#include "Engine/Channel.h"
#include "Engine/ObjectDraw.h"
#include "Engine/Script.h"
#include "Game/ArcBurst.h"
#include "Game/Body.h"
#include "Game/HitEffects.h"
#include "Game/SoundPlace.h"
#include "Game/SparkDots.h"
#include "Game/Target.h"
#include "Game/WallSmoke.h"
#include "Engine/Matrix.h"
#include "Runtime/String.h"
#include "Sdk/MTX.h"

/* A thing that can be shot to pieces: it has a model for whole, damaged and broken, and throws splinters when it changes and now and
 * then for a while after. It runs a script when it is damaged and another when it breaks. */

enum { kWhole, kBroken, kDamaged };

typedef struct SplinterShape {
    Angles mSpread;                 /* 0x0 */
    Vec4 x08_;
} SplinterShape;

typedef struct Breakable {
    struct Actor* mNext;            /* 0x000  an Actor's first fields */
    u8 mActor[0x1C];
    u8 x020_[0x10];
    Body* mShown;                   /* 0x030  one of the three */
    Body mWhole;                    /* 0x034 */
    Body mDamaged;                  /* 0x060 */
    Body mBroken;                   /* 0x08C */
    u8 x0b8_[0x80];
    Vec4 mCorners[4];               /* 0x138  of where splinters come from */
    Matrix x178_;                   /* 0x178  the middle of the corners */
    s16 x1b8_, x1ba_;
    s32 x1bc_, x1c0_;
    u8 x1c4_[0xC];
    Target mTarget;                 /* 0x1D0 */
    TargetDamage mDamage;           /* 0x290 */
    Vec4 x2b0_;                     /* 0x2B0  a rotation, never set here */
    Angles mSplinterRotation;       /* 0x2C0 */
    SplinterShape mSplinters;       /* 0x2C8 */
    Vec4 mSize;                     /* 0x2E0 */
    s32 mWholeName;                 /* 0x2F0 */
    s32 mDamagedName;               /* 0x2F4  0: it has none */
    s32 mBrokenName;                /* 0x2F8 */
    s32 mTime1;                     /* 0x2FC  splinters fall until these are 0, */
    s32 mNext1;                     /* 0x300  the next ones at this time */
    s32 mTime2;                     /* 0x304 */
    s32 mNext2;                     /* 0x308 */
    s32 x30c_;
    s32 mState;                     /* 0x310  kWhole.. */
    s32 x314_;
    s32 x318_;
    s32 mBrokenScript;              /* 0x31C */
    s32 mDamagedScript;             /* 0x320 */
    s32 x324_;
    s32 mLife;                      /* 0x328 */
    s32 x32c_;
    s32 mWait;                      /* 0x330  frames until a hit makes smoke again (a guess) */
    s32 x334_[3];
} Breakable;
CHECK_OFFSETOF(Breakable, mTarget, 0x1D0);
CHECK_OFFSETOF(Breakable, mSize, 0x2E0);
CHECK_SIZEOF(Breakable, 0x340);

#define PI 3.1415927f
#define HIDE(body) ((body).mObject->mFlags |= 0x3000)
#define SHOW(body) ((body).mObject->mFlags &= ~0x3000)
#define MIN(a, b) ((a) <= (b) ? (a) : (b))
#define RADIANS(angle) (PI * (360.0f * ((f32)(angle) / 4096.0f)) / 180.0f)


#ifdef __MWERKS__
#define abs __abs            /* the compiler's own */
#else
#define abs __builtin_abs
#endif

static s32 sSplinterLife = 150;
static f32 sSplinterScale = 1.1f;
static s32 sSplinterSpeed = 50;
static Vec4 sSplinterColor = {255.0f, 128.0f, 0.0f, 128.0f};
Vec sRotation;

/* Splinters from a random place between the corners. */
static void BreakableBurst(Breakable* self) {
    Matrix matrix;
    Vec size;

    PSMTX44Identity(&matrix);
    ((f32*)&sRotation)[0] = RADIANS(self->mSplinterRotation.x);
    ((f32*)&sRotation)[1] = RADIANS(self->mSplinterRotation.y);
    ((f32*)&sRotation)[2] = RADIANS(self->mSplinterRotation.z);
    MatrixTurnZ(&matrix, &matrix, sRotation.z);
    MatrixTurnY(&matrix, &matrix, sRotation.y);
    MatrixTurnX(&matrix, &matrix, sRotation.x);
    size.x = self->mCorners[3].x - self->mCorners[0].x;
    size.y = self->mCorners[3].y - self->mCorners[0].y;
    size.z = self->mCorners[3].z - self->mCorners[0].z;
    size.x = abs((s32)size.x);
    size.y = abs((s32)size.y);
    size.z = abs((s32)size.z);
    if ((s32)size.x == 0) {
        size.x = 1.0f;
    }
    if ((s32)size.y == 0) {
        size.y = 1.0f;
    }
    if ((s32)size.z == 0) {
        size.z = 1.0f;
    }
    size.x = rand() % (s32)size.x;
    size.y = rand() % (s32)size.y;
    size.z = rand() % (s32)size.z;
    matrix.mRow[3].x = size.x + MIN(self->mCorners[0].x, self->mCorners[1].x);
    matrix.mRow[3].y = size.y + MIN(self->mCorners[0].y, self->mCorners[1].y);
    matrix.mRow[3].z = size.z + MIN(self->mCorners[0].z, self->mCorners[1].z);
    rand();
    rand();
    rand();
    SoundPlayAt(0x87A, &matrix.mRow[3], 1);
    NewSparkDots(32, &matrix, &self->mSplinters.mSpread, &sSplinterColor, sSplinterLife, sSplinterScale, sSplinterSpeed);
}

static void BreakableShow(Breakable* self, Body* body) {
    HIDE(*self->mShown);
    self->mShown = body;
    SHOW(*self->mShown);
}

static void BreakableStartTimers(Breakable* self) {
    self->mTime1 = 240;
    self->mTime2 = 240;
    self->mNext1 = 240 - rand() % 60;
    self->mNext2 = 240 - rand() % 60;
}

static void BreakableHit(Target* attack, Target* target, void* data) {
    Breakable* self = data;
    Vec4 points[4];
    Matrix matrix;
    Vec4 direction;
    Vec4 way;

    if ((target->mHit & 1) == 0) {
        return;
    }
    if ((attack->mKind & 0x0000400000000000ULL) != 0 || (attack->mKind & 0x800) != 0) {
        return;
    }
    if ((attack->mKind & 0x000800000004801EULL) != 0) {
        PSVECSubtract(&gChannels[kChannelMain].mCamera.mRow[3], &target->x80_, &direction);
        direction.y += 10000.0f;
        VecNormalize(&direction, &direction);
        PSVECSubtract(&target->x80_, &attack->mPosition, &way);
        if (PSVECSquareMag(&way) != 0.0f) {
            fn_7F22F07C(&matrix, &way, &target->x80_);
            HitEffect(self->x32c_, &matrix, &direction);
        }
    }
    if (target->mDamage->mLife > 0) {
        SoundPlayAt(0x879, &target->mPosition, 1);
        points[0] = target->mPosition;
        if (self->mWait == 0) {
            NewArcBurst(points, points, 3);
        }
        self->mWait = 20;
        TargetHurt(attack, target);
        TargetForget(target);
        if (target->mDamage->mLife <= 0) {
            BreakableShow(self, &self->mBroken);
            BreakableBurst(self);
            BreakableStartTimers(self);
            WallSmokeAt(&target->mPosition);
            self->mState = kBroken;
            if (self->mBrokenScript != 0) {
                ScriptCall(self->mBrokenScript, NULL);
            }
        } else if (self->mDamagedName != 0 && target->mDamage->mLife < self->mLife && self->mState == kWhole) {
            BreakableShow(self, &self->mDamaged);
            BreakableBurst(self);
            BreakableStartTimers(self);
            self->mState = kDamaged;
            if (self->mDamagedScript != 0) {
                ScriptCall(self->mDamagedScript, NULL);
            }
        }
    }
}

static void BreakableUpdate(Breakable* self) {
    Matrix matrix;

    PSMTX44Copy(&kIdentity, &matrix);
    self->x314_ = 0;
    TargetSetMatrix(&self->mTarget, &self->mShown->mObject->mMatrix, gCurrentMap);
    if (self->mTime1 == self->mNext1 && self->mTime1 != 0) {
        BreakableBurst(self);
        self->mNext1 = self->mTime1 - (rand() % 60 + 1);
    }
    if (self->mTime1 > 0) {
        self->mTime1--;
    }
    if (self->mTime2 == self->mNext2 && self->mTime2 != 0) {
        BreakableBurst(self);
        self->mNext2 = self->mTime2 - (rand() % 60 + 1);
    }
    if (self->mTime2 > 0) {
        self->mTime2--;
    }
    if (self->mWait != 0) {
        self->mWait--;
    }
}

static void BreakableEnd(Breakable* self) {
    fn_7F042AAC(&self->mWhole);
    fn_7F042AAC(&self->mDamaged);
    fn_7F042AAC(&self->mBroken);
}

static void BreakableMakeTarget(Breakable* self, s32 map) {
    Vec4 end, middle;

    end.x = self->mShown->mObject->mModel->mMax.x;
    end.y = self->mShown->mObject->mModel->mMax.y;
    end.z = self->mShown->mObject->mModel->mMax.z;
    end.w = 1.0f;
    self->mSize.x = self->mShown->mObject->mModel->mMin.x;
    self->mSize.y = self->mShown->mObject->mModel->mMin.y;
    self->mSize.z = self->mShown->mObject->mModel->mMin.z;
    self->mSize.w = 1.0f;
    middle.x = self->mShown->mObject->mModel->mMin.x;
    middle.y = self->mShown->mObject->mModel->mMin.y;
    middle.z = self->mShown->mObject->mModel->mMin.z;
    middle.w = 1.0f;
    end.w = middle.w = 0.0f;
    PSVEC4Subtract(&end, &self->mSize, &self->mSize);
    PSVEC4Scale(&self->mSize, &self->mSize, 0.5f);
    PSVEC4Add(&middle, &end, &middle);
    PSVEC4Scale(&middle, &middle, 0.5f);
    TargetInit(&self->mTarget, 0x4011, map, 3, &self->mSize, &middle);
    TargetSetDamage(&self->mTarget, &self->mDamage, 1, self->mLife, 0, 0, &lbl_7F493220);
    TargetAdd(&self->mTarget);
    TargetSetFunc(&self->mTarget, BreakableHit, self);
}

static void MatrixTurn(Matrix* to, const Matrix* from, const Angles* by);

static s32 BreakableInit(Breakable* self, s32 name, s32 map) {
    Matrix matrix;
    Vec4 position;
    s32 values[4];
    Vec4 radians;
    Vec4 middle;
    Angles angles;

    self->mSplinterRotation = gNoAngles;
    values[3] = 1;
    if (ScriptFind('p') != NULL) {
        ScriptNextVector(values);
        IntsToVec4(values, &position);
    }
    if (ScriptFind('d') != NULL) {
        ScriptInts(ScriptMore(), values);
        angles.x = values[0];
        angles.y = values[1];
        angles.z = values[2];
    }
    if (ScriptFind('m') == NULL) {
        return -1;
    }
    self->mWholeName = ScriptNextNumber();
    self->mBrokenName = ScriptNextNumber();
    self->mDamagedName = ScriptMore() != NULL ? ScriptNextNumber() : 0;
    if (ScriptFind('s') != NULL) {
        ScriptNextVector(values);
        self->mSplinterRotation.x = values[0];
        self->mSplinterRotation.y = values[1];
        self->mSplinterRotation.z = values[2];
    }
    self->mBrokenScript = ScriptNumber('E', 0);
    self->mDamagedScript = ScriptNumber('h', 0);
    self->mState = ScriptNumber('b', 0);
    self->x324_ = ScriptNumber('g', 0);
    self->mLife = ScriptNumber('l', 15);
    self->x32c_ = ScriptNumber('N', 0);
    if (ScriptFind('C') != NULL) {
        ScriptNextVector(values);
        IntsToVec4(values, &self->mCorners[0]);
        ScriptNextVector(values);
        IntsToVec4(values, &self->mCorners[1]);
        ScriptNextVector(values);
        IntsToVec4(values, &self->mCorners[2]);
        ScriptNextVector(values);
        IntsToVec4(values, &self->mCorners[3]);
    }
    fn_7F04272C(&self->mWhole, self->mWholeName, 2);
    fn_7F04272C(&self->mBroken, self->mBrokenName, 2);
    if (self->mDamagedName != 0) {
        fn_7F04272C(&self->mDamaged, self->mDamagedName, 2);
    }
    switch (self->mState) {
    case kWhole:
        self->mShown = &self->mWhole;
        HIDE(self->mBroken);
        if (self->mDamaged.mObject != NULL) {
            HIDE(self->mDamaged);
        }
        break;
    case kDamaged:
        self->mShown = &self->mDamaged;
        HIDE(self->mBroken);
        HIDE(self->mWhole);
        self->mLife /= 2;
        break;
    case kBroken:
        self->mShown = &self->mBroken;
        HIDE(self->mWhole);
        self->mLife = 0;
        if (self->mDamaged.mObject != NULL) {
            HIDE(self->mDamaged);
        }
        break;
    }
    self->mWhole.mObject->mMatrix = kIdentity;
    self->mBroken.mObject->mMatrix = kIdentity;
    if (self->mDamaged.mObject != NULL) {
        self->mDamaged.mObject->mMatrix = kIdentity;
    }
    MatrixTurn(&self->mWhole.mObject->mMatrix, &self->mWhole.mObject->mMatrix, &angles);
    self->mWhole.mObject->mMatrix.mRow[3] = position;
    MatrixTurn(&self->mBroken.mObject->mMatrix, &self->mBroken.mObject->mMatrix, &angles);
    self->mBroken.mObject->mMatrix.mRow[3] = position;
    if (self->mDamaged.mObject != NULL) {
        MatrixTurn(&self->mDamaged.mObject->mMatrix, &self->mDamaged.mObject->mMatrix, &angles);
        self->mDamaged.mObject->mMatrix.mRow[3] = position;
    }
    BreakableMakeTarget(self, map);
    self->x30c_ = 0;
    self->x314_ = 0;
    self->x318_ = position.y;
    self->mSplinters.mSpread.x = 512;
    self->mSplinters.mSpread.y = 512;
    self->mSplinters.mSpread.z = 0;
    self->mSplinters.x08_.x = 255.0f;
    self->mSplinters.x08_.y = 128.0f;
    self->mSplinters.x08_.z = 128.0f;
    self->mSplinters.x08_.w = 50.0f;
    matrix = kIdentity;
    self->x1b8_ = 0;
    self->x1ba_ = 0;
    self->x1bc_ = 48;
    self->x1c0_ = 5;
    ((f32*)&radians)[0] = PI * self->x2b0_.x / 2048.0f;
    ((f32*)&radians)[1] = PI * self->x2b0_.y / 2048.0f;
    ((f32*)&radians)[2] = PI * self->x2b0_.z / 2048.0f;
    middle = self->mCorners[0];
    PSVEC4Add(&middle, &self->mCorners[1], &middle);
    PSVEC4Add(&middle, &self->mCorners[2], &middle);
    PSVEC4Add(&middle, &self->mCorners[3], &middle);
    PSVEC4Scale(&middle, &middle, 0.25f);
    MatrixTurnZ(&matrix, &matrix, radians.z);
    MatrixTurnY(&matrix, &matrix, radians.y);
    MatrixTurnX(&matrix, &matrix, radians.x);
    fn_7F114B40(&matrix, &matrix, &middle);
    PSMTX44Copy(&matrix, &self->x178_);
    self->x1b8_ = 256;
    self->mTime1 = 0;
    self->mNext1 = 0;
    self->mTime2 = 0;
    self->mNext2 = 0;
    self->mWait = 0;
    return 0;
}

/* 4096 a turn, as radians from -PI to PI. */
#define TURN(turn) (angle = PI * ((turn) & 0xFFF) / 2048.0f, angle > PI ? angle - 2.0f * PI : angle)

static void MatrixTurn(Matrix* to, const Matrix* from, const Angles* by) {
    f32 angle;

    MatrixTurnZ(from, to, TURN(by->z));
    MatrixTurnX(to, to, TURN(by->x));
    MatrixTurnY(to, to, TURN(by->y));
}

void* NewBreakable(s32 name, s32 map) {
    Breakable* self = ActorNew(6, 0x2000, sizeof(Breakable), 0);

    if (self != NULL) {
        ActorSetFuncs(self, (ActorFunc)BreakableUpdate, (ActorFunc)BreakableEnd);
        if (BreakableInit(self, name, map) < 0) {
            ActorEnd(self);
            return NULL;
        }
    }
    return self;
}
