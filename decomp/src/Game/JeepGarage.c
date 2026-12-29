#include "Engine/Ease.h"
#include "Engine/Light.h"
#include "Engine/Message.h"
#include "Engine/ObjectDraw.h"
#include "Engine/Script.h"
#include "Engine/Transform.h"
#include "Engine/Vector.h"
#include "Game/Effects.h"
#include "Game/GameTask.h"
#include "Game/JailFight.h"
#include "Game/Jeep.h"
#include "Game/JeepGarage.h"
#include "Game/SoundPlace.h"
#include "Game/Status.h"
#include "Game/StreamPlayer.h"
#include "Sdk/MTX.h"
#include "Sound/Voice.h"

/* The jeep before the chase: waits until its driver has started it, goes back in a curve, then leaves. */

enum { kGarageVoices = 13, kSoundEngine = 0x8B1 };

enum {                              /* what a message to it can say, as the functions here have it */
    kOrderBegin = 1,
    kOrderSnakeIn = 2,              /* Snake is at the gun */
    kOrderLeave = 3,
    kOrderStarter = 4,              /* the lamps flicker */
    kOrderFails = 5                 /* the engine doesn't start (a guess) */
};

enum {                              /* mState */
    kJeepWaits = 0,
    kJeepStands = 2,
    kJeepBack = 3,
    kJeepLeaves = 4,
    kJeepIsGone = 5
};

typedef struct GarageJeep {
    ActorListEnd mActor;            /* 0x000  an actor's first fields */
    void* mDriver;                  /* 0x020 */
    void* mGun;                     /* 0x024  Snake behind the gun */
    s32 mMap;                       /* 0x028 */
    s32 mName;                      /* 0x02C */
    Control mControl;               /* 0x030 */
    u8 x110_[0xB0];
    Body mBody;                     /* 0x1C0 */
    Body mWheels;                   /* 0x1EC */
    Body mGunBody;                  /* 0x218  shown until Snake is there */
    Body mBeams[2];                 /* 0x244  the light of its lamps */
    Lighting mLights[kJeepParts];   /* 0x29C  one for each body */
    u8 x51c_[4];
    Target mTarget;                 /* 0x520  goes along, but is never set up */
    u8 x5e0_[0x4C];
    Vec4 mBodyTurns[4];             /* 0x62C */
    Vec4 mWheelTurns[15];           /* 0x66C */
    s32 mTime;                      /* 0x75C  of mState */
    s32 mState;                     /* 0x760 */
    s32 mSpeed;                     /* 0x764 */
    s32 mGain;                      /* 0x768  how fast mSpeed changes */
    s32 mYaw;                       /* 0x76C */
    s32 x770_;
    s32 mIsToLeave;                 /* 0x774 */
    s32 mIsOtacon;                  /* 0x778  the driver; 0: Meryl */
    s32 mSpeechTime;                /* 0x77C */
    s32 mScript;                    /* 0x780  a function of the script's */
    s32 mSpeech;                    /* 0x784  the next of three lines */
    s32 mBangTime;                  /* 0x788 */
    s32 mVoice;                     /* 0x78C  the one that plays */
    s32 mTexts[kGarageVoices];      /* 0x790  what is said, */
    s32 mVoices[kGarageVoices];     /* 0x7C4  and its sounds */
    s32 mIsPlain;                   /* 0x7F8  only stands there */
    s32 mIsQuiet;                   /* 0x7FC */
    s32 x800_;
    s32 x804_[2];                   /* 0x804  the script's option 'f' */
    void* mWalls[kJeepWalls];       /* 0x80C */
    void* mFloors[kJeepFloors];     /* 0x830 */
    u8 x840_[0x284];
    s32 mEngine;                    /* 0xAC4  its sound, 0: none */
    u8 xac8_[8];
} GarageJeep;
CHECK_SIZEOF(GarageJeep, 0xAD0);
CHECK_OFFSETOF(GarageJeep, mTarget, 0x520);
CHECK_OFFSETOF(GarageJeep, mBodyTurns, 0x62C);
CHECK_OFFSETOF(GarageJeep, mTime, 0x75C);
CHECK_OFFSETOF(GarageJeep, mVoices, 0x7C4);
CHECK_OFFSETOF(GarageJeep, mWalls, 0x80C);
CHECK_OFFSETOF(GarageJeep, mEngine, 0xAC4);

static Vec4 sGunAt = {0.0f, 1370.0f, -1090.0f, 0.0f};

