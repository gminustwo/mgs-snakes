#include "Engine/Actor.h"
#include "Engine/GameState.h"
#include "Engine/Light.h"
#include "Engine/Matrix.h"
#include "Engine/Memory.h"
#include "Engine/Object.h"
#include "Engine/ObjectDraw.h"
#include "Engine/Channel.h"
#include "Engine/Prim.h"
#include "Engine/Resource.h"
#include "Engine/Script.h"
#include "Engine/Texture.h"
#include "Engine/Transform.h"
#include "Engine/Vector.h"
#include "Game/Camera.h"
#include "Game/Control.h"
#include "Game/Effects.h"
#include "Game/EffectTools.h"
#include "Game/MerylAlly.h"
#include "Game/MeshMorph.h"
#include "Game/PuffJet.h"
#include "Game/SoundPlace.h"
#include "Game/StageReset.h"
#include "Game/Target.h"
#include "Runtime/Math.h"
#include "Sdk/MTX.h"

/* A fire extinguisher that bursts when it is shot: its hose flails about (a mesh that goes from one shape to another), and what comes out
 * of it fills a box around it. The smoke makes laser beams visible (Game/Beam.c). */

#define MIN(a, b) ((a) < (b) ? (a) : (b))
#define MAX(a, b) ((a) > (b) ? (a) : (b))

enum {
    kPuffRows = 8, kInRow = 16, kPuffs = kPuffRows * kInRow,
    kNotShown = 0x3000,
    kTip = 68, kBeforeTip = 27                                  /* vertices of the hose */
};

enum { kWhole = 0, kBursts = 1, kSprays = 2, kEnds = 3, kEmpty = 4 };          /* mState */

typedef struct HitBox {
    Target mTarget;                 /* 0x00 */
    TargetDamage mDamage;           /* 0xC0 */
} HitBox;

typedef struct Extinguisher {
    Actor mActor;                   /* 0x000 */
    s32 mName;                      /* 0x030 */
    s32 mMaps;                      /* 0x034 */
    Vec4 mPlace;                    /* 0x038  option p */
    s32 x48_;                       /* 0x048  option d */
    Vec4 mMin;                      /* 0x04C  the puffs stay in this box, option b */
    Vec4 mMax;                      /* 0x05C */
    f32 mAlpha;                     /* 0x06C  of the youngest puff */
    s32 mNext;                      /* 0x070  the puff that starts next */
    Prim* mPrim;                    /* 0x074 */
    Vec4 mSpeeds[kPuffs];           /* 0x078  of the puffs, w: their size */
    u8 x878_[4];
    s32 mFrames;                    /* 0x87C  from the last shape to this one */
    f32 mTipSpeed;                  /* 0x880 */
    f32 mTipSpeedNow;               /* 0x884  follows it slowly */
    MorphFile* mShapes;            /* 0x888 */
    Vec4 mTipFrom, mTipTo;          /* 0x88C  the end of the hose in the last shape and in this one */
    Vec4 mBaseFrom, mBaseTo;        /* 0x8AC  a little before it */
    Vec4 mNormalFrom, mNormalTo;    /* 0x8CC */
    s32 mTime;                      /* 0x8EC */
    s32 mIsUp;                      /* 0x8F0  which way mStep goes */
    s32 mState;                     /* 0x8F4 */
    s32 mShape;                     /* 0x8F8 */
    s32 mStep;                      /* 0x8FC  2 to 9 */
    s32 mShapeCount;                /* 0x900 */
    Object* mObject;                /* 0x904 */
    Lighting mLight;                /* 0x908 */
    MeshMorph* mMorph;              /* 0x988 */
    Object* mNozzle;                /* 0x98C */
    Matrix mNozzlePlace;            /* 0x990 */
    Lighting mNozzleLight;          /* 0x9D0 */
    HitBox mBody;                   /* 0xA50 */
    HitBox mSmall;                  /* 0xB30  a smaller box for other weapons */
    HitBox mCloud;                  /* 0xC10  an attack: whoever is in the spray */
    s32 mChanges;                   /* 0xCF0  shapes since the last sound */
    s32 xcf4_;                      /* 0xCF4 */
    s32 mShowsBeams;                /* 0xCF8  option i */
    s32 mCall;                      /* 0xCFC  option e: called when it bursts, or -1 */
    s32 mCloudTime;                 /* 0xD00  option a: so many frames the cloud is an attack */
    s32 mCloudSide;                 /* 0xD04  option s */
    u8 xd08_[8];
} Extinguisher;
CHECK_OFFSETOF(Extinguisher, mBody, 0xA50);
CHECK_SIZEOF(Extinguisher, 0xD10);


