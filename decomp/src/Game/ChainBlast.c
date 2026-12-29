#include "Engine/Actor.h"
#include "Engine/Matrix.h"
#include "Engine/Message.h"
#include "Engine/Script.h"
#include "Game/Body.h"
#include "Game/CloudBlast.h"
#include "Game/Control.h"
#include "Game/Effects.h"
#include "Game/Target.h"
#include "Sdk/MTX.h"
#include "Sound/Voice.h"

/* One or two things on a base that blow up when they are hit: explosions one after the other, then what is left of them and a broken base.
 * With the option "g" one that goes off takes the others with that option along. Shown broken from the beginning with "b". */

enum { kThings = 2 };

typedef struct ChainBlast {
    struct Actor* mNext;            /* 0x000  an Actor's first fields */
    u8 mActor[0x1C];
    PlaceControl mThings[kThings];  /* 0x020 */
    PlaceControl mBase;             /* 0x340 */
    PlaceControl mRemains[kThings]; /* 0x4D0  what lies there afterwards */
    Body mThingBodies[kThings];     /* 0x7F0  not there once they blew up */
    Body mBaseBody;                 /* 0x848 */
    Body mRemainBodies[kThings];    /* 0x874 */
    Lighting mThingLights[kThings]; /* 0x8CC */
    Lighting mBaseLight;            /* 0x9CC */
    Lighting mRemainLights[kThings];    /* 0xA4C */
    u8 xb4c_[4];
    Target mTargets[kThings];       /* 0xB50 */
    TargetDamage mDamages[kThings]; /* 0xCD0 */
    Message* mMessages;             /* 0xD10 */
    Vec4 mSize;                     /* 0xD14  of a target */
    s32 mName;                      /* 0xD24 */
    s32 mThingModel;                /* 0xD28 */
    s32 mBaseModel;                 /* 0xD2C */
    s32 mBrokenBaseModel;           /* 0xD30 */
    s32 mRemainModel;               /* 0xD34 */
    s32 mIsTaken;                   /* 0xD38  a message took them away without an explosion */
    s32 mIsBroken;                  /* 0xD3C  from the beginning */
    s32 mGroup;                     /* 0xD40  1: goes off with the others */
    s32 mIsSecond;                  /* 0xD44  1: another one began */
    s32 mScript;                    /* 0xD48  runs when they are gone */
    s32 mL;                         /* 0xD4C  the option "l"; not used */
    s32 mCount;                     /* 0xD50  of things, 1 or 2 */
    s32 mTime;                      /* 0xD54  frames of the explosions that are left */
    s32 mCanSpeak;                  /* 0xD58  mVoice is loaded, */
    s32 mSpeaks;                    /* 0xD5C  and was started */
    s32 mIsHit;                     /* 0xD60  they blow up as soon as the voice can begin */
    u32 mVoice;                     /* 0xD64 */
    u8 xd68_[8];
} ChainBlast;
CHECK_OFFSETOF(ChainBlast, mTargets, 0xB50);
CHECK_OFFSETOF(ChainBlast, mName, 0xD24);
CHECK_SIZEOF(ChainBlast, 0xD70);

#define PI 3.1415927f

static s8 sGroupWent;               /* one of the group went off */
static Matrix sBlast3;
static Matrix sBlast2;
static Matrix sBlast1;

static void BlastBegin(ChainBlast* self) {
    if (self->mIsSecond == 0) {
        PSMTX44Identity(&sBlast1);
        sBlast1.mRow[3].x = self->mThings[0].mControl.mPosition.x + 200.0f * RandomBothWays();
        sBlast1.mRow[3].y = self->mThings[0].mControl.mPosition.y + 750.0f;
        sBlast1.mRow[3].z = self->mThings[0].mControl.mPosition.z + 200.0f * RandomBothWays();
        NewCloudBlast(&sBlast1, 0x1949ECFA, 0x0C312EC1, 0x0CB6B0A5, 3);
        fn_7F205744(&self->mThings[0].mControl.mPosition, 3);
        if (self->mCount == 1) {
            Body* body = &self->mBaseBody;

            fn_7F042AAC(body);
            fn_7F04272C(body, self->mBrokenBaseModel, 2);
            fn_7F042B20(body, &self->mBaseLight);
            fn_7F023170(&self->mBase.mControl);
            fn_7F0427FC(body);
            self->mRemains[0].mControl.mPosition.y += 6.0f;
            if (self->mRemainBodies[0].mObject == NULL) {
                fn_7F04272C(&self->mRemainBodies[0], self->mRemainModel, 2);
                fn_7F042B20(&self->mRemainBodies[0], &self->mRemainLights[0]);
                fn_7F023170(&self->mRemains[0].mControl);
                fn_7F0427FC(&self->mRemainBodies[0]);
            }
        }
        if (self->mGroup == 1) {
            sGroupWent = 1;
        }
    }
    if (self->mScript != 0) {
        ScriptCall(self->mScript, NULL);
    }
    self->mTime = 50;
}

