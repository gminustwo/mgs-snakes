#include "Engine/GameState.h"
#include "Engine/Message.h"
#include "Engine/Script.h"
#include "Engine/Transform.h"
#include "Game/Effects.h"
#include "Game/Ground.h"
#include "Game/MerylAlly.h"
#include "Game/Walker.h"

/* The actor of a figure in a scene: made from a script's options. Game/Walker.h tells more. */

enum {                              /* messages, by their first word */
    kMessageGo = 1,
    kMessageSoundsOn = 0x2761,
    kMessageSoundsOff = 0xED7F
};

enum { kPartHand = 13, kPartHead = 12 };        /* guesses */

static u16 sWaits[8] = {kWaitForMotion, 30, 60, 120, 180, kWaitForVoice, kWaitForMessage, 30000};

static void WalkerReadMessages(Walker* self) {
    Message* message;
    s32 count;

    self->mControl.mMessageCount = MessagesFor(self->mControl.mName, &self->mControl.mMessages);
    message = self->mControl.mMessages;
    for (count = self->mControl.mMessageCount; count > 0; count--, message++) {
        switch (message->mWords[0]) {
        case kMessageSoundsOn:
            self->mHasSounds = 1;
            break;
        case kMessageSoundsOff:
            self->mHasSounds = 0;
            break;
        case kMessageGo:
            ActorEnd(self);
            break;
        }
    }
}

static void WalkerUpdate(Walker* self) {
    Control* control = &self->mControl;
    s32 turn;

    WalkerReadMessages(self);
    fn_7F04291C(&self->mBody);
    self->mControl.mHeight = self->mBody.mHeight;
    self->mControl.mStep.y = -32.0f;
    fn_7F023170(control);
    fn_7F0429C4(&self->mBody);
    WalkerFrame(self);
    turn = self->mBody.mMotion->x5c_;
    if (turn != 0) {
        self->mControl.mRotation.y += turn;
        self->mControl.mRotation.y &= 0xFFF;
        self->mControl.mTurn.y = self->mControl.mRotation.y;
        if (turn > 0x400 || turn < -0x400) {
            self->mControl.mRotation.x = self->mControl.mTurn.x = -self->mControl.mTurn.x;
        }
        self->mBody.mMotion->x5c_ = 0;
    }
    if (self->mFlags & kWalkerHasThing) {
        Vec4 at = {-95.0f, 60.0f, -30.0f, 0.0f};

        TransformSet(&self->mBody.mObject->mParts[kPartHand].mMatrix);
        TransformMove(&at);
        TransformToObject(self->mThing.mObject);
    }
    LightsAt(&control->mPosition, &self->mLight, &self->mBody.mObject->mLights);
}

/* The points of a patrol of the map. */
static s32 WalkerTakeRoute(Walker* self) {
    Patrol* patrol = fn_7F039A44()->mWays->mPatrols;
    PatrolPoint* point;
    s32 i;

    patrol += self->mRoutes[self->mRoute];
    self->mPointCount = patrol->mCount;
    if (self->mPointCount <= 0) {
        return -1;
    }
    point = patrol->mPoints;
    for (i = 0; i < self->mPointCount; i++, point++) {
        self->mPoints[i].x = point->x;
        self->mPoints[i].y = point->y;
        self->mPoints[i].z = point->z;
        self->mPoints[i].w = point->mCommand;
    }
    return 0;
}

static s32 WalkerReadRoutes(Walker* self) {
    char* at;

    self->mRoutes[0] = 0;
    self->mRoute = 0;
    at = ScriptFind('r');
    if (at != NULL) {
        if (ScriptReadBytes(at, self->mRoutes) >= 4) {
            return -1;
        }
    }
    return 0;
}

static void WalkerInitControl(Control* control, s32 name) {
    fn_7F022FB4(control, name, 0, 0);
    fn_7F023F7C(control, 1200, 450, 500);
    fn_7F023FEC(control);
    fn_7F024034(control);
    fn_7F023FDC(control);
    fn_7F023FCC(control);
    control->x9c_ |= 0x20;
    control->mFlags |= 4;
    control->xb4_ |= 0x2000000;
    fn_7F024060(control, 4);
}

static void WalkerInitBody(Body* body, s32 model, s32 motions, Control* control, Lighting* light) {
    fn_7F04272C(body, model, 0x122);
    fn_7F042B20(body, light);
    fn_7F042C2C(body, 2, motions, 0x20000);
    fn_7F042B6C(body, &control->mStep);
    fn_7F042C94(body, 0, 0, 0, 0xFFFFF, 0);
    fn_7F023E5C(control, body);
}

