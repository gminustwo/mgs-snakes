#include "Engine/Actor.h"
#include "Engine/Scratchpad.h"
#include "Engine/Script.h"
#include "Game/Body.h"
#include "Game/Control.h"
#include "Game/SoundPlace.h"
#include "Game/Target.h"
#include "Engine/Transform.h"
#include "Engine/Vector.h"
#include "Sdk/MTX.h"

/* A thing that stands on the ground until something hits it: then it jumps, turns, falls to one of its sides and bounces until it lies still.
 * It runs a script once, with the way it fell. */

typedef struct Topple {
    struct Actor* mNext;            /* 0x000  an Actor's first fields */
    u8 mActor[0x1C];
    Control mControl;               /* 0x020 */
    u8 x100_[0xB0];
    Body mBody;                     /* 0x1B0 */
    Lighting mLighting;              /* 0x1DC */
    Target mTarget;                 /* 0x260 */
    TargetDamage mDamage;           /* 0x320 */
    s32 mIsFalling;                 /* 0x340 */
    s32 x344_;
    s32 mWasMoved;                  /* 0x348 */
    s32 mLies;                      /* 0x34C  from the beginning */
    s32 x350_;
    s32 mSize;                      /* 0x354  its longest side */
    Vec4 mCorners[8];               /* 0x358  of the box around the model */
    Vec4 mDirection;                /* 0x3D8 */
    s32 mScript;                    /* 0x3E8 */
    s32 x3ec_;
} Topple;
CHECK_OFFSETOF(Topple, mTarget, 0x260);
CHECK_SIZEOF(Topple, 0x3F0);



#define MAX(a, b) ((a) >= (b) ? (a) : (b))

static void ToppleRunScript(s32 script, Angles* way) {
    ScriptArgs arguments;
    s32 values[3];

    if (script != 0) {
        arguments.mCount = 3;
        arguments.mValues = values;
        values[0] = way->y;
        values[1] = way->z;
        ScriptCall(script, &arguments);
    }
}

static void ToppleStart(Topple* self) {
    Angles way;

    self->mIsFalling = 1;
    if (self->mControl.mTurn.z == 0) {
        self->mControl.mTurn.y += RandomSigned(256);
        way.x = 0;
        way.y = self->mControl.mTurn.y;
        self->mControl.mTurn.z = RandomSigned(128) + 724;
        way.z = 1024;
    } else {
        self->mControl.mTurn.y += RandomSigned(128);
        way.x = 0;
        way.y = self->mControl.mTurn.y;
        if (self->mControl.mTurn.z < 2048) {
            self->mControl.mTurn.z = RandomSigned(256) + 1024;
            way.z = 1024;
        } else {
            self->mControl.mTurn.z = RandomSigned(256) + 3072;
            way.z = 3072;
        }
    }
    if (self->mScript != 0) {
        ToppleRunScript(self->mScript, &way);
        self->mScript = 0;
    }
    self->mControl.mStep.y = 128.0f;
}

static void ToppleHit(Target* attack, Target* target, void* data) {
    Topple* self = data;

    if ((target->mHit & 1) != 0 && (attack->mKind & 0x000800000004801EULL) == 0 && attack->mDamage->mForce > 0 && !self->mIsFalling) {
        ToppleStart(self);
    }
}

/* How far the lowest corner is below the middle. */
static s32 ToppleDepth(Topple* self) {
    Vec4* point = (Vec4*)gScratchpad;
    s32 lowest, i;

    TransformDirections(self->mCorners, (Vec4*)gScratchpad, 8);
    lowest = 0;
    for (i = 0; i < 8; i++) {
        if (point->y < lowest) {
            lowest = point->y;
        }
        point++;
    }
    return -lowest;
}

static void ToppleUpdate(Topple* self) {
    Control* control = &self->mControl;

    fn_7F023170(control);
    fn_7F0427FC(&self->mBody);
    LightsAt(&control->mPosition, &self->mLighting, NULL);
    TargetSetMatrix(&self->mTarget, self->mBody.mObject->mBones, gCurrentMap);
    if (self->mIsFalling) {
        if (control->mOnGround) {
            control->mOnGround = 0;
            control->mStep.y = -control->mStep.y / 2.0f;
            SoundPlayFull(&control->mPosition, 0x865);
            if (control->mStep.y < 32.0f) {
                self->mIsFalling = 0;
                control->mStep.y = 0.0f;
                if (control->mTurn.z < 2048) {
                    control->mTurn.z = 1024;
                } else {
                    control->mTurn.z = 3072;
                }
            } else {
                if (control->mTurn.z < 2048) {
                    control->mTurn.z = (1024 - control->mTurn.z) / 2 + 1024;
                } else {
                    control->mTurn.z = (3072 - control->mTurn.z) / 2 + 3072;
                }
            }
        } else {
            control->mStep.y -= 16.0f;
            self->mWasMoved |= 1;
        }
        control->mStep.x -= control->mStep.x / 4.0f;
        control->mStep.z -= control->mStep.z / 4.0f;
    }
    if (!self->mWasMoved) {
        fn_7F023F7C(control, -1, 0, -1);
        control->mFlags &= ~3;
    } else {
        fn_7F023F7C(control, 100, 500, self->mSize);
        TransformSet(&self->mBody.mObject->mMatrix);
        control->mHeight = ToppleDepth(self);
    }
}