static void ExtinguisherMakeCloud(Extinguisher* self) {
    Vec4 size, middle;
    Vec low, high;

    low.x = self->mPlace.x - 5000.0f;
    low.y = self->mPlace.y - 5000.0f;
    low.z = self->mPlace.z - 5000.0f;
    high.x = self->mPlace.x + 5000.0f;
    high.y = self->mPlace.y + 5000.0f;
    high.z = self->mPlace.z + 5000.0f;
    low.x = MAX(low.x, self->mMin.x);
    high.x = MIN(high.x, self->mMax.x);
    low.y = MAX(low.y, self->mMin.y);
    high.y = MIN(high.y, self->mMax.y);
    low.z = MAX(low.z, self->mMin.z);
    high.z = MIN(high.z, self->mMax.z);
    size.x = 0.5f * (high.x - low.x);
    size.y = 0.5f * (high.y - low.y);
    size.z = 0.5f * (high.z - low.z);
    middle.x = low.x + size.x;
    middle.y = low.y + size.y;
    middle.z = low.z + size.z;
    TargetInit(&self->mCloud.mTarget, kTargetAttacks, self->mMaps, self->mCloudSide, &size, &lbl_7F493220);
    TargetSetKind(&self->mCloud.mTarget, 0x0080100000000000ULL);
    TargetSetPlace(&self->mCloud.mTarget, &middle, self->mMaps);
    TargetSetDamage(&self->mCloud.mTarget, &self->mCloud.mDamage, 0, 0xFF, 0, 0, &lbl_7F493220);
}

static void ExtinguisherEnd(Extinguisher* self) {
    if (self->mMorph != NULL) {
        MeshMorphFree(self->mMorph);
    }
    if (self->mObject != NULL) {
        ObjectHide(self->mObject);
        ObjectFree(self->mObject);
    }
    if (self->mNozzle != NULL) {
        ObjectHide(self->mNozzle);
        ObjectFree(self->mNozzle);
    }
    TargetForget(&self->mBody.mTarget);
    TargetEnd(&self->mBody.mTarget);
    TargetForget(&self->mSmall.mTarget);
    TargetEnd(&self->mSmall.mTarget);
    TargetForget(&self->mCloud.mTarget);
    TargetEnd(&self->mCloud.mTarget);
    self->mPrim = fn_7F1C6BB4(self->mPrim);
}

static void ExtinguisherMakeSprites(Extinguisher* self, Prim* prim, Texture* texture) {
    PrimSprite* sprite0;
    PrimSprite* sprite1;
    s32 row, i;

    PrimSetTexture(prim, texture);
    prim->mAlpha = 0x44;
    sprite0 = prim->mVertices[0];
    sprite1 = prim->mVertices[1];
    for (row = 0; row < kPuffRows; row++) {
        for (i = 0; i < kInRow; i++) {
            sprite0->u0 = sprite1->u0 = 0;
            sprite0->v0 = sprite1->v0 = 0;
            sprite0->u1 = sprite1->u1 = 0x1000;
            sprite0->v1 = sprite1->v1 = 0x1000;
            sprite0->mWidth = sprite1->mWidth = 0;
            sprite0->mHeight = sprite1->mHeight = 0;
            sprite0->r = sprite1->r = 255;
            sprite0->g = sprite1->g = 255;
            sprite0->b = sprite1->b = 255;
            sprite0->a = sprite1->a = 0;
            sprite0++;
            sprite1++;
        }
    }
    MemClear(prim->mPoints[0], kPuffs * sizeof(Vec4));
    MemClear(prim->mPoints[1], kPuffs * sizeof(Vec4));
}