/* The option "H" */
enum { kHairMeryl = 1, kHairMeryl2 = 2, kHairNone = 3, kHairOtacon = 4 };

static s32 WalkerInitFigure(Walker* self, s32 name) {
    Control* control;
    Body* thing;
    char* at;
    s32 model, motions;
    s32 i;

    self->mFlags = 0;
    at = ScriptFind('m');
    if (at == NULL) {
        return -1;
    }
    model = ScriptValue(at);
    at = ScriptFind('o');
    if (at == NULL) {
        return -1;
    }
    motions = ScriptValue(at);
    control = &self->mControl;
    WalkerInitControl(control, name);
    RadarAdd(&self->mMark, &self->mControl.mPosition, 11, self->mControl.mMapBit);
    self->mMark.xa_ = 5;
    fn_7F0242F4(control, ScriptFind('p'), ScriptFind('d'));
    fn_7F024060(control, 3);
    control->x40_ = 0;
    self->mFlags |= kWalkerHasControl;
    WalkerInitBody(&self->mBody, model, motions, control, &self->mLight);
    if (ScriptFind('H') != NULL) {
        switch (ScriptNextNumber()) {
        case kHairMeryl:
            ActorLink(self, HairNew(0x3BF8E, 0x2916F0, 14, &self->mBody, &lbl_7F493220, &gNoAngles, 0, 0, 0xF6172D, 1.5f));
            break;
        case kHairMeryl2:
            ActorLink(self, HairNew(0x3BF8E, 0x79F80D, 14, &self->mBody, &lbl_7F493220, &gNoAngles, 0, 0, 0xF6172D, 1.5f));
            break;
        case kHairNone:
            break;
        case kHairOtacon:
            ActorLink(self, HairNew(0xFBF96F, 0x29275E, 10, &self->mBody, &lbl_7F493220, &gNoAngles, 0, 0, 0xD61834, 1.6f));
            break;
        }
    }
    self->mFlags |= kWalkerHasBody;
    self->xa0c_ = -1;
    at = ScriptFind('s');
    if (at != NULL) {
        self->mTexts[0] = ScriptValue(at);
        for (i = 1; (at = ScriptMore()) != NULL; i++) {
            if (i >= kWalkerLines) {
                return -1;
            }
            self->mTexts[i] = ScriptValue(at);
        }
    } else {
        for (i = 0; i < kWalkerLines; i++) {
            self->mTexts[i] = 0;
        }
    }
    at = ScriptFind('t');
    if (at != NULL) {
        self->mVoices[0] = ScriptValue(at);
        for (i = 1; (at = ScriptMore()) != NULL; i++) {
            if (i >= kWalkerLines) {
                return -1;
            }
            self->mVoices[i] = ScriptValue(at);
        }
    } else {
        for (i = 0; i < kWalkerLines; i++) {
            self->mVoices[i] = 0;
        }
    }
    self->x9c8_ = 1;
    at = ScriptFind('b');
    if (at != NULL) {
        self->x9c8_ = ScriptValue(at);
    }
    if (ScriptFind('B') != NULL) {
        s32 mark = ScriptNextNumber();

        self->mWounds = fn_7F2D8CF0(self->mBody.mObject, mark);
    } else {
        self->mWounds = NULL;
    }
    self->xaa4_ = ScriptNumber('S', 0);
    if (self->xaa4_) {
        ActorLink(self, fn_7F1F6378(&self->mBody, &self->mControl));
    }
    at = ScriptFind('w');
    if (at == NULL) {
        return 0;
    }
    model = ScriptValue(at);
    thing = &self->mThing;
    fn_7F04272C(thing, model, 0x12);
    fn_7F042B20(thing, &self->mLight);
    ObjectAttach(self->mBody.mObject, self->mThing.mObject);
    self->mFlags |= kWalkerHasThing;
    return 0;
}

static s32 WalkerReadWaits(Walker* self) {
    char* at;
    s32 i;

    for (i = 0; i < 8; i++) {
        self->mWaits[i] = sWaits[i];
    }
    at = ScriptFind('f');
    if (at != NULL) {
        ScriptReadShortList(at, (s16*)&self->mWaits[1]);
    }
    for (i = 0; i < 4; i++) {
    }
    for (i = 0; i < 4; i++) {
        self->mYaws[i] = i << 10;
    }
    at = ScriptFind('v');
    if (at != NULL) {
        ScriptReadShortList(at, (s16*)self->mYaws);
    }
    return 0;
}