static void BlastReadMessages(ChainBlast* self) {
    Message* message;
    s32 i;

    if (self->mName != 0) {
        i = MessagesFor(self->mName, &self->mMessages);
        for (message = self->mMessages; i > 0; i--, message++) {
            switch (message->mWords[0]) {
            case 0:
                self->mIsTaken = 1;
                break;
            }
        }
    }
}

static void BlastHit(Target* attack, Target* target, void* data) {
    ChainBlast* self = data;

    if ((target->mHit & 1) != 0
        && (((attack->mFlags & 1) != 0 && (attack->mKind & 0x203E0) != 0) || (attack->mFlags & 4) != 0)
        && self->mTime == 0 && self->mThingBodies[0].mObject != NULL && self->mIsHit == 0) {
        self->mIsHit = 1;
        self->mVoice = fn_800501FC(180, 100, NULL, 0, 0, 0, 8, 0, 1, 0);
    }
}

static void BlastUpdate(ChainBlast* self) {
    PlaceControl* things;
    s32 i;
    Control* base;

    BlastReadMessages(self);
    if (self->mIsTaken == 1) {
        if (self->mThingBodies[0].mObject != NULL) {
            fn_7F023E10(&self->mThings[0].mControl);
            fn_7F042AAC(&self->mThingBodies[0]);
            TargetEnd(&self->mTargets[0]);
        }
        if (self->mThingBodies[1].mObject != NULL && self->mCount == 2) {
            fn_7F023E10(&self->mThings[1].mControl);
            fn_7F042AAC(&self->mThingBodies[1]);
            TargetEnd(&self->mTargets[1]);
        }
        if (self->mCount == 2) {
            for (i = 0; i < kThings; i++) {
                if (self->mRemainBodies[i].mObject == NULL) {
                    fn_7F04272C(&self->mRemainBodies[i], self->mRemainModel, 2);
                    fn_7F042B20(&self->mRemainBodies[i], &self->mRemainLights[i]);
                }
            }
        } else if (self->mRemainBodies[0].mObject == NULL) {
            fn_7F04272C(&self->mRemainBodies[0], self->mRemainModel, 2);
            fn_7F042B20(&self->mRemainBodies[0], &self->mRemainLights[0]);
        }
        if (self->mScript != 0) {
            ScriptCall(self->mScript, NULL);
        }
        self->mIsTaken = 0;
    }
    things = self->mThings;
    base = &self->mBase.mControl;
    for (i = 0; i < self->mCount; i++) {
        if (self->mThingBodies[i].mObject != NULL) {
            LightsAt(&things[i].mControl.mPosition, &self->mThingLights[i], &self->mThingBodies[i].mObject->mLights);
        }
    }
    for (i = 0; i < kThings; i++) {
        if (self->mRemainBodies[i].mObject != NULL) {
            LightsAt(&self->mRemains[i].mControl.mPosition, &self->mRemainLights[i], &self->mRemainBodies[i].mObject->mLights);
        }
    }
    for (i = 0; i < self->mCount; i++) {
        if (self->mThingBodies[i].mObject != NULL) {
            fn_7F023170(&self->mThings[i].mControl);
            fn_7F0427FC(&self->mThingBodies[i]);
        }
    }
    fn_7F023170(base);
    fn_7F0427FC(&self->mBaseBody);
    for (i = 0; i < kThings; i++) {
        if (self->mRemainBodies[i].mObject != NULL) {
            fn_7F023170(&self->mRemains[i].mControl);
            fn_7F0427FC(&self->mRemainBodies[i]);
        }
    }
    for (i = 0; i < self->mCount; i++) {
        TargetSetPlace(&self->mTargets[i], &self->mThings[i].mControl.mPosition, gCurrentMap);
    }
    if (self->mTime > 0) {
        self->mTime--;
        switch (self->mTime) {
        case 49:
            if (self->mIsSecond == 0) {
                fn_7F23ADAC(&self->mThings[0].mControl.mPosition, 1, 1000, 2000, 256, 5, 17, 2);
            }
            break;
        case 40:
            if (self->mCount == 2 || self->mIsSecond != 0) {
                s32 n = self->mIsSecond ? 0 : 1;
                Body* body = &self->mBaseBody;

                fn_7F042AAC(body);
                fn_7F04272C(body, self->mBrokenBaseModel, 2);
                fn_7F042B20(body, &self->mBaseLight);
                fn_7F023170(&self->mBase.mControl);
                fn_7F0427FC(body);
                PSMTX44Identity(&sBlast2);
                sBlast2.mRow[3].x = self->mThings[n].mControl.mPosition.x + 200.0f * RandomBothWays();
                sBlast2.mRow[3].y = self->mThings[n].mControl.mPosition.y + 450.0f;
                sBlast2.mRow[3].z = self->mThings[n].mControl.mPosition.z + 200.0f * RandomBothWays();
                NewCloudBlast(&sBlast2, 0x1E18C3F4, 0x0F1836E9, 0x14B6B0A5, 3);
                fn_7F205744(&self->mThings[n].mControl.mPosition, 3);
                fn_7F23ADAC(&self->mThings[n].mControl.mPosition, 1, 1000, 2000, 256, 5, 17, 2);
            }
            break;
        case 36:
            if (self->mCount == 2 || self->mIsSecond == 0) {
                PSMTX44Identity(&sBlast3);
                sBlast3.mRow[3].x = self->mThings[0].mControl.mPosition.x + 800.0f + 200.0f * RandomBothWays();
                sBlast3.mRow[3].y = self->mThings[0].mControl.mPosition.y + 1500.0f;
                sBlast3.mRow[3].z = self->mThings[0].mControl.mPosition.z + 200.0f * RandomBothWays();
                NewCloudBlast(&sBlast3, 0x2D28DEF0, 0x0F1864E1, 0x0A5A4C48, 0);
            }
            break;
        case 32:
            if (self->mCount == 2 || self->mIsSecond == 0) {
                Vec4 at;

                at.x = self->mThings[0].mControl.mPosition.x;
                at.y = self->mThings[0].mControl.mPosition.y + 100.0f * Random01();
                at.z = self->mThings[0].mControl.mPosition.z;
                at.w = 1.0f;
                fn_7F205744(&at, 4);
            }
            break;
        case 27:
            if (self->mCount == 2 || self->mIsSecond != 0) {
                Vec4 at;
                s32 n = self->mIsSecond ? 0 : 1;

                at.x = self->mThings[n].mControl.mPosition.x;
                at.y = self->mThings[n].mControl.mPosition.y + 100.0f * Random01();
                at.z = self->mThings[n].mControl.mPosition.z;
                at.w = 1.0f;
                fn_7F205744(&at, 4);
                if (self->mCount == 2) {
                    for (i = 0; i < kThings; i++) {
                        if (self->mRemainBodies[i].mObject == NULL) {
                            fn_7F04272C(&self->mRemainBodies[i], self->mRemainModel, 2);
                            fn_7F042B20(&self->mRemainBodies[i], &self->mRemainLights[i]);
                            fn_7F023170(&self->mRemains[i].mControl);
                            fn_7F0427FC(&self->mRemainBodies[i]);
                        }
                    }
                } else if (self->mRemainBodies[0].mObject == NULL) {
                    fn_7F04272C(&self->mRemainBodies[0], self->mRemainModel, 2);
                    fn_7F042B20(&self->mRemainBodies[0], &self->mRemainLights[0]);
                    fn_7F023170(&self->mRemains[0].mControl);
                    fn_7F0427FC(&self->mRemainBodies[0]);
                }
            }
            break;
        case 5:
            if (self->mCount == 2 || self->mIsSecond == 0) {
                fn_7F023E10(&self->mThings[0].mControl);
                fn_7F042AAC(&self->mThingBodies[0]);
                TargetEnd(&self->mTargets[0]);
            }
            break;
        case 0:
            if (self->mCount == 2 || self->mIsSecond != 0) {
                s32 n = self->mIsSecond ? 0 : 1;

                fn_7F023E10(&self->mThings[n].mControl);
                fn_7F042AAC(&self->mThingBodies[n]);
                TargetEnd(&self->mTargets[n]);
            }
            break;
        }
    }
    if (self->mGroup == 1 && sGroupWent == 1 && self->mTime == 0 && self->mThingBodies[0].mObject != NULL) {
        self->mIsSecond = 1;
        BlastBegin(self);
    }
    if (self->mIsHit == 1) {
        if (self->mVoice == 0) {
            self->mVoice = fn_800501FC(180, 100, NULL, 0, 0, 0, 8, 0, 1, 0);
        }
        if (self->mVoice != 0) {
            if (self->mCanSpeak == 0) {
                self->mCanSpeak = fn_80051AA0(self->mVoice);
            } else if (self->mSpeaks == 0) {
                fn_80051A5C(self->mVoice);
                self->mSpeaks = 1;
            } else {
                if (self->mTime == 0 && self->mThingBodies[0].mObject != NULL) {
                    BlastBegin(self);
                }
                self->mIsHit = 0;
                self->mCanSpeak = 0;
                self->mSpeaks = 0;
            }
        }
    }
}

