#include "Engine/Actor.h"
#include "Engine/Light.h"
#include "Engine/Pad.h"
#include "Engine/Script.h"
#include "Engine/Vector.h"
#include "Game/Body.h"
#include "Game/CaveWay.h"
#include "Game/Control.h"
#include "Game/Effects.h"
#include "Game/GlassObject.h"
#include "Game/Ground.h"
#include "Game/HitEffects.h"
#include "Game/OtaconVisit.h"
#include "Game/Radar.h"
#include "Game/SoundPlace.h"
#include "Game/SpeechQueue.h"

/* Otacon comes to Snake, says something and goes again, behind his optical camouflage or out of it. */

enum { kVisitGoes, kVisitMeets };   /* OtaconVisit.mScene */

typedef struct OtaconVisit {
    Actor mActor;                   /* 0x000 */
    Control mControl;               /* 0x030 */
    u8 x110_[0xB0];                 /* 0x110  goes with the control */
    Body mBody;                     /* 0x1C0 */
    u8 x1ec_[0xBC];
    Angles mTurns[64];              /* 0x2A8  of his bones; how many is a guess */
    Lighting mLighting;             /* 0x4A8 */
    void* x528_;                    /* 0x528  an actor that ends with him, never set here */
    void* mCamouflage;              /* 0x52C  or NULL */
    s32 mName;                      /* 0x530  option 'b', -1 */
    RadarMark mMark;                /* 0x534 */
    s32 x558_;                      /* 0x558  1: he is seen (a guess) */
    s32 mMotion;                    /* 0x55C */
    s32 x560_;
    f32 mFall;                      /* 0x564 */
    u8 x568_[8];
    CaveWay mWay;                   /* 0x570 */
    s32 mScene;                     /* 0x5A0  option 'c' */
    s32 mStep;                      /* 0x5A4 */
    s32 mTime;                      /* 0x5A8  in this step */
    void* mHair;                    /* 0x5AC */
    s32 mVoices[3];                 /* 0x5B0 */
    s32 mTexts[3];                  /* 0x5BC  option 'v' */
    s32 mScripts[3];                /* 0x5C8  option 'r': at the end, at the start, on his way */
    u8 x5d4_[0xC];
} OtaconVisit;
CHECK_SIZEOF(OtaconVisit, 0x5E0);
CHECK_OFFSETOF(OtaconVisit, mLighting, 0x4A8);
CHECK_OFFSETOF(OtaconVisit, mWay, 0x570);

enum { kPadsHeld = 0x103 };         /* Pad.mFlags: Snake stands still meanwhile */


static void VisitPlay(OtaconVisit* self, s32 motion, s32 frames);

static void VisitGo(OtaconVisit* self, s32 time) {
    Vec4 left;
    Vec4 here;
    Vec4 snake;
    Vec4 way;
    s32 i;

    switch (self->mStep) {
    case 0:
        if (time == 0) {
            self->mCamouflage = fn_7F2D02B8(self->mBody.mObject, 0);
            VisitPlay(self, 1, 0);
        }
        if (time == 128) {
            self->mStep++;
            self->mTime = 0;
        }
        break;
    case 1:
        self->mWay.mHere = fn_7F1025F8(self->mControl.mMapBit, &self->mControl.mPosition, self->mWay.mHere);
        CaveWayTurn(&self->mWay, &self->mControl);
        if (CaveWayLeft(&self->mWay, &self->mControl.mPosition) < 250) {
            VisitPlay(self, 0, 4);
            self->mControl.mTurn.y = -0x400;
            SpeechAddVoice(self->mVoices[0]);
            SpeechAddText(self->mTexts[0]);
            self->mStep++;
            self->mTime = 0;
        }
        break;
    case 2:
        SpeechUpdate();
        if (!SpeechPlays()) {
            VecSubtract(&self->mControl.mPosition, &gSnakePosition, &way);
            gSnakeControl->mTurn.y = VecYaw(&way);
            ScriptCall(self->mScripts[0], NULL);
            ActorEnd(self);
        }
        break;
    case 3:
        if (time == 32) {
            if (self->mCamouflage != NULL) {
                ActorEndIfAlive(self->mCamouflage);
            }
            self->mCamouflage = NULL;
            SoundPlayAt(0x7CF, &self->mControl.mPosition, 1);
            self->x558_ |= 1;
        }
        if (time == 128) {
            ScriptCall(self->mScripts[2], NULL);
            for (i = 0; i < 4; i++) {
                gPads[i].mFlags &= ~kPadsHeld;
            }
            self->mStep++;
            self->mTime = 0;
        }
        break;
    case 4:
        here = self->mControl.mPosition;
        here.y = 0.0f;
        snake = gSnakePosition;
        snake.y = 0.0f;
        VecSubtract(&here, &snake, &left);
        if ((s32)VecLength(&left) < 1500) {
            VecSubtract(&self->mControl.mPosition, &gSnakePosition, &left);
            gSnakeControl->mTurn.y = VecYaw(&left);
            ScriptCall(self->mScripts[2], NULL);
            ScriptCall(self->mScripts[0], NULL);
            ActorEnd(self);
        }
        break;
    }
}

