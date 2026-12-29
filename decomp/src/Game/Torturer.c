#include "Engine/Ease.h"
#include "Engine/Message.h"
#include "Engine/Pad.h"
#include "Engine/Script.h"
#include "Engine/Vector.h"
#include "Game/Effects.h"
#include "Game/Ground.h"
#include "Game/SoundPlace.h"
#include "Game/SpeechQueue.h"
#include "Game/Status.h"
#include "Game/Torture.h"
#include "Game/Torturer.h"

/* The one who tortures Snake (Ocelot, a guess). The script and Snake's actor tell him in messages what to do. */

enum { kTorturerName = 0x5BD605, kTortureName = 0x6C4F34 };

/* What a message to him says first, and what he sends others. The hashes of words that aren't known. */
enum {
    kSayStop = 0x2BB32F,            /* its motion begins again */
    kSayGo = 0x384B25,              /* to a point */
    kSayPhase = 0x3848E5,
    kSayTurn = 0x3BE2AE,
    kSaySpeak = 0x9930CC,           /* a line */
    kSayWork = 0xBE4C78
};

static void TorturerFrame(Torturer* self);
static void TorturerReset(Torturer* self);
static void TorturerMakeCamera(Torturer* self);
static void TorturerSetMotion(Torturer* self, s32 motion, s32 frames);
static s32 TorturerMotionDone(Torturer* self);
static void TorturerNothing(Torturer* self);
static s32 TorturerPullLever(Torturer* self, s32 time);
static s32 TorturerPushLever(Torturer* self, s32 time);
static s32 TorturerTurnSwitch(Torturer* self, s32 time);

static void TorturerUpdate(Torturer* self) {
    PadMaskOutMore(0, 0x13);
    PadMaskIn(0, 0x180);
    fn_7F04291C(&self->mBody);
    fn_7F023170(&self->mControl);
    fn_7F0429C4(&self->mBody);
    LightsAt(&self->mControl.mPosition, &self->mLighting, &self->mBody.mObject->mLights);
    self->mControl.mHeight = self->mBody.mHeight;
    if (self->mControl.mHeight < 300.0f) {
        self->mControl.mHeight = 300.0f;
    }
    TorturerFrame(self);
    if (self->x564_.y < 0 && self->mControl.mOnGround) {
        self->x564_.y = 0;
    }
    self->x564_.y -= 32;
    self->mControl.mStep.y += self->x564_.y;
}

static void TorturerEnd(Torturer* self) {
    if (self->mHair != NULL) {
        ActorEndIfAlive(self->mHair);
        self->mHair = NULL;
    }
    ActorEndIfAlive(self->x454_);
    fn_7F023E10(&self->mControl);
    fn_7F042AAC(&self->mBody);
    SpeechClear();
    fn_7F0259FC(self->mCamera);
}

static s32 TorturerReadPatrol(Patrol* patrol, s32* count, Vec4* to) {
    s32 i;
    PatrolPoint* point;

    i = *count = patrol->mCount;
    point = patrol->mPoints;
    while (--i >= 0) {
        to->x = point->x;
        to->y = point->y;
        to->z = point->z;
        to->w = point->x1e_;
        to++;
        point++;
    }
    return 0;
}

static s32 TorturerReadPoints(Torturer* self) {
    s32 which;
    Patrol* patrol;

    if (ScriptFind('r') != NULL) {
        which = ScriptValue(ScriptMore());
    } else {
        which = 0;
    }
    patrol = fn_7F039A44()->mWays->mPatrols;
    fn_7F039A44();
    patrol += which;
    if (TorturerReadPatrol(patrol, &self->mPointCount, self->mPoints) < 0) {
        return -1;
    }
    self->mGoal = self->mPoints;
    self->x560_ = 0;
    return 0;
}

