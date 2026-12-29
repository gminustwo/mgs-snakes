#include "Engine/Actor.h"
#include "Engine/Channel.h"
#include "Engine/Message.h"
#include "Engine/Object.h"
#include "Engine/ObjectDraw.h"
#include "Engine/Resource.h"
#include "Engine/Script.h"
#include "Engine/Transform.h"
#include "Engine/Vector.h"
#include "Game/AxisMatrix.h"
#include "Game/Body.h"
#include "Game/Control.h"
#include "Game/Effects.h"
#include "Game/GunFume.h"
#include "Game/LeakEffects.h"
#include "Game/SoundPlace.h"
#include "Game/Target.h"
#include "Sdk/MTX.h"

/* A thing that is full of something liquid (a guess: a tank or a bottle). Where a shot hits it a jet comes out, until the damage is
 * too much and it is gone. Made by the script. */

enum { kNoScript = (s32)0x80000000, kMostJets = 2, kLeakyHand = 12 };

typedef struct LeakyThing {
    Actor mActor;                   /* 0x000 */
    Target mTarget;                 /* 0x030 */
    TargetDamage mDamage;           /* 0x0F0 */
    Vec4 mPlace;                    /* 0x110  option p */
    Lighting mLighting;             /* 0x120 */
    Angles mAngles;                 /* 0x1A0  option r */
    Object* mObject;                /* 0x1A8  NULL: gone */
    ModelPart* mPart;               /* 0x1AC  its first one: how big it is */
    Model* mModel;                  /* 0x1B0 */
    s32 mName;                      /* 0x1B4 */
    s32 mMaps;                      /* 0x1B8 */
    s32 mModelName;                 /* 0x1BC  option m */
    s32 x1c0_;                      /* 0x1C0 */
    s32 mHits;                      /* 0x1C4 */
    s32 x1c8_;                      /* 0x1C8 */
    s32 mScript;                    /* 0x1CC  option e: called when it is hit; kNoScript: nothing */
} LeakyThing;
CHECK_SIZEOF(LeakyThing, 0x1D0);

static void LeakyThingHit(Target* attack, Target* target, void* data) {
    LeakyThing* self = data;
    Matrix matrix;
    Vec4 at;
    Vec4 push;
    f32 length;

    if (self->mObject != NULL && (target->mHit & 1) && (attack->mFlags & 1) && attack->mDamage != NULL) {
        push = target->mDamage->x00_ = attack->mDamage->x00_;
        if (target->mKind & 0x80000000683FELL) {
            target->mKind = 0;
            /* never: it was cleared just now */
            if (target->mKind & 0x23000203E0LL) {
                PSVEC4Add(&target->mPosition, &target->mOffset, &at);
            } else {
                at = target->x80_;
            }
            SoundPlayAt(0x21A, &at, 1);
            matrix = kIdentity;
            matrix.mRow[3] = target->x80_;
            fn_7F22D458(&matrix);
            if (push.y < 0.0f) {
                push.y = -push.y;
            }
            {
                f32 xx = push.x * push.x;
                f32 zz = push.z * push.z;

                length = sqrtf(xx + zz);
            }
            if (push.y < length) {
                push.y = length;
            }
            MatrixAlong(&matrix, &push, &at, 0x12);
            if (self->mHits++ < kMostJets) {
                fn_7F22A570(self->mMaps, self->mName, &at, (TargetDamage*)&push);       /* only its first field is read */
                fn_7F22C4B0(self->mMaps, self->mName, &at, attack->mDamage);
            }
            fn_7F22B074(&at);
            fn_7F22CC28(&matrix);
            if (!(self->mScript & kNoScript)) {
                ScriptCall(self->mScript, NULL);
            }
            if (target->mDamage->mLife <= 0) {
                ObjectHide(self->mObject);
                ObjectFree(self->mObject);
                self->mObject = NULL;
                TargetForget(target);
            }
        }
    }
    TargetForget(target);
}

static void LeakyThingUpdate(LeakyThing* self) {
    Message* message;
    s32 count;

    if (self->mObject != NULL) {
        count = MessagesFor(self->mName, &message);
        message += count - 1;
        while (--count >= 0) {
            NewGunFumes(&SnakeActorPtr->mObject->mParts[kLeakyHand].mMatrix);
            message--;
        }
        LightsAt(&self->mObject->mMatrix.mRow[3], &self->mLighting, &self->mObject->mLights);
    }
}