/* A puff meets a side of the box: it comes back slower, and goes faster along it. */
static void PuffBounce(Vec4* speed, s32 axis) {
    f32 x, y, z, more, along, wild;

    x = speed->x > 0.0f ? speed->x : -speed->x;
    y = speed->y > 0.0f ? speed->y : -speed->y;
    z = speed->z > 0.0f ? speed->z : -speed->z;
    switch (axis) {
    case 0:
        speed->x *= -0.6f;
        more = 0.3f * x;
        speed->y += speed->y * (more + 0.1f * more * RandomBothWays()) / (y + z);
        speed->z += speed->z * (more + 0.1f * more * RandomBothWays()) / (y + z);
        break;
    case 1:
        speed->y *= -0.6f;
        more = 0.3f * y;
        speed->x += speed->x * (more + 0.1f * more * RandomBothWays()) / (x + z);
        speed->z += speed->z * (more + 0.1f * more * RandomBothWays()) / (x + z);
        break;
    case 2:
        speed->z *= -0.6f;
        more = 0.3f * z;
        speed->y += speed->y * (more + 0.1f * more * RandomBothWays()) / (y + x);
        speed->x += speed->x * (more + 0.1f * more * RandomBothWays()) / (y + x);
        break;
    }
}

/* The hose and the puffs move on. last: the shape it has to end in, or -1. Returns -1 when it is there. */
static s32 ExtinguisherSpray(Extinguisher* self, s32 last) {
    s32 buffer, other;
    s32 i;
    Vec4* speed;
    Vec4* to;
    Vec4* from;
    PrimSprite* sprite;
    Vec4 tip, base, way;
    Angles angles;
    f32 part, size;

    MeshMorphUpdate(self->mMorph);
    if (self->mMorph->mFrames == 0) {
        self->mChanges++;
        self->mMorph->mGoals[self->mShape] = 0.0f;
        if (((Random() >> 8) & 3) == 0) {
            self->mIsUp = 1 - self->mIsUp;
        }
        if (self->mIsUp) {
            self->mStep++;
        } else {
            self->mStep--;
        }
        if (self->mStep > 9) {
            self->mStep = 8;
            self->mIsUp = 0;
        } else if (self->mStep < 2) {
            self->mStep = 3;
            self->mIsUp = 1;
        }
        if (((Random() >> 8) & 3) == 0) {
            self->mShape = self->mStep + 8;
        } else {
            self->mShape = self->mStep;
        }
        if (last >= 0) {
            if (self->mShape == last) {
                self->mMorph->mFrames = 0;
            } else {
                self->mMorph->mFrames = 20;
            }
            self->mShape = last;
        } else {
            self->mMorph->mFrames = ((Random() >> 8) & 7) + 6;
        }
        self->mFrames = self->mMorph->mFrames;
        self->mMorph->mGoals[self->mShape] = 1.0f;
        self->mTipFrom = self->mTipTo;
        self->mTipTo = self->mShapes->mShapes[self->mShape].mShape.mPositions.mVertices[kTip];
        self->mBaseFrom = self->mBaseTo;
        self->mBaseTo = self->mShapes->mShapes[self->mShape].mShape.mPositions.mVertices[kBeforeTip];
        self->mNormalFrom = self->mNormalTo;
        self->mNormalTo = self->mShapes->mShapes[self->mShape].mShape.mNormals.mVertices[kTip];
        PSVEC4Subtract(&self->mTipFrom, &self->mTipTo, &tip);
        self->mTipSpeed = 3.0f * VecLength(&tip) / self->mFrames;
    }
    part = (f32)self->mMorph->mFrames / (f32)self->mFrames;
    tip.x = part * (self->mTipFrom.x - self->mTipTo.x) + self->mTipTo.x;
    tip.y = part * (self->mTipFrom.y - self->mTipTo.y) + self->mTipTo.y;
    tip.z = part * (self->mTipFrom.z - self->mTipTo.z) + self->mTipTo.z;
    tip.w = 1.0f;
    base.x = part * (self->mBaseFrom.x - self->mBaseTo.x) + self->mBaseTo.x;
    base.y = part * (self->mBaseFrom.y - self->mBaseTo.y) + self->mBaseTo.y;
    base.z = part * (self->mBaseFrom.z - self->mBaseTo.z) + self->mBaseTo.z;
    base.w = 1.0f;
    TransformSet(&self->mObject->mMatrix);
    TransformPoints(&tip, &tip, 1);
    TransformPoints(&base, &base, 1);
    LightsAt(&tip, &self->mNozzleLight, NULL);
    AnglesUpAlong(&tip, &base, &angles);
    TransformMake(&tip, &angles);
    TransformGet2(&self->mNozzlePlace);
    TransformToObject(self->mNozzle);
    way.x = 0.0f;
    way.y = 280.0f;
    way.z = 0.0f;
    TransformDirections(&way, &way, 1);
    PrimUseTexture(self->mPrim, self->mMaps);
    self->mPrim->mBuffer ^= 1;
    buffer = self->mPrim->mBuffer;
    other = 1 - buffer;
    speed = self->mSpeeds;
    to = self->mPrim->mPoints[buffer];
    from = self->mPrim->mPoints[other];
    sprite = self->mPrim->mVertices[buffer];
    for (i = 0; i < kPuffs; i++) {
        if (i < self->mNext) {
            sprite->a = self->mAlpha * (f32)(kPuffs - self->mNext + i) / 128.0f;
        } else {
            sprite->a = self->mAlpha * (f32)(i - self->mNext) / 128.0f;
        }
        speed->w = speed->w < 700.0f ? 1.03f * speed->w : 700.0f;
        sprite->mWidth = speed->w * cosf(to->w);
        sprite->mHeight = speed->w * sinf(to->w);
        speed->x *= 0.99f;
        speed->y *= 0.99f;
        speed->z *= 0.99f;
        speed->y += kGravity * 0.15f;
        size = 0.7f * speed->w;
        to->x = from->x + speed->x;
        to->y = from->y + speed->y;
        to->z = from->z + speed->z;
        if (to->x < self->mMin.x + size) {
            PuffBounce(speed, 0);
            speed->x = speed->x > 0.0f ? speed->x : -speed->x;
            to->x = speed->x + (self->mMin.x + size);
        } else if (to->x > self->mMax.x - size) {
            PuffBounce(speed, 0);
            speed->x = speed->x < 0.0f ? speed->x : -speed->x;
            to->x = speed->x + (self->mMax.x - size);
        }
        if (to->y < self->mMin.y + size) {
            PuffBounce(speed, 1);
            to->y = speed->y + (self->mMin.y + size);
        } else if (to->y > self->mMax.y - size) {
            PuffBounce(speed, 1);
            speed->y = speed->y < 0.0f ? speed->y : -speed->y;
            to->y = speed->y + (self->mMax.y - size);
        }
        if (to->z < self->mMin.z + size) {
            PuffBounce(speed, 2);
            speed->z = speed->y > 0.0f ? speed->z : -speed->z;          /* y: a slip of the original's, twice */
            to->z = speed->z + (self->mMin.z + size);
        } else if (to->z > self->mMax.z - size) {
            PuffBounce(speed, 2);
            speed->z = speed->y < 0.0f ? speed->z : -speed->z;
            to->z = speed->z + (self->mMax.z - size);
        }
        to++;
        from++;
        sprite++;
        speed++;
    }
    self->mNext++;
    if (self->mNext >= kPuffs) {
        self->mNext = 0;
    }
    to = &self->mPrim->mPoints[buffer][self->mNext];
    speed = &self->mSpeeds[self->mNext];
    from = &self->mPrim->mPoints[other][self->mNext];
    sprite = self->mPrim->mVertices[buffer];
    sprite += self->mNext;
    PSVEC4Add(&way, &tip, to);
    to->w = from->w = 6.2831872f * Random01();
    VecNormalize(&way, &way);
    PSVEC4Scale(&way, speed, 30.0f);
    self->mTipSpeedNow = 0.95f * self->mTipSpeedNow + 0.05f * self->mTipSpeed;
    speed->w = self->mTipSpeedNow + 0.5f * (self->mTipSpeedNow * Random01());
    sprite->mWidth = 0;
    sprite->mHeight = 0;
    if (self->mChanges >= 1 && last < 2) {
        self->mChanges = 0;
        SoundPlayAt(0x22A, to, 0);
    }
    if (BoxHolds(&gSnakePosition, &self->mMin, &self->mMax)) {
        gState->x12e_ = 120;
        fn_7F07AA5C(0, 0x8000000000000080ULL);
    }
    if (self->mMorph->mFrames == 1 && last >= 0 && self->mShape == last) {
        return -1;
    }
    return 0;
}

