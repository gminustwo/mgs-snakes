#include "Engine/Actor.h"
#include "Engine/Light.h"
#include "Engine/Math.h"
#include "Engine/Message.h"
#include "Engine/NameHash.h"
#include "Engine/Script.h"
#include "Engine/Transform.h"
#include "Game/Body.h"
#include "Game/BoxWatch.h"
#include "Game/Control.h"
#include "Game/Effects.h"
#include "Game/GameTask.h"
#include "Game/MapBoxes.h"
#include "Game/Radar.h"

/* A figure that only plays up to eight motions one after the other where a script puts it: somebody in or at a locker, as the name of
 * its usual file of motions says. */

enum { kFigureMotions = 8, kNoMotion = 0xFF };

enum {                              /* LockerFigure.mFlags, option 's' */
    kFigureStays = 0x10,            /* after its last motion */
    kFigureOnRadar = 0x20,
    kFigureTarget = 0x40,           /* the actor that shows what happened to it (a guess) */
    kFigureRadar4 = 0x80,           /* RadarMark.xa_: its color */
    kFigureRadar5 = 0x100
};

typedef struct LockerFigure {
    Actor mActor;                   /* 0x000 */
    Body mBody;                     /* 0x030 */
    Lighting mLighting;             /* 0x05C */
    u8 x9c_[0xE0 - 0x5C - sizeof(Lighting)];
    Control mControl;               /* 0x0E0 */
    BoxWatch mWatch;                /* 0x1C0 */
    u8 x268_[0x8];
    Vec4 mStart;                    /* 0x270 */
    RadarMark mMark;                /* 0x280 */
    s32 mName;                      /* 0x2A4 */
    s32 mStep;                      /* 0x2A8  which motion it is at */
    s32 mFlags;                     /* 0x2AC */
    s32 mScript;                    /* 0x2B0  option 'e': called after the last motion */
    void* mScars;                   /* 0x2B4  fn_7F2D8CF0 */
    u8 mMotions[kFigureMotions];    /* 0x2B8  option 'l' */
    void* mMarks;                   /* 0x2C0  fn_7F22DD68 */
    u8 x2c4_[0xC];
} LockerFigure;
CHECK_OFFSETOF(LockerFigure, mControl, 0xE0);
CHECK_OFFSETOF(LockerFigure, mStart, 0x270);
CHECK_OFFSETOF(LockerFigure, mMotions, 0x2B8);
CHECK_SIZEOF(LockerFigure, 0x2D0);

static void FigureMessages(LockerFigure* self) {
    Message* message;
    s32 count = self->mControl.mMessageCount;

    message = self->mControl.mMessages;
    while (count-- > 0) {
        switch (message->mWords[0]) {
        case 12:
            ActorEnd(self);
            break;
        }
        message++;
    }
}

static void FigurePlay(LockerFigure* self, s32 motion) {
    fn_7F042C94(&self->mBody, 0, motion, 0, 0xFFFFF, 30);
}

/* It turns with its motion. */
static void FigureTurn(LockerFigure* self) {
    s32 turn = self->mBody.mMotion->x5c_;

    if (turn != 0) {
        self->mControl.mRotation.y += turn;
        self->mControl.mRotation.y &= 0xFFF;
        self->mControl.mTurn.y = self->mControl.mRotation.y;
        self->mControl.mRotation.x = self->mControl.mTurn.x = -self->mControl.mTurn.x;
        self->mBody.mMotion->x5c_ = 0;
    }
}

static void FigureUpdate(LockerFigure* self) {
    Body* body = &self->mBody;
    Control* control = &self->mControl;

    self->mControl.mStep.y = 0.0f;
    fn_7F023170(control);
    LightsAt(&control->mPosition, &self->mLighting, &self->mBody.mObject->mLights);
    TransformMake(&control->mPosition, &self->mControl.mRotation);
    fn_7F0427FC(body);
    self->mControl.mHeight = self->mBody.mMotion->mHeight;
    control->mStep.y = self->mControl.mPosition.y;
    self->mControl.mPosition.y = self->mStart.y + self->mBody.mMotion->mHeight;
    control->mStep.y = self->mControl.mPosition.y - control->mStep.y;
    if (body->mMotion->mLayers->mFlags & 1) {
        self->mStep++;
        if (self->mStep >= kFigureMotions || self->mMotions[self->mStep] == kNoMotion) {
            if (self->mScript != 0) {
                GameScriptCallInPlay(self->mScript, NULL);
            }
            if (!(self->mFlags & kFigureStays)) {
                ActorEnd(self);
            }
        } else {
            FigurePlay(self, self->mMotions[self->mStep]);
        }
    }
    FigureMessages(self);
    FigureTurn(self);
}