static s32 WalkerReadSounds(char* at, Walker* self) {
    s16 words[3];

    while ((at = ScriptMore()) != NULL) {
        WalkerSounds* list;

        ScriptShorts(at, words);
        list = &self->mSounds[words[0]];
        if (list->mCount >= kWalkerSounds) {
            return -1;
        }
        list->mSounds[list->mCount].mFrame = words[1];
        list->mSounds[list->mCount].mSound = words[2] & 0xFF;
        list->mSounds[list->mCount].mKind = words[2] >> 8 & 3;
        list->mSounds[list->mCount].mDust = words[2] >> 10 & 3;
        list->mCount++;
    }
    return 0;
}

static s32 WalkerReadScripts(Walker* self) {
    char* at;
    s32 i;

    for (i = 0; i < kWalkerScripts; i++) {
        self->mScripts[i] = -1;
    }
    i = 0;
    at = ScriptFind('a');
    if (at != NULL) {
        while (at != NULL) {
            if (i >= kWalkerScripts) {
                return -1;
            }
            self->mScripts[i] = ScriptValue(at);
            at = ScriptMore();
            i++;
        }
    }
    return i;
}

static s32 WalkerReadCounts(Walker* self) {
    char* at;
    s32 i;

    for (i = 0; i < kWalkerCounts; i++) {
        self->mCounts[i] = 0;
    }
    i = 0;
    at = ScriptFind('n');
    if (at != NULL) {
        while (at != NULL) {
            if (i >= kWalkerCounts) {
                return -1;
            }
            self->mCounts[i] = ScriptValue(at);
            at = ScriptMore();
            i++;
        }
    }
    return i;
}

static s32 WalkerInitSounds(Walker* self) {
    char* at;
    s32 i;

    for (i = 0; i < kWalkerMotions; i++) {
        self->mSounds[i].mCount = 0;
    }
    at = ScriptFind('x');
    if (at != NULL) {
        s32 result;

        return (result = WalkerReadSounds(at, self)) < 0 ? -1 : result;
    }
    return 0;
}

static s32 WalkerReadPoints(char* at, Walker* self) {
    u32 count = 0;
    s32 result = 0;

    while ((at = ScriptMore()) != NULL) {
        ScriptFloats4(at, &self->mPoints[count].x);
        if (count >= kWalkerPoints) {           /* after the damage is done */
            result = -1;
            break;
        }
        count++;
    }
    self->mPointCount = count;
    return result;
}

static s32 WalkerInitPoints(Walker* self) {
    s32 result = 0;
    char* at = ScriptFind('R');

    if (at != NULL) {
        result = WalkerReadPoints(at, self);
    }
    return result;
}

static void WalkerEnd(Walker* self) {
    s32 script;

    if (!ActorIsEndedByLevel(self) && self->mWounds != NULL) {
        ActorEndNow(self->mWounds);
    }
    if (self->mFlags & kWalkerHasControl) {
        fn_7F023E10(&self->mControl);
    }
    if (self->mFlags & kWalkerHasBody) {
        fn_7F042AAC(&self->mBody);
    }
    if (self->mFlags & kWalkerHasThing) {
        fn_7F042AAC(&self->mThing);
    }
    if (self->mFlags & kWalkerHasX9e8) {
        ActorEndIfAlive(self->x9e8_);
    }
    if (self->mFlags & kWalkerHasX474) {
        ActorEndIfAlive(self->x474_);
    }
    script = self->mEndScript;
    fn_7F1F5558(self->mDustActor);
    RadarRemove(&self->mMark);
    if (script >= 0) {
        ScriptCall(script, NULL);
    }
    if (self->mGear != NULL) {
        ActorEndIfAlive(self->mGear);
    }
}

/* The first point's action, or it stands. */
static void WalkerInitMotion(Walker* self) {
    s32 command = (s32)self->mPoints[0].w & 0x1F;

    if (command > 0 && command < kCommandLine) {
        fn_7F042C94(&self->mBody, 0, command + 1, 0, 0, 0);
        self->mMotion = command + 1;
        self->mAction = command;
        self->mWait = 1;
        WalkerStartActing(self);
    } else {
        fn_7F042C94(&self->mBody, 0, 0, 0, 0, 0);
    }
    self->mControl.mHeight = self->mBody.mHeight;
}