static void ExtinguisherUpdate(Extinguisher* self) {
    if (self->mState > kBursts && self->mCloudTime > 0) {
        TargetAdd(&self->mCloud.mTarget);
        self->mCloudTime--;
    }
    switch (self->mState) {
    case kWhole:
        self->mPrim->mHidden |= kNotShown;
        TransformSet(&self->mNozzlePlace);
        TransformToObject(self->mNozzle);
        break;
    case kBursts:
        SoundPlayAt(0x229, &self->mPlace, 0);
        self->mState = kSprays;
        self->mTime = 240;
        self->mAlpha = 32.0f;
        TargetAdd(&self->mCloud.mTarget);
        if (self->mCall > 0) {
            ScriptCall(self->mCall, NULL);
        }
        TargetForget(&self->mBody.mTarget);
        TargetEnd(&self->mBody.mTarget);
        TargetForget(&self->mSmall.mTarget);
        TargetEnd(&self->mSmall.mTarget);
        /* and on */
    case kSprays:
        self->mPrim->mHidden &= ~kNotShown;
        ExtinguisherSpray(self, -1);
        if (self->mTime-- < 0) {
            self->mState = kEnds;
        }
        break;
    case kEnds:
        self->mPrim->mHidden &= ~kNotShown;
        self->mAlpha -= 0.5f;
        if (self->mAlpha <= 0.0f) {
            self->mAlpha = 0.0f;
            if (ExtinguisherSpray(self, 1) == -1) {
                self->mState = kEmpty;
            }
        } else {
            ExtinguisherSpray(self, -1);
        }
        break;
    case kEmpty:
        self->mPrim->mHidden |= kNotShown;
        TransformSet(&self->mNozzlePlace);
        TransformToObject(self->mNozzle);
        break;
    }
}