static void TorturerReadLines(Torturer* self) {
    s16 voices[kTorturerLines] = {
        5117, 5118, 5119, 5123, 5124, 5125, 5126, 5127, 5128, 5129, 5130, 5131, 5132, 5133,
        5134, 5135, 5136, 5139, 5140, 5141, 5142, 5145, 5146, 5143, 5120, 5121, 5122
    };
    s32 i;
    s32* text;
    char* at;

    self->mLineCount = kTorturerLines;
    for (i = 0; i < kTorturerLines; i++) {
        self->mVoices[i] = voices[i];
    }
    if (ScriptFind('v') != NULL) {
        i = 0;
        text = self->mTexts;
        for (;;) {
            at = ScriptMore();
            if (at == NULL || i == kTorturerLines) {
                break;
            }
            *text = ScriptValue(at);
            text++;
            i++;
        }
    }
}

static void TorturerReadScripts(Torturer* self) {
    s32 i;
    s32* script;
    char* at;

    if (ScriptFind('a') != NULL) {
        i = 0;
        script = self->mScripts;
        for (;;) {
            at = ScriptMore();
            if (at == NULL || i == kTorturerScripts) {
                break;
            }
            *script = ScriptValue(at);
            script++;
            i++;
        }
    }
}

static void TorturerNoSteps(Torturer* self) {
    self->mSteps = NULL;
    self->mStepCount = 0;
    self->mStepsDone = 0;
}

static s32 TorturerInit(Torturer* self, s32 name, s32 map) {
    Control* control;
    Body* body;

    ScriptNumber('o', 0xCE5AD5);
    ScriptNumber('m', 0xF86750);
    control = &self->mControl;
    if (fn_7F022FB4(control, name, map, 0) < 0) {
        return -1;
    }
    fn_7F0242F4(control, ScriptFind('p'), ScriptFind('d'));
    fn_7F023F7C(control, control->mPosition.y, -1, -1);
    fn_7F024060(control, 4);
    body = &self->mBody;
    fn_7F04272C(body, 0xF86750, 0x122);
    BodyNothing(body, 0xF86750, 0x10);
    fn_7F042B20(body, &self->mLighting);
    fn_7F042C2C(body, 3, 0xCE5AD5, 0x20000);
    fn_7F042B6C(body, &control->mStep);
    fn_7F042C94(body, 0, 0, 0, 0xFFFFF, 0);
    fn_7F023E5C(control, body);
    self->mHair = HairNew(0xC72CB4, 0x480647, 7, body, &lbl_7F493220, &gNoAngles, 0, 0, 0x3ABD31, 1.2f);
    if (TorturerReadPoints(self) < 0) {
        return -1;
    }
    TorturerReadLines(self);
    TorturerReadScripts(self);
    TorturerNoSteps(self);
    TorturerReset(self);
    TorturerMakeCamera(self);
    return 0;
}

static void TorturerReset(Torturer* self) {
    self->x564_ = gNoAngles;
    self->mPhase = 0;
    self->mFlags = 0;
    self->mTime = 0;
    self->x678_ = -1;
    self->mEndScript = ScriptNumber('e', -1);
    self->mKind = ScriptNumber('c', 0);
    if (ScriptFind('f') != NULL && ScriptValue(ScriptMore()) != 0) {
        self->mFlags |= kTorturerPlaced;
    }
}

void* NewTorturer(s32 name, s32 map) {
    Torturer* self = ActorNew(6, 0x2000, sizeof(Torturer), 0);

    if (self == NULL) {
        return NULL;
    }
    ActorSetFuncs(self, (ActorFunc)TorturerUpdate, (ActorFunc)TorturerEnd);
    if (TorturerInit(self, name, map) < 0) {
        ActorEnd(self);
        return NULL;
    }
    gTorturer = self;
    return self;
}

static void TorturerMakeCamera(Torturer* self) {
    Camera* camera = CameraNew(0x4645C4, 0, 1, 0x80);

    self->mCamera = camera;
    if (camera != NULL) {
        CameraSetKind(camera, 1, 0x400 | kCameraEyeStays);
        CameraSetDistance(camera, 1000);
        CameraSetZoom(camera, 2.0f);
        if (SnakeStatus(0, 0x8000000000000002ULL)) {
            CameraSetBlend(camera, 0, 0, 0, 0);
        } else {
            CameraSetBlend(camera, 0, 0, 0, 0);
        }
    }
}

