#include "Engine/Actor.h"
#include "Engine/Channel.h"
#include "Engine/GameState.h"
#include "Engine/Message.h"
#include "Engine/Object.h"
#include "Engine/Resource.h"
#include "Engine/Script.h"
#include "Game/LampBurst.h"
#include "Game/Situation.h"
#include "Game/SoundPlace.h"
#include "Game/Target.h"

/* A lamp with a cone of light. Shot, it bursts and another model takes its place; messages hide and show it. */

/* the weapons that harm it */
#define kLampWeapons 0x800000004801ELL

typedef struct SpotLamp {
    ActorListEnd mActor;            /* 0x000  as much as an actor that has no owner needs */
    Model* mBrokenModel;            /* 0x020 */
    Model* mModel;                  /* 0x024 */
    Object* mObject;                /* 0x028 */
    s32 mName;                      /* 0x02C  messages: 0: hide, 1: show */
    s32 x30_[2];                    /* 0x030  read from the script, not used here */
    s32 mScript;                    /* 0x038  called when it breaks, 0: none */
    void* mLights;                  /* 0x03C  a file of lights, not used here */
    s32 mMap;                       /* 0x040 */
    s32 mLife;                      /* 0x044  hits it can take */
    s32 x48_[2];
    Target mTarget;                 /* 0x050 */
    TargetDamage mDamage;           /* 0x110 */
    Vec4 mDirection;                /* 0x130  of its light */
    Vec4 x140_;
    s32 mColor;                     /* 0x150 */
    f32 mLength;                    /* 0x154 */
    Vec4 mSize;                     /* 0x158 */
    Vec4 mPlace;                    /* 0x168 */
    s32 mBrokenLife;                /* 0x178  mLife once it is broken, 0: none */
} SpotLamp;
CHECK_OFFSETOF(SpotLamp, mTarget, 0x50);
CHECK_SIZEOF(SpotLamp, 0x180);

s32 gSpotLampsShine = 1;               /* 0: such lamps give no light. Nobody changes it */

static void SpotLampEnd(SpotLamp* self) {
    if (self->mObject != NULL) {
        ObjectHide(self->mObject);
        ObjectFree(self->mObject);
    }
}

static void SpotLampReadMessages(SpotLamp* self) {
    Message* message;
    s32 count;

    count = MessagesFor(self->mName, &message);
    message += count - 1;
    while (--count >= 0) {
        switch (message->mWords[0]) {
        case 0:
            self->mObject->mFlags |= 0x3000;
            break;
        case 1:
            self->mObject->mFlags &= ~0x3000;
            break;
        }
        message--;
    }
}

static void SpotLampUpdate(SpotLamp* self) {
    Target* target = &self->mTarget;
    s32 isWhole = self->mLife > 0;

    SpotLampReadMessages(self);
    if (!(self->mObject->mFlags & 0x3000)) {
        TargetSetMatrix(target, &self->mObject->mMatrix, gCurrentMap);
        if (gSpotLampsShine && isWhole) {
            LightAddSpot(&self->mPlace, &self->mDirection, self->mLength, 0.78539f, 0.78539f, self->mColor, 0x500);
        }
    }
}

