#include "Engine/Actor.h"
#include "Engine/Channel.h"
#include "Engine/GameState.h"
#include "Engine/Matrix.h"
#include "Engine/Scratchpad.h"
#include "Engine/Script.h"
#include "Engine/Transform.h"
#include "Engine/Vector.h"
#include "Game/Body.h"
#include "Game/Control.h"
#include "Game/HitEffects.h"
#include "Game/LifeBar.h"
#include "Game/OneUp.h"
#include "Game/ScriptPlace.h"
#include "Game/SoundPlace.h"
#include "Game/Target.h"
#include "Sdk/MTX.h"
#include "Sound/Playing.h"
#include "Sound/Voice.h"

/* A small figure that can be shot (the two toys on Otacon's desk, a guess): it hops, turns, tumbles and says something. The first of the
 * two models gives Snake a little life each time. */

enum { kFigureWithLife = 0x5B4974, kOtherFigure = 0x224D4F };
enum { kSoundWithLife = 0x884, kOtherSound = 0x885 };

typedef struct DeskFigure {
    struct Actor* mNext;            /* 0x000  an Actor's first fields */
    u8 mActor[0x1C];
    Control mControl;               /* 0x020 */
    u8 x100_[0xB0];
    Body mBody;                     /* 0x1B0 */
    Lighting mLighting;             /* 0x1DC */
    Target mTarget;                 /* 0x260 */
    TargetDamage mDamage;           /* 0x320 */
    Vec4 mSize;                     /* 0x340 */
    Vec4 mCorners[8];               /* 0x350  of the box around the model */
    void* mOneUp;                   /* 0x3D0  the sign over it */
    s32 mModel;                     /* 0x3D4 */
    s32 mIsFalling;                 /* 0x3D8 */
    s32 mWasMoved;                  /* 0x3DC  in this frame */
    s32 mHeight;                    /* 0x3E0  the option "h", above its lowest corner */
    s32 mSound;                     /* 0x3E4 */
    u16 mSoundNumber;               /* 0x3E8  as the sound library knows it */
    s32 x3ec_;
} DeskFigure;
CHECK_OFFSETOF(DeskFigure, mTarget, 0x260);
CHECK_SIZEOF(DeskFigure, 0x3F0);

/* -half up to half - 1; half: a power of two */
static s32 RandomAround(s32 half) {
    return ((half * 2 - 1) & Random()) - half;
}

/* 0 up to count - 1; count: a power of two */
static s32 RandomBelow(s32 count) {
    return (count - 1) & Random();
}

/* How high it has to be so that its lowest corner touches the ground. */
static s32 FigureHeight(DeskFigure* self) {
    Vec4* points = (Vec4*)gScratchpad;
    Vec4* point;
    s32 lowest, i;

    TransformDirections(self->mCorners, points, 8);
    lowest = points->y;
    point = points + 1;
    for (i = 1; i < 8; i++) {
        if (point->y < lowest) {
            lowest = point->y;
        }
        point++;
    }
    return self->mHeight - lowest;
}

static void FigureHit(Target* attack, Target* target, void* data) {
    DeskFigure* self = data;
    Matrix matrix;
    Vec4 direction;
    Vec4 way;

    if ((target->mHit & 1) != 0 && (attack->mFlags & 1) != 0 && (attack->mKind & 0x00080000000C801EULL) != 0) {
        PSVECSubtract(&gChannels[kChannelMain].mCamera.mRow[3], &target->x80_, &direction);
        direction.y += 5000.0f;
        VecNormalize(&direction, &direction);
        PSVECSubtract(&target->x80_, &attack->mPosition, &way);
        if (PSVECSquareMag(&way) != 0.0f) {
            fn_7F22F07C(&matrix, &way, &target->x80_);
            if (!fn_80051BB0(0, self->mSoundNumber, 0)) {
                Vec4 at;

                MatrixGetPlace(&matrix, &at);
                SoundPlayAt(self->mSound, &at, 1);
            }
            if (self->mSound == kSoundWithLife) {
                lbl_8058093C++;
                fn_7F2BB28C();
                if (self->mOneUp != NULL) {
                    ActorEndIfAlive(self->mOneUp);
                }
                self->mOneUp = NewOneUp(&self->mBody.mObject->mMatrix, &self->mControl.mMapBit);
            }
            HitEffect(3, &matrix, &direction);
        }
    }
}