static void TorturerSend(s32 name, TorturerStep* step) {
    Message message;
    s32 words[2];

    message.mTo = name;
    message.mWordCount = 2;
    message.mWords = words;
    message.mWords[0] = step->mWhat;
    message.mWords[1] = step->mValue;
    MessageSend(&message);
}

/* Sends what is due. */
static void TorturerRunSteps(Torturer* self, s32 time) {
    s32 name = self->mControl.mName;

    for (;;) {
        TorturerStep* step = self->mSteps;

        if (step->mWhat == kSaySpeak && time != 0) {
            return;
        }
        if (step->mTime == time) {
            TorturerSend(name, step);
            self->mSteps++;
            self->mStepsDone++;
        } else if (step->mTime < 0 && self->mFlags & step->mFlags) {
            TorturerSend(name, step);
            self->mSteps++;
        } else {
            return;
        }
    }
}

/* He works the machine: the levers, one after the other, while he says a line at the time "when". 1: he is through. */
static s32 TorturerWork(Torturer* self, s32 time, s32 line, s32 when) {
    s32 workTime;

    if (time == 0) {
        self->mWorkTime = 0;
        self->mWorkStep = 0;
    }
    PadMaskOutMore(0, 8);
    workTime = self->mWorkTime;
    self->mWorkTime++;
    switch (self->mWorkStep) {
    case 0:
    case 1:
        if (TorturerPushLever(self, workTime)) {
            self->mWorkTime = 0;
            self->mWorkStep++;
        }
        break;
    case 2:
        if (TorturerTurnSwitch(self, workTime)) {
            self->mWorkTime = 0;
            self->mWorkStep++;
        }
        break;
    case 3:
        if (TorturerPullLever(self, workTime)) {
            self->mWorkTime = 0;
            self->mWorkStep++;
        }
        break;
    }
    if (time == when && line >= 0) {
        SpeechAddVoice(self->mVoices[line]);
        SpeechAddText(self->mTexts[line]);
    }
    if (line >= 0 && SpeechWasSaid(self->mVoices[line]) || line < 0 && time == when) {
        self->mFlags &= ~kTorturerWorks;
        PadMaskIn(0, 8);
        return 1;
    }
    return 0;
}

/* Where he stands when the scene ends. */
static void TorturerBegin(Torturer* self, s32 time) {
    if (SpeechPlays()) {
        self->x668_++;
    }
    if (self->x668_ == 0) {
        self->x668_ = 1;
    }
    self->x668_++;
    if (SpeechPlays()) {
        self->x678_++;
    }
    self->mPhase = 5;
    self->mTime = 0;
    self->mPlace.x = -3250.0f;
    self->mPlace.y = 788.0f;
    self->mPlace.z = -1125.0f;
    self->mPlaceAngles = gNoAngles;
    self->mPlaceMotion = 10;
    self->mPlaceValue = 1;
}

/* The same for the other kinds. */
static void TorturerBeginOther(Torturer* self, s32 time) {
    if (SpeechPlays()) {
        self->x668_++;
    }
    if (self->x668_ == 0) {
        self->x668_ = 1;
    }
    self->x668_++;
    if (SpeechPlays()) {
        self->x678_++;
    }
    self->mPhase = 5;
    self->mTime = 0;
    self->mPlace.x = -3250.0f;
    self->mPlace.y = 788.0f;
    self->mPlace.z = -1125.0f;
    self->mPlaceAngles = gNoAngles;
    self->mPlaceMotion = 10;
    self->mPlaceValue = 1;
}

static void TorturerPhaseBegin(Torturer* self, s32 time) {
    if (time == 0) {
        self->x668_ = 0;
        self->x68a_ = 0;
        PadSetFlags(0, kPadMasked | kPadMaskedByScript);
        PadMaskOutMore(0, 0xF810);
        PadMaskIn(0, 0x40);
    }
    switch (self->mKind) {
    case 0:
        TorturerBegin(self, time);
        break;
    default:
        TorturerBeginOther(self, time);
        break;
    }
    if (self->mFlags & 0x100) {
        TorturerStep step;

        step.mWhat = 4;
        step.mValue = 0;
        TorturerSend(kTortureName, &step);
        step.mWhat = kSayPhase;
        step.mValue = 1;
        PadOn(0);
        TorturerSend(self->mControl.mName, &step);
        self->mFlags &= ~0x100;
        PadClearFlags(0, kPadMasked | kPadMaskedByScript);
        PadMaskOut(0, kPadStart);
    }
}