static s32 lbl_80559670;            /* only set */
static s32 lbl_80559674;            /* the same */
s32 gGarageDriver;                  /* 80559678 */
static s32 sIsLit;                  /* 80559680  its beams were made */
static s32 sFlickerTime;            /* 80559684 */
static s32 sFlickerOn;              /* 80559688 */
static s32 sFlickers;               /* 8055968C */
static Matrix* sGunMatrix;          /* 80559690 */


static void JeepNothing(GarageJeep* self);
static void JeepNothingWith(GarageJeep* self, s32 speed);
static void JeepGo(Vec4* place, s16* yaw, s32 to, s32 speed);
static s32 DriverIsThere(void);

static void ScriptTell(s32 function, s32 value) {
    ScriptArgs args;

    if (function != 0) {
        args.mCount = 1;
        args.mValues = &value;
        ScriptCall(function, &args);
    }
}

/* The first message that is an order. 0: none */
static s32 JeepOrder(GarageJeep* self) {
    Message* message;
    s32 i;

    for (i = MessagesFor(self->mName, &message); i > 0; i--) {
        switch (message->mWords[0]) {
        case 0xEA14:
            self->mIsQuiet = 1;
            break;
        case 0xDE32:
            return kOrderBegin;
        case 0xB4AC:
            return kOrderSnakeIn;
        case 0x89CE:
            return kOrderLeave;
        case 0xAD9C:
            return kOrderStarter;
        case 0xD903:
            return kOrderFails;
        }
        message++;
    }
    return 0;
}

enum { kLampRight = 0xB4AF14, kLampLeft = 0xB040FC };

/* The lamps flicker while the engine is started. */
static void JeepLamps(GarageJeep* self, s32 order) {
    switch (order) {
    case kOrderBegin:
        fn_7F34A090(kLampRight, 0);
        fn_7F34A090(kLampLeft, 0);
        self->mBeams[0].mObject->mFlags &= ~0x3000;
        self->mBeams[1].mObject->mFlags &= ~0x3000;
        sFlickers = 0;
        return;
    case kOrderStarter:
        if (sFlickers == 0) {
            sFlickers = 1;
            sFlickerOn = 1;
        }
        break;
    case kOrderFails:
        SoundPlayVolume(&self->mControl.mPosition, 0x798, 100);
        break;
    }
    if (sFlickers == 0) {
        return;
    }
    if (--sFlickerTime <= 0) {
        if (sFlickerOn ^= 1) {
            sFlickerTime = (Random() & 5) + 1;
        } else {
            sFlickerTime = (Random() & 7) + 20;
        }
    }
    if (sIsLit == 0) {
        fn_7F0B1144(self->mBeams[1].mObject, 1, 1, 0, 1.0f);
        fn_7F0B1144(self->mBeams[0].mObject, 1, 0, 0, 1.0f);
        self->mBeams[1].mObject->mFlags &= ~0x3000;
        self->mBeams[0].mObject->mFlags &= ~0x3000;
        sIsLit = 1;
        if (fn_80051BB0(self->mEngine, 0, 0) == 0) {
            self->mEngine = SoundStartWith(kSoundEngine, 63, 0, 50, 0);
        }
    } else if (sFlickerOn) {
        fn_7F34A090(kLampRight, 0);
        fn_7F34A090(kLampLeft, 0);
        self->mBeams[0].mObject->mFlags &= ~0x3000;
        self->mBeams[1].mObject->mFlags &= ~0x3000;
    } else {
        fn_7F34A090(kLampRight, 1);
        fn_7F34A090(kLampLeft, 1);
        self->mBeams[0].mObject->mFlags |= 0x3000;
        self->mBeams[1].mObject->mFlags |= 0x3000;
    }
}

/* The driver says something, if nobody speaks. */
static void JeepSay(GarageJeep* self, s32 line) {
    if (fn_80051BB0(self->mVoice, 0, 0) == 0) {
        Vec at;

        at.x = self->mControl.mPosition.x;
        at.y = self->mControl.mPosition.y;
        at.z = self->mControl.mPosition.z;
        self->mVoice = fn_800501FC((u16)self->mVoices[line], 100, (Vec4*)&at, 0x7530, 0, 0, 0x22, 0, 0, 0x20);
        StreamPlayVoice(self->mTexts[line], 0, 0x10);
    }
}