static void ExtinguisherShot(Target* attack, Target* target, Extinguisher* self) {
    if (target->mHit & 1) {
        if (&self->mBody.mTarget == target && (target->mKind & 0x000800000004801EULL)) {
            if (self->mShowsBeams) {
                lbl_80575D58 = 1;
            }
            if ((attack->mFlags & 1) && attack->mDamage != NULL) {
                Vec4 way = attack->mDamage->x00_;
                Vec4 at;
                Camera* camera;

                way.y *= 2.0f;
                camera = ViewGet(0);
                PSVEC4Subtract(&camera->mEye, &camera->mTarget, &at);
                if (at.x != 0.0f || at.y != 0.0f || at.z != 0.0f) {
                    VecNormalize(&at, &at);
                    PSVECScale(&at, &at, 50.0f);
                }
                PSVEC4Add(&target->x80_, &at, &at);
                NewUsualPuffJet(&at, &way);
            }
            fn_7F22B074(&target->x80_);
            fn_7F22A570(self->mMaps, self->mName, &target->x80_, attack->mDamage);
            target->mFlags &= ~1;
            if (self->mState == kWhole) {
                self->mState = kBursts;
            }
        }
        TargetForget(target);
    }
    fn_7F33B7CC(attack, target);
}

static void ExtinguisherHit(Target* attack, Target* target, Extinguisher* self) {
    if (target->mHit & 1) {
        if (&self->mSmall.mTarget == target && (target->mKind & 0x203E0)) {
            if (self->mShowsBeams) {
                lbl_80575D58 = 1;
            }
            if ((attack->mFlags & 1) && attack->mDamage != NULL) {
                Vec4 way = attack->mDamage->x00_;

                way.y *= 2.0f;
                NewUsualPuffJet(&target->x80_, &way);
            }
            fn_7F22B074(&target->x80_);
            fn_7F22A570(self->mMaps, self->mName, &target->x80_, attack->mDamage);
            target->mFlags &= ~(kTargetPasses | 1);
            if (self->mState == kWhole) {
                self->mState = kBursts;
            }
        }
        TargetForget(target);
    }
}

/* An angle from -2048 up to 2047 in radians; turn: its lower 12 bits. */
#define TO_RADIANS(turn, angle) (6.2831853f / 4096.0f * ((turn) - (((angle) & 0x800) << 1)))

