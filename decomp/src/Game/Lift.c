#include "Engine/Actor.h"
#include "Engine/Light.h"
#include "Engine/Message.h"
#include "Engine/Script.h"
#include "Engine/Transform.h"
#include "Engine/Vector.h"
#include "Game/Body.h"
#include "Game/Control.h"
#include "Game/Walls.h"
#include "Sound/Voice.h"

/* A platform that goes up and down between two heights, with a floor that carries Snake. It waits for a message to its name, sends the
   names of its two ends one of its own when it leaves and when it has long been there, and tells the script about each. */

enum { kLiftIsDown = 0, kLiftRises = 1, kLiftIsUp = 2, kLiftSinks = 3 };        /* Lift.mState */

enum { kLiftArrived = 0x418B, kLiftLeaves = 0x3A02 };       /* messages to the ends */

enum {                              /* what the script is told */
    kLiftStartsUp = 0x361E, kLiftIsAtTop = 0xADBF, kLiftStartsDown = 0xF624, kLiftIsAtBottom = 0xEDB8
};

typedef struct Lift {
    ActorListEnd mActor;            /* 0x000  as much as an actor that has no owner needs */
    Control mControl;               /* 0x020 */
    u8 x100_[0xB0];
    Body mBody;                     /* 0x1B0 */
    Lighting mLight;                /* 0x1DC */
    struct MovingFloor* mFloor;     /* 0x25C */
    Vec4 mHalfSize;                 /* 0x260 */
    s32 mState;                     /* 0x270 */
    s32 mTop, mBottom;              /* 0x274 */
    s32 mSpeed;                     /* 0x27C  in a frame */
    s16 mArriveTime;                /* 0x280  frames until the end it is at is told */
    s16 mLeaveTime;                 /* 0x282  frames until it moves, -1: it does */
    s32 mTopName, mBottomName;      /* 0x284 */
    s32 mScript;                    /* 0x28C */
    s32 mName;                      /* 0x290 */
    s32 mVoice;                     /* 0x294 */
    s32 mIsCalled;                  /* 0x298  there was no voice free: again in the next frame */
    s32 x29c_;
} Lift;
CHECK_SIZEOF(Lift, 0x2A0);
CHECK_OFFSETOF(Lift, mBody, 0x1B0);

static void LiftSend(s32 to, s32 word) {
    Message message;
    s32 words[1];

    message.mTo = to;
    message.mWordCount = 1;
    message.mWords = words;
    words[0] = word;
    MessageSend(&message);
}

/* 0 or 1: it was called, -1: no */
static s32 LiftReadMessages(Lift* self) {
    Message* message;
    s32 count;

    for (count = MessagesFor(self->mName, &message); count > 0; count--, message++) {
        s32 word = message->mWords[0];

        switch (word) {
        case 0:
            return word;
        case 1:
            return word;
        }
    }
    return -1;
}

static void ScriptVecOr(char letter, s16 x, s16 y, s16 z, Vec4* to) {
    if (ScriptFind(letter) != NULL) {
        ScriptFloats3(ScriptMore(), &to->x);
    } else {
        to->x = x;
        to->y = y;
        to->z = z;
    }
}

static void LiftMoveFloor(Lift* self) {
    Ints4 a, b, c, d;

    a = b = c = d = lbl_7F493210;
    a.x = self->mControl.mPosition.x - self->mHalfSize.x;
    a.z = self->mControl.mPosition.z - self->mHalfSize.z;
    b.x = self->mControl.mPosition.x + self->mHalfSize.x;
    b.z = self->mControl.mPosition.z - self->mHalfSize.z;
    d.x = self->mControl.mPosition.x - self->mHalfSize.x;
    d.z = self->mControl.mPosition.z + self->mHalfSize.z;
    c.x = self->mControl.mPosition.x + self->mHalfSize.x;
    c.z = self->mControl.mPosition.z + self->mHalfSize.z;
    a.y = self->mControl.mPosition.y + self->mHalfSize.y + 1.0f;
    b.y = self->mControl.mPosition.y + self->mHalfSize.y + 1.0f;
    c.y = self->mControl.mPosition.y + self->mHalfSize.y + 1.0f;
    d.y = self->mControl.mPosition.y + self->mHalfSize.y + 1.0f;
    a.w = 0;
    b.w = 0;
    c.w = 0xFF;
    fn_7F10CA3C(self->mFloor, &a.x, &b.x, &c.x, &d.x);
}

