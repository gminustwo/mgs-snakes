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
#include "Game/Target.h"
#include "Sdk/MTX.h"

/* A thing that lies around and hops when it is shot: it turns a little, bounces, and comes to lie as before. The first bullet breaks it: it
 * gets its other model and runs a script. See Topple.c, which is much like it. */

typedef struct Hopper {
    struct Actor* mNext;            /* 0x000  an Actor's first fields */
    u8 mActor[0x1C];
    Control mControl;               /* 0x020 */
    u8 x100_[0xB0];
    Body mBody;                     /* 0x1B0 */
    Lighting mLighting;             /* 0x1DC */
    Target mTarget;                 /* 0x260 */
    TargetDamage mDamage;           /* 0x320 */
    Vec4 mSize;                     /* 0x340  half of it */
    Vec4 mCorners[8];               /* 0x350  of the box around the model */
    s32 mModel;                     /* 0x3D0 */
    s32 mBrokenModel;               /* 0x3D4 */
    s32 mIsFalling;                 /* 0x3D8 */
    s32 mWasMoved;                  /* 0x3DC  in this frame */
    s32 mIsBroken;                  /* 0x3E0 */
    s32 mScript;                    /* 0x3E4  runs when it breaks */
    s32 mBegan;                     /* 0x3E8  not 0: it is broken from the beginning */
    s32 x3ec_;
} Hopper;
CHECK_OFFSETOF(Hopper, mTarget, 0x260);
CHECK_SIZEOF(Hopper, 0x3F0);

static s32 HopperDepth(Hopper* self) {
    Vec4* point = (Vec4*)gScratchpad;
    s32 lowest, i;

    TransformDirections(self->mCorners, point, 8);
    lowest = point->y;
    point++;
    for (i = 1; i < 8; i++) {
        if (point->y < lowest) {
            lowest = point->y;
        }
        point++;
    }
    return 750 - lowest;
}

static void HopperHit(Target* attack, Target* target, void* data) {
    Hopper* self = data;
    Matrix at;
    Vec4 direction, way;

    if ((target->mHit & 1) != 0 && (attack->mFlags & 1) != 0 && (attack->mKind & 0x000800000004801CULL) != 0) {
        PSVECSubtract(&gChannels[kChannelMain].mCamera.mRow[3], &target->x80_, &direction);
        direction.y += 5000.0f;
        VecNormalize(&direction, &direction);
        PSVECSubtract(&target->x80_, &attack->mPosition, &way);
        if (PSVECSquareMag(&way) != 0.0f) {
            fn_7F22F07C(&at, &way, &target->x80_);
            HitEffect(3, &at, &direction);
        }
        if (!self->mIsBroken) {
            Body* body = &self->mBody;

            fn_7F042AAC(body);
            fn_7F04272C(body, self->mBrokenModel, 2);
            fn_7F042B20(body, &self->mLighting);
            fn_7F023170(&self->mControl);
            fn_7F0427FC(body);
            self->mIsBroken = 1;
            if (self->mScript != 0) {
                ScriptCall(self->mScript, NULL);
                self->mScript = 0;
            }
        }
    }
}

static void HopperUpdate(Hopper* self) {
    Target* target = &self->mTarget;
    Control* control = &self->mControl;

    self->mWasMoved = 0;
    if ((self->mTarget.mHit & 1) != 0 && !self->mIsFalling) {
        self->mIsFalling = 1;
        control->mTurn.y += RandomSigned(256);
        if (RandomUnsigned(2) != 0) {
            control->mTurn.z = RandomSigned(128) - 32;
        } else {
            control->mTurn.z = RandomSigned(256) + 64;
        }
        if (RandomUnsigned(2) != 0) {
            control->mTurn.x = RandomSigned(128) - 32;
        } else {
            control->mTurn.x = RandomSigned(256) + 64;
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
        fn_7F023F7C(control, 750, 0, 0);
        TransformSet(&self->mBody.mObject->mMatrix);
        control->mHeight = HopperDepth(self);
    }
    if (self->mBody.mObject != NULL) {
        LightsAt(&control->mPosition, &self->mLighting, &self->mBody.mObject->mLights);
        fn_7F023170(control);
        fn_7F0427FC(&self->mBody);
    }
    target->mHit &= ~1LL;
    TargetSetMatrix(target, &self->mBody.mObject->mMatrix, gCurrentMap);
}

static void HopperEnd(Hopper* self) {
    if (self->mBody.mObject != NULL) {
        fn_7F023E10(&self->mControl);
        fn_7F042AAC(&self->mBody);
    }
}

static void HopperMakeTarget(Hopper* self, s32 map) {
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
    TargetSetFunc(&self->mTarget, HopperHit, self);
}

static s32 HopperInit(Hopper* self, s32 name, s32 map) {
    s32 values[4];
    Control* control = &self->mControl;
    Body* body;
    Model* box;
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
        control->mPosition.y += 5.0f;
    }
    self->mBegan = ScriptNumber('b', 0);
    self->mScript = ScriptNumber('E', 0);
    control->mRotation.y = 256.0f * Random01();
    control->mTurn = control->mRotation;
    if (ScriptFind('m') == NULL) {
        return -1;
    }
    self->mModel = ScriptNextNumber();
    self->mBrokenModel = ScriptNextNumber();
    body = &self->mBody;
    if (self->mBegan) {
        self->mIsBroken = 1;
        fn_7F04272C(body, self->mBrokenModel, 2);
    } else {
        fn_7F04272C(body, self->mModel, 2);
    }
    fn_7F042B20(body, &self->mLighting);
    box = body->mObject->mModel;
    for (i = 0; i < 8; i++) {
        self->mCorners[i].x = (f32)(i & 1) ? box->mMax.x : box->mMin.x;
        self->mCorners[i].y = (f32)(i & 2) ? box->mMax.y : box->mMin.y;
        self->mCorners[i].z = (f32)(i & 4) ? box->mMax.z : box->mMin.z;
    }
    TransformMake(&control->mPosition, &control->mRotation);
    control->mHeight = HopperDepth(self);
    HopperMakeTarget(self, map);
    self->mIsFalling = 0;
    return 0;
}

void* NewHopper(s32 name, s32 map) {
    Hopper* self = ActorNew(6, 0x2000, sizeof(Hopper), 0);

    if (self != NULL) {
        ActorSetFuncs(self, (ActorFunc)HopperUpdate, (ActorFunc)HopperEnd);
        if (HopperInit(self, name, map) < 0) {
            ActorEnd(self);
            return NULL;
        }
    }
    return self;
}