static void FigureEnd(LockerFigure* self) {
    fn_7F10574C(self->mControl.mMap, &self->mWatch);
    if (self->mScars != NULL) {
        ActorEndNow(self->mScars);
    }
    fn_7F042AAC(&self->mBody);
    if (self->mFlags & kFigureOnRadar) {
        RadarRemove(&self->mMark);
    }
    fn_7F023E10(&self->mControl);
}

static s32 FigureInit(LockerFigure* self, s32 name, s32 map) {
    s32 model = 0;
    s32 i;
    s32 motions;

    self->mName = name;
    self->mFlags = ScriptNumber('s', 0);
    fn_7F022FB4(&self->mControl, name, map, 0);
    fn_7F023FEC(&self->mControl);
    fn_7F024034(&self->mControl);
    self->mControl.mFlags |= 1;
    self->mControl.mFlags |= 2;
    self->mControl.mTurn.y = ScriptNumber('d', 0);
    self->mControl.mRotation.x = 0;
    self->mControl.mRotation.y = self->mControl.mTurn.y;
    self->mControl.mRotation.z = 0;
    if (ScriptFind('p') != NULL) {
        s32 at[4];

        ScriptInts(ScriptMore(), at);
        IntsToVec4(at, &self->mControl.mPosition);
    } else {
        return 0;
    }
    self->mStart = self->mControl.mPosition;
    if (ScriptFind('k') != NULL) {
        model = ScriptNextNumber();
    }
    if (ScriptFind('c') != NULL) {
        model = ScriptNextNumber();
    }
    if (ScriptFind('m') == NULL) {
        motions = NameHash("locker_cp");
    } else {
        motions = ScriptNextNumber();
    }
    if (ScriptFind('l') == NULL) {
        return 0;
    }
    for (i = 0; i < kFigureMotions; i++) {
        if (ScriptMore() != NULL) {
            self->mMotions[i] = ScriptNextNumber();
        } else {
            self->mMotions[i] = kNoMotion;
        }
    }
    if (ScriptFind('e') != NULL) {
        self->mScript = ScriptNextNumber();
    }
    self->mStep = 0;
    fn_7F04272C(&self->mBody, model, 0x1000122);
    self->mScars = fn_7F2D8CF0(self->mBody.mObject, self->mBody.mObject->mModel->mResource);
    fn_7F023E5C(&self->mControl, &self->mBody);
    fn_7F042B6C(&self->mBody, &self->mControl.mStep);
    fn_7F042C2C(&self->mBody, 0, motions, 0x20000);
    fn_7F042C94(&self->mBody, 0, self->mMotions[0], 0, 0xFFFFF, 0);
    switch (model) {
    case 0x26E012:
        BodyNothing(&self->mBody, model, 0x10);
        break;
    }
    fn_7F042B20(&self->mBody, &self->mLighting);
    fn_7F04291C(&self->mBody);
    self->mControl.mPosition.y = self->mStart.y + self->mBody.mMotion->mHeight;
    fn_7F023EA8(&self->mControl);
    TransformMake(&self->mControl.mPosition, &self->mControl.mRotation);
    TransformToObject(self->mBody.mObject);
    if (self->mFlags & kFigureOnRadar) {
        RadarAdd(&self->mMark, &self->mControl.mPosition, 0xB, self->mControl.mMapBit);
        if (self->mFlags & kFigureRadar4) {
            self->mMark.xa_ = 4;
        } else if (self->mFlags & kFigureRadar5) {
            self->mMark.xa_ = 5;
        }
    }
    if (self->mFlags & kFigureTarget) {
        ActorLink(self, self->mMarks = fn_7F22DD68(&self->mBody.mObject->mParts[12], NULL, &self->mControl));
        fn_7F22DA88(self->mMarks, 0x20000001);
    } else {
        self->mMarks = NULL;
    }
    if (ScriptFind('H') != NULL) {
        switch (ScriptNextNumber()) {
        case 1:
            ActorLink(self, HairNew(0x3BF8E, 0x2916F0, 14, &self->mBody, &lbl_7F493220, &gNoAngles, 0, 0, 0xF6172D, 1.5f));
            break;
        case 2:
            ActorLink(self, HairNew(0x3BF8E, 0x79F80D, 14, &self->mBody, &lbl_7F493220, &gNoAngles, 0, 0, 0xF6172D, 1.5f));
            break;
        }
    }
    return 1;
}

void* NewLockerFigure(s32 name, s32 map) {
    LockerFigure* self = ActorNew(6, 0x4000, sizeof(LockerFigure), 0);

    if (self != NULL) {
        ActorSetFuncs(self, (ActorFunc)FigureUpdate, (ActorFunc)FigureEnd);
        self->mActor.mFlags |= 0x80;
        self->mActor.mSibling = NULL;
        self->mActor.mOwner = NULL;
        self->mActor.mChild = NULL;
        self->mActor.mMessage = ActorDefaultMessage;
        if (!FigureInit(self, name, map)) {
            ActorEnd(self);
            return NULL;
        }
    }
    return self;
}