static void VisitPlay(OtaconVisit* self, s32 motion, s32 frames) {
    self->mMotion = motion;
    fn_7F042C94(&self->mBody, 0, motion, 0, 0xFFFFFF, frames);
}

static void VisitMeet(OtaconVisit* self, s32 time) {
    Control* control = &self->mControl;
    s32 i;

    switch (self->mStep) {
    case 0:
        SpeechUpdate();
        if (time == 0) {
            self->x558_ |= 1;
            ScriptCall(self->mScripts[1], NULL);
            VisitPlay(self, 1, 0);
            SpeechAddVoice(self->mVoices[1]);
            SpeechAddText(self->mTexts[1]);
        }
        for (i = 0; i < 4; i++) {
            gPads[i].mFlags |= kPadsHeld;
        }
        if (!SpeechPlays()) {
            for (i = 0; i < 4; i++) {
                gPads[i].mFlags &= ~kPadsHeld;
            }
            VisitPlay(self, 0, 4);
            self->mStep++;
            self->mTime = 0;
        }
        break;
    case 1:
        SpeechUpdate();
        if (time == 64) {
            SpeechAddVoice(self->mVoices[2]);
            SpeechAddText(self->mTexts[2]);
        }
        if (time == 192) {
            self->mCamouflage = fn_7F2D02B8(self->mBody.mObject, 0);
            fn_7F024060(control, 0);
            SoundPlayAt(0x7CF, &self->mControl.mPosition, 1);
            VisitPlay(self, 1, 0);
        }
        if (time == 230) {
            ScriptCall(self->mScripts[2], NULL);
        }
        self->mWay.mHere = fn_7F1025F8(self->mControl.mMapBit, &self->mControl.mPosition, self->mWay.mHere);
        CaveWayTurn(&self->mWay, &self->mControl);
        if (CaveWayLeft(&self->mWay, &self->mControl.mPosition) < 250) {
            VisitPlay(self, 1, 4);
            self->mStep++;
            self->mTime = 0;
        }
        break;
    case 2:
        if (time == 0) {
            self->mBody.mObject->mFlags |= 0x3000;
        }
        if (time == 64) {
            gOtaconLeft = 1;
            ScriptCall(self->mScripts[0], NULL);
            ActorEnd(self);
        }
        break;
    }
}

static void VisitStepSounds(OtaconVisit* self) {
    MaterialSound sound;
    s32 number = 0;
    Motion* motion = self->mBody.mMotion;
    MotionLayer* layer = motion->mLayers;

    if (layer->mNumber == 1 && (layer->mFrame == 0 || layer->mFrame == 22)) {
        number = 2;
    }
    if (number != 0) {
        fn_7F114248(&sound, number, 1, motion->mStepSounds[0], motion->mStepSounds[1]);
        if (sound.mSound != 0) {
            number = sound.mSound;
        }
        if (number != 0xFFFF) {
            SoundPlayAt(number, &self->mControl.mPosition, 1);
        }
    }
}

static void VisitUpdate(OtaconVisit* self) {
    s32 time;

    fn_7F04291C(&self->mBody);
    fn_7F023170(&self->mControl);
    fn_7F0429C4(&self->mBody);
    LightsAt(&self->mControl.mPosition, &self->mLighting, &self->mBody.mObject->mLights);
    self->mControl.mHeight = self->mBody.mHeight;
    time = self->mTime++;
    switch (self->mScene) {
    case kVisitGoes:
        VisitGo(self, time);
        break;
    case kVisitMeets:
        VisitMeet(self, time);
        break;
    }
    MotionSetSounds(self->mBody.mMotion, gCurrentMap, 1, (u32)self->mControl.mGroundKinds[0] >> 28, 0);
    VisitStepSounds(self);
    if (self->mFall < 0.0f && self->mControl.mOnGround) {
        self->mFall = 0.0f;
    }
    self->mFall -= 16.0f;
    self->mControl.mStep.y += self->mFall;
}

static void VisitEnd(OtaconVisit* self) {
    if (self->mHair != NULL) {
        ActorEndIfAlive(self->mHair);
        self->mHair = NULL;
    }
    if (self->x528_ != NULL) {
        ActorEndIfAlive(self->x528_);
    }
    if (self->mCamouflage != NULL) {
        ActorEndIfAlive(self->mCamouflage);
    }
    self->mCamouflage = NULL;
    ActorUnlink(&self->mActor);
    RadarRemove(&self->mMark);
    fn_7F023E10(&self->mControl);
    fn_7F042AAC(&self->mBody);
}