static void TorturerPhaseWork(Torturer* self, s32 time) {
    self->mControl.mPosition = *self->mGoal;
    self->mControl.mPosition.y += 300.0f;
    if (gTortureKind == 1) {
        TorturerSetMotion(self, 10, 40);
    } else if (gTortureKind != 0) {
        if (self->mFlags & kTorturerWorks) {
            TorturerWork(self, time, -1, 128);
        }
    } else if (time == 0) {
        TorturerSetMotion(self, 0, 40);
    }
}

static void TorturerPhaseEnd(Torturer* self, s32 time) {
    if (time == 0) {
        SpeechClear();
        PadOff(0);
        if (self->mEndScript >= 0) {
            ScriptCall(self->mEndScript, NULL);
        }
        self->mPlaceValue = 1;
    }
}

static TorturerStep sTorturerSteps[3] = {{0, kSayGo, 2, 0}, {-1, kSayStop, 0, 1}, {-1, kSayTurn, 0, 1}};

static void TorturerPhaseSteps(Torturer* self, s32 time) {
    if (time == 0) {
        PadSetFlags(0, kPadMasked | kPadMaskedByScript);
        self->mSteps = sTorturerSteps;
        self->mStepCount = 3;
        self->mStepsDone = 0;
    }
    if (self->mStepsDone == self->mStepCount) {
        PadOn(0);
    } else {
        TorturerRunSteps(self, time);
    }
}

static void TorturerPhaseNothing(Torturer* self, s32 time) {
}

/* The picture goes dark, and when it is back he stands at his place and the torture goes on. */
static void TorturerPhasePlace(Torturer* self, s32 time) {
    if (time == 0) {
        fn_7F1F3158(1, 0, 0, 0, 0, 0, 56, -1, &self->mControl.mPosition);
        SpeechClear();
        TorturerSetMotion(self, 0, 4);
    }
    if (time == 56) {
        TorturerStep step;

        step.mWhat = 3;
        step.mValue = 0;
        TorturerSend(0xF02D84, &step);
        step.mWhat = 4;
        step.mValue = 0;
        TorturerSend(kTortureName, &step);
        step.mWhat = kSayPhase;
        step.mValue = self->mPlaceValue;
        TorturerSend(self->mControl.mName, &step);
        self->mFlags &= ~0x100;
        step.mWhat = 0x71F1;
        step.mValue = 0;
        TorturerSend(0x62FE, &step);
        self->mControl.mPosition = self->mPlace;
        self->mControl.mTurn = self->mPlaceAngles;
        TorturerSetMotion(self, self->mPlaceMotion, 4);
        PadClearFlags(0, kPadMasked | kPadMaskedByScript);
        PadMaskOut(0, kPadStart);
    }
}

static void TorturerRunPhase(Torturer* self) {
    s32 time = self->mTime;

    SpeechWasPlaying();
    self->mTime++;
    switch (self->mPhase) {
    case 0:
        TorturerPhaseBegin(self, time);
        break;
    case 1:
        TorturerPhaseWork(self, time);
        break;
    case 2:
        TorturerPhaseEnd(self, time);
        break;
    case 3:
        TorturerPhaseSteps(self, time);
        break;
    case 4:
        TorturerPhaseNothing(self, time);
        break;
    case 5:
        TorturerPhasePlace(self, time);
        break;
    }
}

static void TorturerSetMotion(Torturer* self, s32 motion, s32 frames) {
    if (self->mBody.mMotion->mLayers->mNumber != motion) {
        fn_7F042C94(&self->mBody, 0, motion, 0, 0xFFFFFF, frames);
    }
}

static s32 TorturerMotionDone(Torturer* self) {
    return (self->mBody.mMotion->mLayers->mFlags & 4) != 0;
}

static void TorturerNothing(Torturer* self) {
}