static void FigureUpdate(DeskFigure* self) {
    Target* target = &self->mTarget;
    Control* control = &self->mControl;

    self->mWasMoved = 0;
    if ((self->mTarget.mHit & 1) != 0 && !self->mIsFalling) {
        self->mIsFalling = 1;
        control->mTurn.y += RandomAround(256);
        if (RandomBelow(2)) {
            control->mTurn.z = RandomAround(128) - 32;
        } else {
            control->mTurn.z = RandomAround(256) + 64;
        }
        if (RandomBelow(2)) {
            control->mTurn.x = RandomAround(128) - 32;
        } else {
            control->mTurn.x = RandomAround(256) + 64;
        }
        control->mStep.y = 32.0f;
    }
    if (self->mIsFalling) {
        if (control->mOnGround) {
            control->mOnGround = 0;
            control->mStep.y = -control->mStep.y / 2.0f;
            if (control->mStep.y <= 8.0f) {
                self->mIsFalling = 0;
                control->mStep.y = 0.0f;
                control->mTurn.x = 0;
                control->mTurn.z = 0;
                control->mRotation.x = 0;
                control->mRotation.z = 0;
            }
        } else {
            control->mStep.y -= 8.0f;
            self->mWasMoved |= 1;
        }
    }
    if (!self->mWasMoved) {
        fn_7F023F7C(control, -1, 0, -1);
    } else {
        fn_7F023F7C(control, self->mHeight, 0, 0);
        TransformSet(&self->mBody.mObject->mMatrix);
        control->mHeight = FigureHeight(self);
    }
    if (self->mBody.mObject != NULL) {
        LightsAt(&control->mPosition, &self->mLighting, &self->mBody.mObject->mLights);
        fn_7F023170(control);
        fn_7F0427FC(&self->mBody);
    }
    target->mHit &= ~1LL;
    TargetSetMatrix(target, &self->mBody.mObject->mMatrix, gCurrentMap);
}

/* The target stays on its list: nothing calls TargetEnd. */
static void FigureEnd(DeskFigure* self) {
    if (self->mBody.mObject != NULL) {
        fn_7F023E10(&self->mControl);
        fn_7F042AAC(&self->mBody);
    }
}

static void FigureMakeTarget(DeskFigure* self, s32 map) {
    Vec4 end, middle;

    end.x = self->mBody.mObject->mModel->mMax.x;
    end.y = self->mBody.mObject->mModel->mMax.y;
    end.z = self->mBody.mObject->mModel->mMax.z;
    end.w = 1.0f;
    self->mSize.x = self->mBody.mObject->mModel->mMin.x;
    self->mSize.y = self->mBody.mObject->mModel->mMin.y;
    self->mSize.z = self->mBody.mObject->mModel->mMin.z;
    self->mSize.w = 1.0f;
    middle.x = self->mBody.mObject->mModel->mMin.x;
    middle.y = self->mBody.mObject->mModel->mMin.y;
    middle.z = self->mBody.mObject->mModel->mMin.z;
    middle.w = 1.0f;
    PSVEC4Subtract(&end, &self->mSize, &self->mSize);
    PSVEC4Scale(&self->mSize, &self->mSize, 0.5f);
    PSVEC4Add(&middle, &end, &middle);
    PSVEC4Scale(&middle, &middle, 0.5f);
    TargetInit(&self->mTarget, 0x4011, map, 3, &self->mSize, &middle);
    TargetSetDamage(&self->mTarget, &self->mDamage, 1, gState->mLife, 0, 0, &lbl_7F493220);
    TargetAdd(&self->mTarget);
    TargetSetFunc(&self->mTarget, FigureHit, self);
}

static s32 FigureInit(DeskFigure* self, s32 name, s32 map) {
    s32 values[4];
    Control* control = &self->mControl;
    Body* body;
    Model* model;
    s32 i;

    if (fn_7F022FB4(control, name, map, 0) < 0) {
        return -1;
    }
    fn_7F023F7C(control, -1, -2, -1);
    control->x30_ = 0;
    values[3] = 1;
    if (ScriptFind('p') != NULL) {
        ScriptNextVector(values);
        IntsToVec4(values, &control->mPosition);
    }
    ScriptOptionAngles('r', &control->mRotation);
    control->mTurn = control->mRotation;
    self->mHeight = ScriptNumber('h', 0);
    if (ScriptFind('m') == NULL) {
        return -1;
    }
    self->mModel = ScriptNextNumber();
    switch (self->mModel) {
    case kFigureWithLife:
        self->mSound = kSoundWithLife;
        break;
    case kOtherFigure:
        self->mSound = kOtherSound;
        break;
    }
    self->mSoundNumber = fn_8004F994(self->mSound, 0, NULL, 0, 0);
    body = &self->mBody;
    fn_7F04272C(body, self->mModel, 2);
    fn_7F042B20(body, &self->mLighting);
    model = body->mObject->mModel;
    for (i = 0; i < 8; i++) {
        self->mCorners[i].x = (f32)(i & 1) ? model->mMax.x : model->mMin.x;
        self->mCorners[i].y = (f32)(i & 2) ? model->mMax.y : model->mMin.y;
        self->mCorners[i].z = (f32)(i & 4) ? model->mMax.z : model->mMin.z;
    }
    TransformMake(&control->mPosition, &control->mRotation);
    control->mHeight = FigureHeight(self);
    FigureMakeTarget(self, map);
    self->mIsFalling = 0;
    return 0;
}

void* NewDeskFigure(s32 name, s32 map) {
    DeskFigure* self = ActorNew(6, 0x2000, sizeof(DeskFigure), 0);

    if (self != NULL) {
        ActorSetFuncs(self, (ActorFunc)FigureUpdate, (ActorFunc)FigureEnd);
        if (FigureInit(self, name, map) < 0) {
            ActorEnd(self);
            return NULL;
        }
    }
    return self;
}