static s32 ExtinguisherInit(Extinguisher* self) {
    s32 numbers[4];
    Vec4 size, at;
    Angles angles;
    MorphFile* shapes;
    Model* model;
    Matrix* matrix;
    Texture* texture;
    Prim* prim;
    s32 i, turn, angle;

    self->mCall = -1;
    if (ScriptFind('e')) {
        self->mCall = ScriptNextNumber();
    }
    self->mShowsBeams = 0;
    if (ScriptFind('i')) {
        self->mShowsBeams = ScriptNextNumber();
    }
    self->x48_ = 0;
    if (ScriptFind('d')) {
        self->x48_ = ScriptNextNumber();
    }
    shapes = self->mShapes = ResourceGet(ResourceId(0x9438A2, 'c'));
    if (shapes == NULL) {
        return -1;
    }
    model = ResourceGet(ResourceId(0x9438A2, 'k'));
    if (model == NULL) {
        return -1;
    }
    model->mPartCount = 1;
    model->mTurnCount = 1;
    model->mSkeleton = 1;
    model->mLevel->mPartCount = 1;
    model->mMax.x = 3000.0f;
    model->mMax.y = 3000.0f;
    model->mMax.z = 3000.0f;
    model->mMin.x = -3000.0f;
    model->mMin.y = -3000.0f;
    model->mMin.z = -3000.0f;
    model->mLevel->mParts->mMax.x = 3000.0f;
    model->mLevel->mParts->mMax.y = 3000.0f;
    model->mLevel->mParts->mMax.z = 3000.0f;
    model->mLevel->mParts->mMin.x = -3000.0f;
    model->mLevel->mParts->mMin.y = -3000.0f;
    model->mLevel->mParts->mMin.z = -3000.0f;
    if ((self->mObject = ObjectNew(model, 0x12, 0)) == NULL) {
        return -1;
    }
    ObjectUseTextures(self->mObject, self->mMaps);
    ObjectShow(self->mObject);
    self->mObject->mMatrix = kIdentity;
    matrix = &self->mObject->mMatrix;
    if (ScriptFind('r')) {
        turn = (angle = ScriptNextNumber()) & 0xFFF;
        MatrixTurnX(matrix, matrix, TO_RADIANS(turn, angle));
        turn = (angle = ScriptNextNumber()) & 0xFFF;
        MatrixTurnY(matrix, matrix, TO_RADIANS(turn, angle));
        turn = (angle = ScriptNextNumber()) & 0xFFF;
        MatrixTurnZ(matrix, matrix, TO_RADIANS(turn, angle));
    }
    if (ScriptFind('p')) {
        ScriptInts(ScriptMore(), numbers);
        IntsToVec4(numbers, &self->mPlace);
        matrix->mRow[3] = self->mPlace;
        matrix->mRow[3].w = 1.0f;
    } else {
        return -1;
    }
    if (ScriptFind('t')) {
        size.x = ScriptNextNumber();
        size.y = ScriptNextNumber();
        size.z = ScriptNextNumber();
        at.x = self->mPlace.x + ScriptNextNumber();
        at.y = self->mPlace.y + ScriptNextNumber();
        at.z = self->mPlace.z + ScriptNextNumber();
    } else {
        size.x = 90.0f;
        size.y = 220.0f;
        size.z = 90.0f;
        at.x = self->mPlace.x;
        at.y = self->mPlace.y + 715.0f;
        at.z = self->mPlace.z;
    }
    TargetInit(&self->mBody.mTarget, 0x2000000 | kTargetPasses | 1, self->mMaps, 2, &size, &at);
    TargetSetDamage(&self->mBody.mTarget, &self->mBody.mDamage, 3, 0xFF, 0, 0, &at);
    TargetSetFunc(&self->mBody.mTarget, (TargetFunc)ExtinguisherShot, self);
    TargetAdd(&self->mBody.mTarget);
    size.x = 40.0f;
    size.y = 40.0f;
    size.z = 40.0f;
    at.x = self->mPlace.x;
    at.y = self->mPlace.y + 1000.0f;
    at.z = self->mPlace.z;
    TargetInit(&self->mSmall.mTarget, 0x2000000 | 1, self->mMaps, 2, &size, &at);
    TargetSetDamage(&self->mSmall.mTarget, &self->mSmall.mDamage, 3, 0xFF, 0, 0, &at);
    TargetSetFunc(&self->mSmall.mTarget, (TargetFunc)ExtinguisherHit, self);
    TargetAdd(&self->mSmall.mTarget);
    LightsAt(&at, &self->mLight, &self->mObject->mLights);
    ObjectSetLighting(self->mObject, &self->mLight);
    if ((self->mMorph = NewMeshMorph(self->mObject->mParts, &shapes->mShapes[0].mShape, 3, shapes->mCount, self->mObject->mModel,
                                     self->mObject)) == NULL) {
        return -1;
    }
    for (i = 0; i < shapes->mCount; i++) {
        if (shapes->mShapes[i].mShape.mPositions.mCount == shapes->mShapes[0].mShape.mPositions.mCount) {
            self->mMorph->mShapes[i] = &shapes->mShapes[i].mShape;
            self->mMorph->mGoals[i] = 0.0f;
        } else {
            return -1;
        }
    }
    self->mMorph->mGoals[0] = 1.0f;
    self->mStep = 0;
    self->mShape = 0;
    self->mShapeCount = shapes->mCount;
    self->mState = kWhole;
    self->mTime = 0;
    self->mIsUp = 0;
    if (ScriptFind('b')) {
        size.x = ScriptNextNumber();
        size.y = ScriptNextNumber();
        size.z = ScriptNextNumber();
        at.x = ScriptNextNumber();
        at.y = ScriptNextNumber();
        at.z = ScriptNextNumber();
        self->mMin.x = MIN(size.x, at.x);
        self->mMin.y = MIN(size.y, at.y);
        self->mMin.z = MIN(size.z, at.z);
        self->mMax.x = MAX(size.x, at.x);
        self->mMax.y = MAX(size.y, at.y);
        self->mMax.z = MAX(size.z, at.z);
    } else {
        self->mMin.x = self->mPlace.x - 5000.0f;
        self->mMin.y = self->mPlace.y - 5000.0f;
        self->mMin.z = self->mPlace.z - 5000.0f;
        self->mMax.x = self->mPlace.x + 5000.0f;
        self->mMax.y = self->mPlace.y + 5000.0f;
        self->mMax.z = self->mPlace.z + 5000.0f;
    }
    if (ScriptFind('s')) {
        self->mCloudSide = ScriptNextNumber();
    } else {
        self->mCloudSide = 3;
    }
    ExtinguisherMakeCloud(self);
    texture = TextureFind(0x98909E);
    prim = self->mPrim = PrimNew(kPrimBlended | kPrimFog | kPrimTextured | kPrimSpritesTurned, kPuffRows, kInRow, 0);
    if (prim == NULL) {
        return -1;
    }
    ExtinguisherMakeSprites(self, prim, texture);
    self->mNext = 0;
    self->mTipSpeed = 0.0f;
    self->mTipSpeedNow = 0.0f;
    model = ResourceGet(ResourceId(0x8EDFB5, 'k'));
    if (model == NULL) {
        return -1;
    }
    self->mNozzle = ObjectNew(model, 0x12, 0);
    if (self->mNozzle == NULL) {
        return -1;
    }
    ObjectUseTextures(self->mNozzle, self->mMaps);
    ObjectShow(self->mNozzle);
    ObjectSetLighting(self->mNozzle, &self->mNozzleLight);
    if (ScriptFind('a')) {
        self->mCloudTime = ScriptNextNumber();
    } else {
        self->mCloudTime = -1;
    }
    self->mTipTo = self->mShapes->mShapes[self->mShape].mShape.mPositions.mVertices[kTip];
    self->mBaseTo = self->mShapes->mShapes[self->mShape].mShape.mPositions.mVertices[kBeforeTip];
    TransformSet(&self->mObject->mMatrix);
    TransformPoints(&self->mTipTo, &size, 1);
    TransformPoints(&self->mBaseTo, &at, 1);
    LightsAt(&size, &self->mNozzleLight, &self->mObject->mLights);
    AnglesUpAlong(&size, &at, &angles);
    TransformMake(&size, &angles);
    TransformGet2(&self->mNozzlePlace);
    TransformToObject(self->mNozzle);
    self->mChanges = 2;
    self->xcf4_ = 0;
    return 0;
}

void* NewExtinguisher(s32 name, s32 maps) {
    Extinguisher* self = ActorNew(6, kActorNoLowMemory, sizeof(Extinguisher), 0);

    if (self != NULL) {
        ActorSetFuncs(self, (ActorFunc)ExtinguisherUpdate, (ActorFunc)ExtinguisherEnd);
        self->mActor.mFlags |= 0x80;
        self->mActor.mSibling = NULL;
        self->mActor.mOwner = NULL;
        self->mActor.mChild = NULL;
        self->mActor.mMessage = ActorDefaultMessage;
        self->mName = name;
        self->mMaps = maps;
        if (ExtinguisherInit(self) < 0) {
            ActorEnd(self);
            return NULL;
        }
    }
    return self;
}