static void BlastEnd(ChainBlast* self) {
    s32 i;

    for (i = 0; i < self->mCount; i++) {
        if (self->mThingBodies[i].mObject != NULL) {
            fn_7F023E10(&self->mThings[i].mControl);
            fn_7F042AAC(&self->mThingBodies[i]);
        }
        TargetEnd(&self->mTargets[i]);
    }
    fn_7F023E10(&self->mBase.mControl);
    fn_7F042AAC(&self->mBaseBody);
    for (i = 0; i < kThings; i++) {
        if (self->mRemainBodies[i].mObject != NULL) {
            fn_7F042AAC(&self->mRemainBodies[i]);
        }
        fn_7F023E10(&self->mRemains[i].mControl);
    }
}

static void BlastMakeTargets(ChainBlast* self, s32 map) {
    Vec4 max;
    Vec4 middle;
    s32 i;

    for (i = 0; i < self->mCount; i++) {
        Target* target;

        max.x = self->mThingBodies[i].mObject->mModel->mMax.x;
        max.y = self->mThingBodies[i].mObject->mModel->mMax.y;
        max.z = self->mThingBodies[i].mObject->mModel->mMax.z;
        max.w = 1.0f;
        self->mSize.x = self->mThingBodies[i].mObject->mModel->mMin.x;
        self->mSize.y = self->mThingBodies[i].mObject->mModel->mMin.y;
        self->mSize.z = self->mThingBodies[i].mObject->mModel->mMin.z;
        self->mSize.w = 1.0f;
        middle.x = self->mThingBodies[i].mObject->mModel->mMin.x;
        middle.y = self->mThingBodies[i].mObject->mModel->mMin.y;
        middle.z = self->mThingBodies[i].mObject->mModel->mMin.z;
        middle.w = 1.0f;
        PSVEC4Subtract(&max, &self->mSize, &self->mSize);
        PSVEC4Scale(&self->mSize, &self->mSize, 0.5f);
        PSVEC4Add(&middle, &max, &middle);
        PSVEC4Scale(&middle, &middle, 0.5f);
        target = &self->mTargets[i];
        TargetInit(target, 0x1015, map, 3, &self->mSize, &middle);
        TargetSetDamage(target, &self->mDamages[i], 1, 0xFFFF, 20, 0, &lbl_7F493220);
        TargetAdd(target);
        TargetSetFunc(target, BlastHit, self);
    }
}