void* WalkerGear(Body* body, s32 who) {
    void* gear = NULL;

    switch (who) {
    case 0:
        gear = MerylGear(body);
        break;
    }
    return gear;
}

static s32 WalkerInit(Walker* self, s32 name, s32 map) {
    char* at;

    if (WalkerInitFigure(self, name) < 0) {
        return -1;
    }
    if (WalkerReadRoutes(self) < 0) {
        return -1;
    }
    if (WalkerTakeRoute(self) < 0) {
        return -1;
    }
    if (WalkerReadWaits(self) < 0) {
        return -1;
    }
    if (WalkerInitSounds(self) < 0) {
        return -1;
    }
    if (WalkerReadScripts(self) < 0) {
        return -1;
    }
    if (WalkerReadCounts(self) < 0) {
        return -1;
    }
    if (ScriptFind('e') != NULL) {
        self->mEndScript = ScriptValue(ScriptMore());
    } else {
        self->mEndScript = -1;
    }
    self->xa78_ = 0;
    if (ScriptFind('z') != NULL) {
        self->xa78_ = ScriptValue(ScriptMore());
    }
    at = ScriptFind('k');
    if (at != NULL) {
        self->mBreathPart = ScriptValue(at);
    } else {
        self->mBreathPart = kPartHead;
    }
    at = ScriptFind('h');
    if (at != NULL) {
        self->mBreathTime = ScriptValue(at);
    } else {
        self->mBreathTime = 0;
    }
    at = ScriptFind('i');
    if (at != NULL) {
        self->mRunMotion = ScriptValue(at);
    } else {
        self->mRunMotion = -1;
    }
    if (ScriptFind('j') != NULL) {
        self->mFlags |= kWalkerRaisesDust;
        ActorLink(self, self->mDustActor = fn_7F1F5448(&self->mBody, &self->mControl, &self->mDust, 0));
    }
    at = ScriptFind('y');
    if (at != NULL) {
        s32 kind = ScriptValue(at);

        if (self->mDustActor != NULL) {
            fn_7F1F5544(self->mDustActor, kind);
        }
    }
    at = ScriptFind('u');
    if (at != NULL) {
        self->mFastMotion = ScriptValue(at);
    } else {
        self->mFastMotion = -1;
    }
    at = ScriptFind('q');
    if (at != NULL) {
        self->mGear = WalkerGear(&self->mBody, ScriptValue(at));
    }
    WalkerInitPoints(self);
    self->mDust = 0;
    self->mHasSounds = 1;
    self->xa18_ = 0;
    self->xa14_ = 0;
    self->mIsRunning = 0;
    self->x7e0_ = 0;
    self->x7e4_ = 0;
    self->mState = kWalkerStands;
    self->mPoint = 0;
    self->mGoal = self->mPoints[0];
    self->mGoalPlace = fn_7F1025F8(self->mControl.mMap, &self->mGoal, -1);
    self->mGoalMap = gCurrentMap;
    self->mControl.mPosition = self->mPoints[0];
    self->x764_ = self->mPoints[0];
    self->x788_ = gCurrentMap;
    self->x784_ = fn_7F1025F8(self->mControl.mMap, &self->mControl.mPosition, -1);
    self->x78c_ = self->x7a0_ = self->x784_;
    self->x7a4_ = self->x764_;
    self->mControl.mTurn.y = self->mControl.mRotation.y = self->mYaws[((s32)self->x764_.w & 0x300) >> 8];
    WalkerInitMotion(self);
    return 0;
}

void* NewWalker(s32 name, s32 map) {
    Walker* self = ActorNew(4, 0x2000, sizeof(Walker), 0);

    if (self != NULL) {
        ActorSetFuncs(self, (ActorFunc)WalkerUpdate, (ActorFunc)WalkerEnd);
        self->mActor.mFlags |= 0x80;
        self->mActor.mSibling = NULL;
        self->mActor.mOwner = NULL;
        self->mActor.mChild = NULL;
        self->mActor.mMessage = ActorDefaultMessage;
        if (WalkerInit(self, name, map) < 0) {
            ActorEnd(self);
            return NULL;
        }
        if (gState->x15b0_ == 20) {
            Vec4 at;

            at.x = 0.0f;
            at.y = -30.0f;
            at.z = 130.0f;
            at.w = 1.0f;
            fn_7F2C5C9C(self, 0x69F7B4, &self->mBody, kPartHead, &at, 0x7C, 0);
        }
    }
    return self;
}