/* The same, but there may be no such line. */
#define SAY(self, line)                                                                                                             \
    if ((line) != -1 && (self)->mVoices[line] != 0 && fn_80051BB0((self)->mVoice, 0, 0) == 0) {                                     \
        Vec at;                                                                                                                     \
                                                                                                                                    \
        at.x = (self)->mControl.mPosition.x;                                                                                        \
        at.y = (self)->mControl.mPosition.y;                                                                                        \
        at.z = (self)->mControl.mPosition.z;                                                                                        \
        (self)->mVoice = fn_800501FC((u16)(self)->mVoices[line], 100, (Vec4*)&at, 0x7530, 0, 0, 0x22, 0, 0, 0x20);                  \
        if ((line) != -1 && (self)->mTexts[line] != 0) {                                                                            \
            StreamPlayVoice((self)->mTexts[line], 0, 0x10);                                                                         \
        }                                                                                                                           \
    }

static void GarageJeepUpdate(GarageJeep* self) {
    Control* control = &self->mControl;
    s32 order;
    Angles angles;

    gCurrentMap = self->mMap;
    order = JeepOrder(self);
    self->mTime++;
    if (!self->mIsPlain) {
        switch (self->mState) {
        case kJeepWaits:
            if (!DriverIsThere()) {
                gGarageDriver = kDriverIsNew;
                self->mDriver = NewGarageDriver(control, &self->mBody.mObject->mMatrix, self->mIsOtacon);
                gGarageDriver |= kDriverDrives;
                self->mState = kJeepStands;
                self->mTime = 0;
                lbl_80559674 = 0xFF;
                ScriptTell(self->mScript, 0x810E4F);
                JeepSay(self, 5);
            } else {
                JeepLamps(self, order);
            }
            break;
        case kJeepStands:
            gGarageDriver |= kDriverLooks;
            if (order == kOrderSnakeIn) {
                self->mState = kJeepBack;
                self->mTime = 0;
                self->mGun = NewGarageGun(control, &self->mBody.mObject->mMatrix);
                self->mGunBody.mObject->mFlags |= 0x3000;
            } else if (++self->mSpeechTime > 450 && !self->mIsQuiet) {
                s32 line = -1;

                self->mSpeechTime = 0;
                switch (self->mSpeech++) {
                case 0:
                    line = 7;
                    break;
                case 1:
                    line = 8;
                    break;
                case 2:
                    line = 9;
                    self->mSpeech = 0;
                    break;
                }
                SAY(self, line);
            }
            break;
        case kJeepBack:
            if (order == kOrderLeave) {
                self->mIsToLeave = 1;
            }
            if (self->mTime == 1) {
                self->mSpeed = 0;
            } else if (self->mTime < 15) {
                self->mSpeed = EaseStep(self->mSpeed, 100, 8);
                self->mYaw = EaseStep(self->mYaw, 0x600, 60);
                JeepGo(&control->mPosition, &control->mRotation.y, self->mYaw, self->mSpeed);
                gGarageDriver |= kDriverBrakes;
                JeepNothingWith(self, self->mSpeed);
                if (self->mTime == 2) {
                    SoundPlayVolume(&control->mPosition, 0x7A2, 100);
                }
            } else if (self->mTime < 40) {
                self->mYaw = EaseBy4(self->mYaw, 0x600);
                JeepGo(&control->mPosition, &control->mRotation.y, self->mYaw, self->mSpeed);
                JeepNothingWith(self, self->mSpeed);
            } else if (self->mTime < 70) {
                self->mSpeed = EaseBy16(self->mSpeed, 0);
                self->mYaw = EaseBy4(self->mYaw, 0x600);
                JeepGo(&control->mPosition, &control->mRotation.y, self->mYaw, self->mSpeed);
                JeepNothingWith(self, self->mSpeed);
                if (self->mTime == 69) {
                    SAY(self, 11);
                }
            } else if (self->mIsToLeave) {
                self->mState = kJeepLeaves;
                self->mTime = 0;
            }
            gSnakeStatus &= ~0x10000000000LL;
            break;
        case kJeepLeaves:
            if (self->mTime < 30) {
                self->mGain = 0;
                if (self->mTime == 20) {
                    gGarageDriver = kDriverHolds | kDriverTurns;
                }
            } else if (self->mTime < 90) {
                self->mYaw = EaseBy4(self->mYaw, control->mRotation.y);
                self->mSpeed = EaseStep(self->mSpeed, -70, self->mGain * 90 / 90);
                self->mGain = EaseStep(self->mGain, 30, 4);
                JeepGo(&control->mPosition, &control->mRotation.y, self->mYaw, self->mSpeed);
                JeepNothingWith(self, self->mSpeed);
                if (self->mTime == 80) {
                    SoundPlayVolume(&control->mPosition, 0x79D, 100);
                }
            } else if (self->mTime < 100) {
                self->mYaw = EaseBy4(self->mYaw, control->mRotation.y - 200);
                self->mSpeed = EaseStep(self->mSpeed, -70, self->mGain * 100 / 100);
                self->mGain = EaseStep(self->mGain, 30, 4);
                JeepGo(&control->mPosition, &control->mRotation.y, self->mYaw, self->mSpeed);
                if (self->mTime == 99) {
                    self->mGain = 0;
                }
                JeepNothingWith(self, self->mSpeed);
                gGarageDriver &= ~(kDriverHolds | kDriverTurns);
            } else if (self->mTime < 170) {
                self->mYaw = EaseBy4(self->mYaw, control->mRotation.y);
                self->mSpeed = EaseBy8(self->mSpeed, 0);
                JeepGo(&control->mPosition, &control->mRotation.y, self->mYaw, self->mSpeed);
                if (self->mSpeed == 0) {
                    self->mTime = 170;
                }
                JeepNothingWith(self, self->mSpeed);
            } else if (self->mTime < 190) {
                self->mGain = 0;
                self->mSpeed = 2;
                if (gPlayStopWait != 0) {
                    self->mTime = 180;
                }
                gSnakeStatus |= 0x10000000000LL;
                if (self->mTime == 180) {
                    gGarageDriver = kDriverBrakes;
                }
            } else if (self->mTime < 400) {
                self->mYaw = EaseStep(self->mYaw, 0x800, 40);
                self->mSpeed = EaseStep(self->mSpeed, 300, self->mGain * 400 / 400);
                self->mGain = EaseStep(self->mGain, 30, 4);
                JeepGo(&control->mPosition, &control->mRotation.y, self->mYaw, self->mSpeed);
                JeepNothingWith(self, self->mSpeed);
                if (self->mTime == 190) {
                    SoundPlayVolume(&control->mPosition, 0x79A, 63);
                    SoundPlayVolume(&control->mPosition, 0x79F, 63);
                }
                if (self->mTime == 320) {
                    fn_800516D4(kSoundEngine, kSoundEngine, 2, 10, 0, 3);
                    self->mEngine = 0;
                    gGarageDriver &= ~(kDriverHolds | kDriverTurns);
                }
            } else {
                self->mState = kJeepIsGone;
                self->mTime = 0;
            }
            break;
        }
    }
    if (control->mPosition.z < -25000.0f) {
        self->mSpeed = 0;
        control->mPosition.z = -25000.0f;
    }
    control->mTurn = control->mRotation;
    fn_7F023170(control);
    fn_7F0427FC(&self->mBody);
    if (!self->mIsPlain) {
        fn_7F0427FC(&self->mBeams[0]);
        fn_7F0427FC(&self->mBeams[1]);
    }
    if (!self->mIsPlain && self->mState > kJeepStands) {
        JeepMoveWalls(self->mWalls, self->mFloors, &self->mBody.mObject->mMatrix);
    }
    angles.x = control->mRotation.x;
    angles.y = control->mRotation.y;
    angles.z = 0;
    TransformMake(&control->mPosition, &angles);
    fn_7F0427FC(&self->mWheels);
    TransformMove(&sGunAt);
    fn_7F0427FC(&self->mGunBody);
    if (!self->mIsPlain) {
        TargetSetMatrix(&self->mTarget, &self->mBody.mObject->mParts[0].mMatrix, gCurrentMap);
    }
    JeepNothing(self);
    LightsAt(&self->mControl.mPosition, &self->mLights[0], &self->mBody.mObject->mLights);
    LightsAt(&self->mWheels.mObject->mMatrix.mRow[3], &self->mLights[1], &self->mWheels.mObject->mLights);
    LightsAt(&self->mGunBody.mObject->mMatrix.mRow[3], &self->mLights[2], &self->mWheels.mObject->mLights);
    if (!self->mIsPlain) {
        LightsAt(&self->mBeams[0].mObject->mMatrix.mRow[3], &self->mLights[3], &self->mBeams[0].mObject->mLights);
        LightsAt(&self->mBeams[1].mObject->mMatrix.mRow[3], &self->mLights[4], &self->mBeams[1].mObject->mLights);
    }
    if (!self->mIsPlain) {
        if (gGameStatus & 0x78000000) {
            self->mBangTime++;
        }
        JeepBangs(&self->mBangTime);
    }
}