/* Three things he does at the machine; 1: that one is done. */
static s32 TorturerPullLever(Torturer* self, s32 time) {
    if (time == 0) {
        self->mControl.mTurn.y = 0;
        TorturerSetMotion(self, 8, 4);
    }
    EaseFAllBy4(&self->mControl.mPosition, self->mGoal, 3);
    if (time == 24) {
        SoundPlayFull(&self->mControl.mPosition, 0x757);
    }
    if (TorturerMotionDone(self)) {
        TorturerSetMotion(self, 0, 4);
        return 1;
    }
    return 0;
}

static s32 TorturerPushLever(Torturer* self, s32 time) {
    if (time == 0) {
        self->mControl.mTurn.y = 0;
        TorturerSetMotion(self, 9, 4);
    }
    EaseFAllBy4(&self->mControl.mPosition, self->mGoal, 3);
    if (time == 10 || time == 44) {
        SoundPlayFull(&self->mControl.mPosition, 0x758);
    }
    if (TorturerMotionDone(self)) {
        TorturerSetMotion(self, 0, 4);
        return 1;
    }
    return 0;
}

static s32 TorturerTurnSwitch(Torturer* self, s32 time) {
    if (time == 0) {
        self->mControl.mTurn.y = 0;
        TorturerSetMotion(self, 10, 4);
    }
    EaseFAllBy4(&self->mControl.mPosition, self->mGoal, 3);
    if (time == 32) {
        SoundPlayFull(&self->mControl.mPosition, 0x758);
    }
    if (TorturerMotionDone(self)) {
        TorturerSetMotion(self, 0, 4);
        return 1;
    }
    return 0;
}

static void TorturerMessages(Torturer* self) {
    Message* message;
    s32 count = MessagesFor(kTorturerName, &message);

    if (count != 0) {
        s32 i;

        for (i = count; i > 0; i--, message--) {
            s32 value;

            if (message->mWordCount < 2) {
                continue;
            }
            value = message->mWords[1];
            switch (message->mWords[0]) {
            case kSayStop:
                self->mBody.mMotion->mLayers->mNumber = -1;
                TorturerSetMotion(self, value, 4);
                break;
            case kSayGo:
                self->mGoal = &self->mPoints[value];
                TorturerSetMotion(self, 1, 4);
                self->mFlags |= kTorturerWalks;
                break;
            case kSaySpeak:
                SpeechAddVoice(self->mVoices[value]);
                SpeechAddText(self->mTexts[value]);
                break;
            case kSayTurn:
                self->mControl.mTurn.y = value;
                break;
            case kSayPhase:
                self->mPhase = value;
                self->mTime = 0;
                break;
            case kSayWork:
                self->mFlags |= kTorturerWorks;
                self->mTime = 0;
                break;
            }
        }
    }
}

/* What has come to its end in this frame. */
static void TorturerSetFlags(Torturer* self) {
    self->mFlags &= ~(kTorturerArrived | kTorturerSaid | kTorturerMoved);
    if (TorturerMotionDone(self)) {
        self->mFlags |= kTorturerMoved;
    }
    if (self->mFlags & kTorturerSpeaks && SpeechHasEnded()) {
        self->mFlags |= kTorturerSaid;
        self->mFlags &= ~kTorturerSpeaks;
    }
    if (SpeechHasBegun()) {
        TorturerNothing(self);
        self->mFlags |= kTorturerSpeaks;
    }
    if (self->mFlags & kTorturerWalks) {
        Vec4 way;
        Vec4 at;

        at = self->mControl.mPosition;
        at.y = 0.0f;
        VecSubtract(self->mGoal, &at, &way);
        self->mControl.mTurn.y = VecYaw(&way);
        if ((s32)VecLength(&way) < 128) {
            self->mFlags |= kTorturerArrived;
            self->mFlags &= ~kTorturerWalks;
            TorturerSetMotion(self, 0, 4);
        }
    }
}

static void TorturerFrame(Torturer* self) {
    fn_7F0A2920(self);
    TorturerMessages(self);
    TorturerSetFlags(self);
    TorturerRunPhase(self);
}