static s32 BlastInit(ChainBlast* self, u32 name, s32 map) {
    Control* base;
    PlaceControl* things;
    PlaceControl* remains;
    s32 i;
    Body* body;
    Vec4 place;
    s32 values[4];

    self->mCount = ScriptNumber('n', 1);
    sGroupWent = 0;
    self->mGroup = ScriptNumber('g', 0);
    base = &self->mBase.mControl;
    if (fn_7F022FB4(base, name, map, 0) < 0) {
        return -1;
    }
    fn_7F023F7C(base, -1, 0, -1);
    base->mFlags &= ~3;
    base->x30_ = 0;
    things = self->mThings;
    for (i = 0; i < self->mCount; i++) {
        if (fn_7F022FB4(&things[i].mControl, name, map, 0) < 0) {
            return -1;
        }
        fn_7F023F7C(&things[i].mControl, -1, -2, -1);
        things[i].mControl.mFlags |= 3;
        things[i].mControl.x30_ = 0;
    }
    remains = self->mRemains;
    for (i = 0; i < self->mCount; i++) {
        if (fn_7F022FB4(&remains[i].mControl, name, map, 0) < 0) {
            return -1;
        }
        fn_7F023F7C(&remains[i].mControl, -1, -2, -1);
        remains[i].mControl.mFlags |= 3;
        remains[i].mControl.x30_ = 0;
    }
    values[3] = 1;
    if (ScriptFind('p') != NULL) {
        ScriptNextVector(values);
        IntsToVec4(values, &place);
        IntsToVec4(values, &base->mPosition);
    }
    if (ScriptFind('x') != NULL) {
        ScriptNextVector(values);
        IntsToVec4(values, &things[0].mControl.mPosition);
    } else {
        f32 angle, way;
        s32 distance;

        things[0].mControl.mPosition.x = base->mPosition.x - 800.0f;
        things[0].mControl.mPosition.y = base->mPosition.y;
        things[0].mControl.mPosition.z = base->mPosition.z;
        things[0].mControl.mPosition.w = base->mPosition.w;
        things[1].mControl.mPosition.x = base->mPosition.x + 800.0f;
        things[1].mControl.mPosition.y = base->mPosition.y;
        things[1].mControl.mPosition.z = base->mPosition.z;
        things[1].mControl.mPosition.w = base->mPosition.w;
        way = RandomBothWays();
        angle = PI * way;
        distance = 1200.0f * Random01() + 700.0f;
        remains[1].mControl.mPosition.x = distance * cosf(angle) + things[1].mControl.mPosition.x;
        remains[1].mControl.mPosition.y = 12.0f + things[1].mControl.mPosition.y;
        remains[1].mControl.mPosition.z = distance * sinf(angle) + things[1].mControl.mPosition.z;
        remains[1].mControl.mPosition.w = things[1].mControl.mPosition.w;
        remains[1].mControl.mRotation.y = 2048.0f * -way + 512.0f;
        remains[1].mControl.mTurn = remains[1].mControl.mRotation;
    }
    {
        f32 way = RandomBothWays();
        f32 angle = PI * way;
        s32 distance = 1200.0f * Random01() + 700.0f;

        remains[0].mControl.mPosition.x = distance * cosf(angle) + things[0].mControl.mPosition.x;
        remains[0].mControl.mPosition.y = 6.0f + things[0].mControl.mPosition.y;
        remains[0].mControl.mPosition.z = distance * sinf(angle) + things[0].mControl.mPosition.z;
        remains[0].mControl.mPosition.w = things[0].mControl.mPosition.w;
        remains[0].mControl.mRotation.y = 2048.0f * -way + 512.0f;
        remains[0].mControl.mTurn = remains[0].mControl.mRotation;
    }
    if (ScriptFind('d') != NULL) {
        ScriptInts(ScriptMore(), values);
        base->mRotation.x = values[0];
        base->mRotation.y = values[1];
        base->mRotation.z = values[2];
        base->mTurn = base->mRotation;
    }
    for (i = 0; i < self->mCount; i++) {
        things[i].mControl.mRotation.y = 4096.0f * Random01();
        things[i].mControl.mTurn = things[i].mControl.mRotation;
    }
    if (ScriptFind('m') == NULL) {
        return -1;
    }
    self->mThingModel = ScriptNextNumber();
    self->mBaseModel = ScriptNextNumber();
    self->mBrokenBaseModel = ScriptNextNumber();
    self->mRemainModel = ScriptNextNumber();
    base->mStep = lbl_7F493220;
    self->mScript = ScriptNumber('e', 0);
    self->mIsBroken = ScriptNumber('b', 0);
    body = &self->mBaseBody;
    if (self->mIsBroken == 0) {
        fn_7F04272C(body, self->mBaseModel, 0x19);
        for (i = 0; i < self->mCount; i++) {
            fn_7F04272C(&self->mThingBodies[i], self->mThingModel, 2);
            fn_7F042B20(&self->mThingBodies[i], &self->mThingLights[i]);
        }
    } else {
        fn_7F04272C(body, self->mBrokenBaseModel, 2);
    }
    fn_7F042B20(body, &self->mBaseLight);
    BlastMakeTargets(self, map);
    self->mL = ScriptNumber('l', 3);
    self->mIsHit = 0;
    self->mVoice = 0;
    self->mCanSpeak = 0;
    self->mSpeaks = 0;
    return 0;
}

void* NewChainBlast(s32 name, s32 map) {
    ChainBlast* self = ActorNew(6, 0x2000, sizeof(ChainBlast), 0);

    if (self != NULL) {
        ActorSetFuncs(self, (ActorFunc)BlastUpdate, (ActorFunc)BlastEnd);
        if (BlastInit(self, name, map) < 0) {
            ActorEnd(self);
            return NULL;
        }
        self->mName = name;
    }
    return self;
}