static void GarageJeepEnd(GarageJeep* self) {
    s32 i;

    if ((u32)self->mEngine != 0) {
        fn_800516D4(kSoundEngine, kSoundEngine, 2, 3, 0, 3);
        self->mEngine = 0;
    }
    if (!self->mIsPlain) {
        JeepFreeWalls(self->mWalls, self->mFloors);
        fn_7F042AAC(&self->mBeams[0]);
        fn_7F042AAC(&self->mBeams[1]);
    }
    fn_7F023E10(&self->mControl);
    fn_7F042AAC(&self->mBody);
    fn_7F042AAC(&self->mWheels);
    fn_7F042AAC(&self->mGunBody);
    if (self->mDriver != NULL) {
        ActorEnd(self->mDriver);
    }
    if (self->mGun != NULL) {
        ActorEnd(self->mGun);
    }
    gSnakeStatus &= ~0x10000000000LL;
    for (i = 0; i < 8; i++) {
    }
}

/* One of the lamps of a jeep: its light and the beam to see. follows: Snake's light is told of it (a guess); isLiquids: other names */
void fn_7F0B1144(Object* object, s32 follows, s32 isRight, s32 isLiquids, f32 scale) {
    Vec4 left = {420.0f, 545.0f, 1820.0f, 1.0f};
    Vec4 right = {-420.0f, 545.0f, 1820.0f, 1.0f};
    Vec4 leftEnd = {210.0f, 245.0f, 900.0f, 1.0f};
    Vec4 rightEnd = {-210.0f, 245.0f, 900.0f, 1.0f};
    s32 rightName;
    s32 leftName;
    Control* control;

    control = NULL;
    rightName = isLiquids ? 0x260EA5 : kLampRight;
    leftName = isLiquids ? 0x23D799 : kLampLeft;
    if (gSnakeControl != NULL && follows) {
        control = gSnakeControl;
    }
    PSVEC4Scale(&left, &left, scale);
    PSVEC4Scale(&right, &right, scale);
    if (isRight) {
        fn_7F349EDC(0x97E792, rightName, &lbl_7F493220, &lbl_7F493220, 1, 0x7530, 50, 0, 0x20, &right, &rightEnd, object, 0, 0x40,
            control);
    } else {
        fn_7F349EDC(0x348F7D, leftName, &lbl_7F493220, &lbl_7F493220, 1, 0x7530, 50, 0, 0x20, &left, &leftEnd, object, 0, 0x40,
            control);
    }
    if (follows) {
        if (isRight) {
            fn_7F34A00C(rightName);
        } else {
            fn_7F34A00C(leftName);
        }
    }
}