static void SpotLampHit(Target* attack, Target* target, void* data) {
    SpotLamp* self = data;
    Vec4 place = {-19500.0f, 14500.0f, -15000.0f, 0.0f};        /* where the only one hangs */
    Object* before;

    if (!(target->mHit & 1)) {
        return;
    }
    TargetForget(target);
    if (!(attack->mKind & kLampWeapons) || self->mLife <= 0) {
        return;
    }
    fn_7F33B7CC(attack, target);
    if (--self->mLife > 0) {
        NoiseMake(6, &self->mTarget.mPosition, self->mMap);
        SoundPlayAt(0x1FC, &self->mTarget.mPosition, 1);
        return;
    }
    before = self->mObject;
    if ((self->mObject = ObjectNew(self->mBrokenModel, 0x11, 0)) != NULL) {
        SoundPlayAt(0x742, &self->mTarget.mPosition, 0);
        if (self->mBrokenLife > 0) {
            self->mLife = self->mBrokenLife;
        }
        if (self->mScript != 0) {
            ScriptCall(self->mScript, NULL);
        }
        self->mObject->mMatrix = before->mMatrix;
        ObjectShow(self->mObject);
        ObjectHide(before);
        ObjectFree(before);
        NewLampBurst(&place, &place, self->mMap);
        place.z += 50.0f;
        place.y += 100.0f;
        NewLampBurst(&place, &place, self->mMap);
        place.z += 100.0f;
        NewLampBurst(&place, &place, self->mMap);
    }
}

static s32 SpotLampInitTarget(SpotLamp* self, s32 map);

static s32 SpotLampInit(SpotLamp* self, s32 name, s32 map) {
    s32 values[4];
    s32 number;

    self->mColor = ScriptNumber('c', -1);
    if (ScriptFind('d') != NULL) {
        ScriptInts(ScriptMore(), values);
        self->mDirection.x = values[0];
        self->mDirection.y = values[1];
        self->mDirection.z = values[2];
        self->mDirection.w = 1.0f;
    }
    number = ScriptNumber('l', 0);
    if (number != 0) {
        self->mLights = ResourceGet(ResourceId(number, 'l'));
    } else {
        return -1;
    }
    if (ScriptFind('m') != NULL) {
        s32 whole = ScriptNextNumber();
        s32 broken = ScriptNextNumber();

        self->mModel = ResourceGet(ResourceId(whole, 'k'));
        self->mBrokenModel = ResourceGet(ResourceId(broken, 'k'));
        self->mObject = ObjectNew(self->mModel, 0x11, 0);
        ObjectShow(self->mObject);
    } else {
        return -1;
    }
    if (ScriptFind('n') != NULL) {
        self->x30_[0] = ScriptNextNumber();
        self->x30_[1] = ScriptNextNumber();
    }
    if (ScriptFind('p') != NULL) {
        ScriptInts(ScriptMore(), values);
        IntsToVec4(values, &self->mObject->mMatrix.mRow[3]);
        self->mObject->mMatrix.mRow[3].w = 1.0f;
        self->mPlace.x = values[0];
        self->mPlace.y = values[1];
        self->mPlace.z = values[2];
    }
    self->mBrokenLife = ScriptNumber('v', 0);
    self->mScript = ScriptNumber('b', 0);
    if (ScriptFind('t') != NULL) {
        ScriptInts(ScriptMore(), values);
        self->mSize.x = values[0];
        self->mSize.y = values[1];
        self->mSize.z = values[2];
    }
    self->mLength = ScriptNumber('r', 1000);
    SpotLampInitTarget(self, map);
    self->mLife = 1;
    self->mName = name;
    self->mMap = map;
    return 0;
}

static s32 SpotLampInitTarget(SpotLamp* self, s32 map) {
    Target* target = &self->mTarget;

    TargetInit(target, 0x2001001, map, 3, &self->mSize, &lbl_7F493220);
    TargetSetDamage(target, &self->mDamage, 1, gState->mLife, 0, 0, &lbl_7F493220);
    TargetSetFunc(target, SpotLampHit, self);
    TargetSetPlace(target, &self->mPlace, gCurrentMap);
    TargetAdd(target);
    return 0;
}

void* NewSpotLamp(s32 name, s32 map) {
    SpotLamp* self = ActorNew(6, 0x2000, sizeof(SpotLamp), 0);

    if (self != NULL) {
        ActorSetFuncs(self, (ActorFunc)SpotLampUpdate, (ActorFunc)SpotLampEnd);
        if (SpotLampInit(self, name, map) < 0) {
            ActorEnd(self);
            return NULL;
        }
    }
    return self;
}