static void LeakyThingEnd(LeakyThing* self) {
    if (self->mObject != NULL) {
        ObjectHide(self->mObject);
        ObjectFree(self->mObject);
    }
    TargetEnd(&self->mTarget);
}

static s32 LeakyThingRead(LeakyThing* self) {
    s32 values[3];

    if (ScriptFind('p') != NULL) {
        ScriptInts(ScriptMore(), values);
        IntsToFloats(values, (f32*)&self->mPlace, 3);
    } else {
        self->mPlace.x = 0.0f;
        self->mPlace.y = 0.0f;
        self->mPlace.z = 0.0f;
    }
    if (ScriptFind('r') != NULL) {
        ScriptInts(ScriptMore(), values);
        self->mAngles.x = values[0];
        self->mAngles.y = values[1];
        self->mAngles.z = values[2];
    } else {
        self->mAngles.x = 0;
        self->mAngles.y = 0;
        self->mAngles.z = 0;
    }
    if (ScriptFind('m') != NULL) {
        self->mModelName = ScriptNextNumber();
    } else {
        return -1;
    }
    if (ScriptFind('e') != NULL) {
        self->mScript = ScriptNextNumber();
    } else {
        self->mScript = kNoScript;
    }
    return 0;
}

static void LeakyThingInitTarget(LeakyThing* self, Matrix* matrix) {
    Target* target = &self->mTarget;
    Vec4 size;
    Vec4 offset;

    size.x = 0.5f * (self->mPart->mMax.x - self->mPart->mMin.x);
    size.y = 0.5f * (self->mPart->mMax.y - self->mPart->mMin.y);
    size.z = 0.5f * (self->mPart->mMax.z - self->mPart->mMin.z);
    offset.x = 0.0f;
    offset.y = size.y;
    offset.z = 0.0f;
    size.x *= 0.9f;
    size.y *= 0.9f;
    size.z *= 0.9f;
    TargetInit(target, 0x2004010, 0, 3, &size, &offset);
    TargetSetDamage(target, &self->mDamage, 1, 5, 0, 0, &lbl_7F493220);
    TargetSetFunc(target, LeakyThingHit, self);
    TargetAdd(target);
    TargetSetMatrix(target, &self->mObject->mMatrix, gCurrentMap);
}

static s32 LeakyThingInit(LeakyThing* self) {
    Model* model;
    Object* object;
    Matrix matrix;

    self->x1c0_ = 0;
    self->mHits = 0;
    self->x1c8_ = 0;
    if (LeakyThingRead(self) != 0) {
        return -1;
    }
    model = self->mModel = ResourceGet(ResourceId(self->mModelName, 'k'));
    if (model == NULL) {
        return -1;
    }
    object = self->mObject = ObjectNew(model, 0x32, 0);
    if (object == NULL) {
        return -1;
    }
    ObjectShow(self->mObject);
    ObjectUseTextures(self->mObject, self->mMaps);
    self->mPart = model->mLevel->mParts;
    TransformMake(&self->mPlace, &self->mAngles);
    TransformGet2(&matrix);
    TransformToObject(object);
    LeakyThingInitTarget(self, &matrix);
    ObjectSetLighting(self->mObject, &self->mLighting);
    return 0;
}

void* NewLeakyThing(s32 name, s32 maps) {
    LeakyThing* self = ActorNew(6, kActorNoLowMemory, sizeof(LeakyThing), 0);

    if (self != NULL) {
        self->mName = name;
        self->mMaps = maps;
        ActorSetFuncs(self, (ActorFunc)LeakyThingUpdate, (ActorFunc)LeakyThingEnd);
        self->mActor.mFlags |= 0x80;
        self->mActor.mSibling = NULL;
        self->mActor.mOwner = NULL;
        self->mActor.mChild = NULL;
        self->mActor.mMessage = ActorDefaultMessage;
        if (LeakyThingInit(self) < 0) {
            ActorEnd(self);
            return NULL;
        }
    }
    return self;
}