static s32 JeepReadVoices(GarageJeep* self) {
    char* at = ScriptFind('s');

    if (at != NULL && ScriptReadVoices(at, self->mVoices) > kGarageVoices) {
        return -1;
    }
    at = ScriptFind('n');
    if (at != NULL && ScriptReadTexts(at, self->mTexts) > kGarageVoices) {
        return -1;
    }
    return 0;
}

static s32 GarageJeepInit(GarageJeep* self, s32 name, s32 map) {
    Control* control = &self->mControl;
    Body* body;
    s32 at[3];
    s32 i;

    self->mIsPlain = 0;
    self->mIsQuiet = 0;
    self->mVoice = 0;
    self->x800_ = 0;
    self->x804_[0] = 0;
    self->x804_[1] = 0;
    if (fn_7F022FB4(control, name, map, 0) < 0) {
        return -1;
    }
    fn_7F023F7C(control, 468, -2, -1);
    control->mFlags |= 2;
    if (ScriptFind('i') != NULL) {
        self->mIsPlain = 1;
    }
    if (ScriptFind('p') != NULL) {
        ScriptInts(ScriptMore(), at);
        self->mControl.mPosition.x = at[0];
        self->mControl.mPosition.y = at[1];
        self->mControl.mPosition.z = at[2];
    }
    if (ScriptFind('d') != NULL) {
        ScriptInts(ScriptMore(), at);
        self->mControl.mRotation.x = self->mControl.mTurn.x = at[0];
        self->mControl.mRotation.y = self->mControl.mTurn.y = at[1];
        self->mControl.mRotation.z = self->mControl.mTurn.z = at[2];
    }
    if (ScriptFind('e') != NULL) {
        self->mScript = ScriptValue(ScriptMore());
    }
    JeepReadVoices(self);
    body = &self->mBody;
    fn_7F04272C(body, 0x844D1C, 0x12);
    fn_7F042C1C(body, self->mBodyTurns);
    fn_7F042B20(body, &self->mLights[0]);
    body = &self->mWheels;
    fn_7F04272C(body, 0x844D2E, 2);
    fn_7F042C1C(body, self->mWheelTurns);
    fn_7F042B20(body, &self->mLights[1]);
    fn_7F04272C(&self->mGunBody, 0x34951F, 0x12);
    fn_7F042B20(&self->mGunBody, &self->mLights[2]);
    sGunMatrix = &self->mGunBody.mObject->mMatrix;
    self->mBangTime = 120;
    if (!self->mIsPlain) {
        Body* beam = &self->mBeams[0];

        fn_7F04272C(beam, 0x97E792, 0x12);
        fn_7F042C1C(beam, self->mBodyTurns);
        fn_7F042B20(beam, &self->mLights[3]);
        beam->mObject->mParent = &self->mBody.mObject->mMatrix;
        self->mBeams[0].mObject->mFlags |= 0x3000;
        beam = &self->mBeams[1];
        fn_7F04272C(beam, 0x348F7D, 0x12);
        fn_7F042C1C(beam, self->mBodyTurns);
        fn_7F042B20(beam, &self->mLights[4]);
        beam->mObject->mParent = &self->mBody.mObject->mMatrix;
        self->mBeams[1].mObject->mFlags |= 0x3000;
    }
    if (ScriptFind('c') != NULL) {
        self->mIsOtacon = ScriptValue(ScriptMore());
    }
    if (ScriptFind('f') != NULL) {
        for (i = 0; i < 2; i++) {
            if (ScriptMore() != NULL) {
                self->x804_[i] = ScriptNextNumber();
            }
        }
    }
    self->mMap = map;
    self->mName = name;
    self->mTime = 0;
    self->mState = kJeepWaits;
    self->mSpeed = 0;
    self->mYaw = control->mRotation.y;
    self->x770_ = 0;
    lbl_80559674 = 0;
    lbl_80559670 = 0;
    sFlickers = 0;
    sFlickerOn = 0;
    sFlickerTime = 0;
    sIsLit = 0;
    if (!self->mIsPlain) {
        Matrix matrix = kIdentity;

        matrix.mRow[3].x = -999999.0f;
        matrix.mRow[3].y = -999999.0f;
        matrix.mRow[3].z = -999999.0f;
        JeepMakeWalls(self->mWalls, self->mFloors, map, &matrix);
    }
    return 0;
}