static void LiftMakeFloor(Lift* self) {
    Ints4 a, b, c, d;

    a = b = c = d = lbl_7F493210;
    a.x = self->mControl.mPosition.x - self->mHalfSize.x;
    a.z = self->mControl.mPosition.z - self->mHalfSize.z;
    b.x = self->mControl.mPosition.x + self->mHalfSize.x;
    b.z = self->mControl.mPosition.z - self->mHalfSize.z;
    d.x = self->mControl.mPosition.x - self->mHalfSize.x;
    d.z = self->mControl.mPosition.z + self->mHalfSize.z;
    c.x = self->mControl.mPosition.x + self->mHalfSize.x;
    c.z = self->mControl.mPosition.z + self->mHalfSize.z;
    a.y = self->mControl.mPosition.y + self->mHalfSize.y + 1.0f;
    b.y = self->mControl.mPosition.y + self->mHalfSize.y + 1.0f;
    c.y = self->mControl.mPosition.y + self->mHalfSize.y + 1.0f;
    d.y = self->mControl.mPosition.y + self->mHalfSize.y + 1.0f;
    a.w = 0;
    b.w = 0;
    c.w = 0xFF;
    self->mFloor = fn_7F10D22C(self->mControl.mMap, &a.x, &b.x, &c.x, &d.x, 4, 0x2FC0);
}

static void ScriptTell(s32 function, s32 value) {
    ScriptArgs args;

    if (function != 0) {
        args.mCount = 1;
        args.mValues = &value;
        ScriptCall(function, &args);
    }
}

static void LiftUpdate(Lift* self) {
    Control* control = &self->mControl;
    Vec4 down;

    LightsAt(&control->mPosition, &self->mLight, &self->mBody.mObject->mLights);
    switch (self->mState) {
    case kLiftIsDown:
        if (self->mArriveTime > 0) {
            if (--self->mArriveTime == 0) {
                LiftSend(self->mBottomName, kLiftArrived);
            }
        } else if (LiftReadMessages(self) != -1 || self->mIsCalled != 0) {
            self->mVoice = fn_800501FC(0x1E3, 100, NULL, 0, 0, 0, 0x1C, 0, 1, 0);
            if ((u32)self->mVoice != 0) {
                self->mState = kLiftRises;
                LiftSend(self->mBottomName, kLiftLeaves);
                self->mArriveTime = 15;
                self->mLeaveTime = 30;
                self->mIsCalled = 0;
            } else {
                self->mIsCalled = 1;
            }
        }
        break;
    case kLiftRises:
        if (self->mLeaveTime > 0) {
            if (self->mLeaveTime == 1) {
                if (fn_80051AA0(self->mVoice) != 0) {
                    fn_80051A5C(self->mVoice);
                    ScriptTell(self->mScript, kLiftStartsUp);
                    control->mStep.y = self->mSpeed;
                    self->mLeaveTime = -1;
                }
            } else {
                self->mLeaveTime--;
            }
        } else if (control->mPosition.y >= self->mTop) {
            self->mState = kLiftIsUp;
            control->mPosition.y = self->mTop;
            control->mStep.y = 0.0f;
            ScriptTell(self->mScript, kLiftIsAtTop);
        }
        break;
    case kLiftIsUp:
        if (self->mArriveTime > 0) {
            if (--self->mArriveTime == 0) {
                LiftSend(self->mTopName, kLiftArrived);
            }
        } else if (LiftReadMessages(self) != -1 || self->mIsCalled != 0) {
            self->mVoice = fn_800501FC(0x1E3, 100, NULL, 0, 0, 0, 0x1C, 0, 1, 0);
            if ((u32)self->mVoice != 0) {
                self->mState = kLiftSinks;
                LiftSend(self->mTopName, kLiftLeaves);
                self->mArriveTime = 15;
                self->mLeaveTime = 30;
                self->mIsCalled = 0;
            } else {
                self->mIsCalled = 1;
            }
        }
        break;
    case kLiftSinks:
        if (self->mLeaveTime > 0) {
            if (self->mLeaveTime == 1) {
                if (fn_80051AA0(self->mVoice) != 0) {
                    fn_80051A5C(self->mVoice);
                    ScriptTell(self->mScript, kLiftStartsDown);
                    control->mStep.y = -self->mSpeed;
                    self->mLeaveTime = -1;
                }
            } else {
                self->mLeaveTime--;
            }
        } else if (control->mPosition.y <= self->mBottom) {
            self->mState = kLiftIsDown;
            control->mPosition.y = self->mBottom;
            control->mStep.y = 0.0f;
            ScriptTell(self->mScript, kLiftIsAtBottom);
        }
        break;
    }
    VecAdd(&control->mPosition, &control->mStep, &control->mPosition);
    LiftMoveFloor(self);
    fn_7F023170(control);
    down.x = 0.0f;
    down.y = -200.0f;
    down.z = 0.0f;
    TransformMove(&down);
    fn_7F0427FC(&self->mBody);
}