static void ToppleEnd(Topple* self) {
    fn_7F023E10(&self->mControl);
    fn_7F042AAC(&self->mBody);
    TargetEnd(&self->mTarget);
}

static void ToppleMakeTarget(Topple* self, s32 map) {
    Vec4 size, middle, end;
    Model* model = self->mBody.mObject->mModel;
    Target* target;

    end.x = model->mMax.x;
    end.y = model->mMax.y;
    end.z = model->mMax.z;
    size.x = model->mMin.x;
    size.y = model->mMin.y;
    size.z = model->mMin.z;
    middle.x = size.x;
    middle.y = size.y;
    middle.z = size.z;
    middle.w = 0.0f;
    size.w = 0.0f;
    PSVEC4Subtract(&end, &size, &size);
    PSVEC4Scale(&size, &size, 0.5f);
    self->mSize = 2.0f * MAX(MAX((s32)size.x, (s32)size.y), (s32)size.z);
    PSVEC4Add(&middle, &end, &middle);
    PSVEC4Scale(&middle, &middle, 0.5f);
    target = &self->mTarget;
    if (self->x350_ & 1) {
        TargetInit(target, 0x2005001, map, 3, &size, &middle);
    } else {
        TargetInit(target, 0x2005001, map, 3, &size, &middle);
    }
    TargetSetDamage(target, &self->mDamage, 1, 1, 0, 0, &lbl_7F493220);
    TargetSetFunc(target, ToppleHit, self);
    TargetAdd(target);
}


static s32 ToppleInit(Topple* self, s32 name, s32 map) {
    s32 values[4];
    Vec4 at;
    Control* control = &self->mControl;
    Body* body;
    s32 i;
    Model* box;

    if (fn_7F022FB4(control, name, map, 0) < 0) {
        return -1;
    }
    fn_7F023F7C(control, 100, 500, 500);
    control->x30_ = 0;
    if (ScriptFind('p') != NULL) {
        ScriptInts(ScriptMore(), values);
        IntsToVec4(values, &control->mPosition);
        IntsToFloats(values, &at.x, 3);
    }
    if (ScriptFind('d') != NULL) {
        ScriptInts(ScriptMore(), values);
        control->mRotation.x = values[0];
        control->mRotation.y = values[1];
        control->mRotation.z = values[2];
        control->mTurn = control->mRotation;
        self->mDirection.x = values[0];
        self->mDirection.y = values[1];
        self->mDirection.z = values[2];
        self->mDirection.w = values[3];
    }
    control->mStep = lbl_7F493220;
    self->mLies = ScriptNumber('b', 0);
    self->mScript = ScriptNumber('e', 0);
    self->x350_ = ScriptNumber('f', 0);
    body = &self->mBody;
    fn_7F04272C(body, 0x659198, 2);
    box = body->mObject->mModel;
    for (i = 0; i < 8; i++) {
        self->mCorners[i].x = (f32)(i & 1) ? box->mMax.x : box->mMin.x;
        self->mCorners[i].y = (f32)(i & 2) ? box->mMax.y : box->mMin.y;
        self->mCorners[i].z = (f32)(i & 4) ? box->mMax.z : box->mMin.z;
    }
    if (self->mLies) {
        control->mRotation.z = control->mTurn.z = 1024;
    }
    TransformMake(&control->mPosition, &control->mRotation);
    control->mHeight = ToppleDepth(self);
    control->mPosition.y = control->mHeight;
    control->mStep.y = 0.0f;
    ToppleMakeTarget(self, map);
    self->x344_ = -1;
    self->mIsFalling = 0;
    self->mWasMoved = 0;
    return 0;
}

void* NewTopple(s32 name, s32 map) {
    Topple* self = ActorNew(6, 0x2000, sizeof(Topple), 0);

    if (self != NULL) {
        ActorSetFuncs(self, (ActorFunc)ToppleUpdate, (ActorFunc)ToppleEnd);
        if (ToppleInit(self, name, map) < 0) {
            ActorEnd(self);
            return NULL;
        }
    }
    return self;
}