/* Made by the stage's table of actors. */
void* NewGarageJeep(s32 name, s32 map) {
    GarageJeep* self = ActorNew(6, 0x2000, sizeof(GarageJeep), 0);

    if (self != NULL) {
        ActorSetFuncs(self, (ActorFunc)GarageJeepUpdate, (ActorFunc)GarageJeepEnd);
        if (GarageJeepInit(self, name, map) < 0) {
            ActorEnd(self);
            return NULL;
        }
    }
    return self;
}

/* Moves it so that it turns about a point between its rear wheels. */
static void JeepGo(Vec4* place, s16* yaw, s32 to, s32 speed) {
    Vec4 front, middle, before, way;
    Vec4 axle = {0.0f, 0.0f, 2250.0f, 0.0f};
    Angles angles;

    way = lbl_7F493220;
    way.z = speed;
    angles = gNoAngles;
    angles.y = *yaw;
    TransformMake(&lbl_7F493220, &angles);
    TransformPoints(&axle, &axle, 1);
    TransformPoints(&way, &before, 1);
    VecAdd(place, &before, place);
    angles.y = to;
    TransformPoints(&lbl_7F493220, &middle, 1);
    TransformMake(&middle, &angles);
    TransformPoints(&way, &front, 1);
    VecAdd(&axle, &front, &front);
    VecSubtract(&front, &before, &axle);
    *yaw = YawOf(axle.x, axle.z);
}

static void JeepNothing(GarageJeep* self) {
}

static void JeepNothingWith(GarageJeep* self, s32 speed) {
}

/* Meryl or Otacon is somewhere in the stage. */
static s32 DriverIsThere(void) {
    Control** at = gControls;
    s32 result = 0;
    s32 i;

    for (i = gControlCount; i > 0; i--, at++) {
        Control* control = *at;

        if (control->mName == 0x45791) {
            result = 1;
        }
        if (control->mName == 0x721AF3) {
            result = 1;
        }
    }
    return result;
}