static void LiftEnd(Lift* self) {
    fn_7F10D51C(self->mFloor);
    fn_7F023E10(&self->mControl);
    fn_7F042AAC(&self->mBody);
}

static s32 LiftInit(Lift* self, s32 name, s32 map) {
    Control* control = &self->mControl;
    Body* body;

    if (fn_7F022FB4(control, name, map, 0) < 0) {
        return -1;
    }
    fn_7F023F7C(control, -1, 0, -1);
    fn_7F0242F4(control, ScriptFind('p'), ScriptFind('d'));
    control->mStep = lbl_7F493220;
    self->mBottom = control->mPosition.y;
    body = &self->mBody;
    if (ScriptFind('m') != NULL) {
        fn_7F04272C(body, ScriptNextNumber(), 2);
    }
    fn_7F042B20(body, &self->mLight);
    fn_7F042B6C(body, &self->mControl.mStep);
    self->mSpeed = ScriptNumber('v', 15);
    self->mTop = control->mPosition.y + ScriptNumber('h', 6000);
    ScriptVecOr('s', 875, 100, 750, &self->mHalfSize);
    self->mTopName = ScriptNumber('o', 0);
    self->mBottomName = ScriptNumber('u', 0);
    if (ScriptFind('e') != NULL) {
        self->mScript = ScriptValue(ScriptMore());
    }
    if (ScriptNumber('i', -1) == 0) {
        self->mState = kLiftSinks;
        self->mControl.mStep.y = -self->mSpeed;
    } else {
        self->mState = kLiftRises;
        self->mControl.mStep.y = self->mSpeed;
        control->mPosition.y = self->mTop;
    }
    LiftMakeFloor(self);
    self->mArriveTime = 15;
    self->mLeaveTime = 30;
    self->mVoice = 0;
    self->mIsCalled = 0;
    return 0;
}

/* Made by the scripts (the table at 7F46EA8C). */
void* NewLift(s32 name, s32 map) {
    Lift* self = ActorNew(6, 0x2000, sizeof(Lift), 0);

    if (self != NULL) {
        ActorSetFuncs(self, (ActorFunc)LiftUpdate, (ActorFunc)LiftEnd);
        self->mName = name;
        if (LiftInit(self, name, map) < 0) {
            ActorEnd(self);
            return NULL;
        }
    }
    return self;
}