static void VisitReadSpeech(OtaconVisit* self) {
    s32 i;
    s32* to;
    char* at;

    self->mVoices[0] = 0x1434;
    self->mVoices[1] = 0x1436;
    self->mVoices[2] = 0x1437;
    if (ScriptFind('v') != NULL) {
        i = 0;
        to = self->mTexts;
        for (;;) {
            at = ScriptMore();
            if (at == NULL) {
                break;
            }
            if (i == 3) {
                break;
            }
            *to++ = ScriptValue(at);
            i++;
        }
    }
}

static void VisitReadScripts(OtaconVisit* self) {
    s32 i;
    s32* to;
    char* at;

    if (ScriptFind('r') != NULL) {
        i = 0;
        to = self->mScripts;
        for (;;) {
            at = ScriptMore();
            if (at == NULL) {
                break;
            }
            if (i == 3) {
                break;
            }
            *to++ = ScriptValue(at);
            i++;
        }
    }
}

static void VisitNothing(OtaconVisit* self);

static s32 VisitInit(OtaconVisit* self, s32 name, s32 map) {
    Vec4 goal;
    Control* control = &self->mControl;
    Body* body;
    s32 model;
    s32 motions;
    s32 i;

    if (fn_7F022FB4(control, name, map, 0) < 0) {
        return -1;
    }
    fn_7F0242F4(control, ScriptFind('p'), ScriptFind('d'));
    fn_7F023F7C(control, 1000, -1, -1);
    fn_7F023F7C(control, 1200, 450, 500);
    fn_7F023FEC(control);
    fn_7F024034(control);
    fn_7F023FDC(control);
    fn_7F023FCC(control);
    control->x9c_ |= 0x20;
    control->mFlags |= 4;
    control->xb4_ |= 0x2000000;
    fn_7F024060(control, 4);
    if (ScriptFind('m') != NULL) {
        model = ScriptValue(ScriptMore());
    } else {
        model = 0x6139B4;
    }
    if (ScriptFind('o') != NULL) {
        motions = ScriptValue(ScriptMore());
    } else {
        motions = 0x6067CF;
    }
    body = &self->mBody;
    fn_7F04272C(body, model, 0x1000122);
    fn_7F042C1C(body, self->mTurns);
    fn_7F042B20(body, &self->mLighting);
    fn_7F042C2C(body, 1, motions, 0x20000);
    fn_7F042B6C(body, &control->mStep);
    fn_7F042C94(body, 0, 0, 0, 0xFFFFFF, 0);
    fn_7F023E5C(control, body);
    self->mHair = HairNew(0xFBF96F, 0x29275E, 10, body, &lbl_7F493220, &gNoAngles, 0, 0, 0xD61834, 1.6f);
    RadarAdd(&self->mMark, &control->mPosition, 1, -1);
    if (ScriptFind('b') != NULL) {
        self->mName = ScriptValue(ScriptMore());
    } else {
        self->mName = -1;
    }
    VisitReadSpeech(self);
    VisitReadScripts(self);
    CaveWayBegin(&self->mWay, self->mControl.mMap, &self->mControl.mPosition);
    if (ScriptFind('a') != NULL) {
        ScriptFloats3(ScriptMore(), &goal.x);
    } else {
        goal = lbl_7F493220;
    }
    CaveWaySetGoal(&self->mWay, self->mControl.mMap, goal);
    self->mTime = 0;
    if (ScriptFind('c') != NULL) {
        self->mScene = ScriptValue(ScriptMore());
    } else {
        self->mScene = kVisitGoes;
    }
    if (self->mScene != kVisitGoes) {
        for (i = 0; i < 4; i++) {
            gPads[i].mFlags |= kPadsHeld;
        }
    }
    gOtaconLeft = 0;
    VisitNothing(self);
    return 0;
}

static void VisitNothing(OtaconVisit* self) {
}

void* NewOtaconVisit(s32 name, s32 map) {
    OtaconVisit* self = ActorNew(6, 0x2000, sizeof(OtaconVisit), 0);

    if (self == NULL) {
        return NULL;
    }
    ActorSetFuncs(self, (ActorFunc)VisitUpdate, (ActorFunc)VisitEnd);
    self->mActor.mFlags |= 0x80;
    self->mActor.mSibling = NULL;
    self->mActor.mOwner = NULL;
    self->mActor.mChild = NULL;
    self->mActor.mMessage = ActorDefaultMessage;
    if (VisitInit(self, name, map) < 0) {
        ActorEnd(self);
        return NULL;
    }
    return self;
}
