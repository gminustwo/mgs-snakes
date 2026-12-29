#include "Engine/Ease.h"
#include "Engine/GameState.h"
#include "Engine/Message.h"
#include "Engine/Script.h"
#include "Engine/System.h"
#include "Engine/Transform.h"
#include "Game/CameraWork.h"
#include "Game/Effects.h"
#include "Game/GameOver.h"
#include "Game/GameTask.h"
#include "Game/HudFlags.h"
#include "Game/PadVibration.h"
#include "Game/ScriptEvents.h"
#include "Game/SoundPlace.h"
#include "Game/SpeechQueue.h"
#include "Game/Status.h"
#include "Game/Torture.h"
#include "Sdk/PAD.h"
#include "Sound/Voice.h"

/* Snake on the torture machine. */

enum { kTorturerName = 0x5BD605, kTortureName = 0x6C4F34, kBedName = 0x5B95F3 };

/* what the torturer is told, see Game/Torturer.c */
enum { kSayStop = 0x2BB32F, kSayPhase = 0x3848E5, kSaySpeak = 0x9930CC, kSayWork = 0xBE4C78, kSayTurn = 0x3BE2AE };

enum { kPitchHanging = -760 };                      /* of the bed, when it stands (a guess); 0: he lies */

#ifdef __MWERKS__
#define ABS(x) __abs(x)
#else
#define ABS(x) __builtin_abs(x)
#endif


/* his neck: the camera looks at it, and from it in first person */
#define NECK (SnakeActorPtr->mObject->mParts[12].mMatrix.mRow[3])

static void TortureMakeControl(Control* control, s32 name, s32 map);
static void TortureMakeBody(Body* body, s32 name, Control* control, Lighting* light);
static s32 TortureMakeTarget(Torture* self, s32 name);
static void TortureMakeCamera(Torture* self);
static void TortureSetAct(Torture* self, TortureAct act);
static void TortureSetMotion(Torture* self, s32 motion, s32 r5);
static s32 TortureMotionDone(Torture* self);
static s32 TortureHas(Torture* self, s32 flags);
static void TortureSet(Torture* self, s32 flags);
static void TortureClear(Torture* self, s32 flags);
static s32 TortureHas2(Torture* self, s32 flags);
static void TortureSet2(Torture* self, s32 flags);
static void TortureClear2(Torture* self, s32 flags);
static s32 TortureShowLife(Torture* self);
static s32 TortureShowTime(Torture* self, s32 time);
static void TortureActCollapse(Torture* self, s32 time);
static void TortureActCurrent(Torture* self, s32 time);
static void TortureActAfter(Torture* self, s32 time);
static void TortureActBetween(Torture* self, s32 time);
static void TortureActDie(Torture* self, s32 time);
static void TorturePress(Torture* self, s32 time);
static void TortureFrame(Torture* self);

static void TortureCountSamples(void) {
    if (gTorture != NULL) {
        gTorture->mSamples++;
    }
}

static void TortureUpdate(Torture* self) {
    Camera* now;

    PadSetFlags(0, kPadMasked | kPadMaskedByScript);
    PadMaskOutMore(0, kPadStart);
    PadMaskOutMore(0, 0x13);
    if (self->mPhase != kTortureCurrent) {
        PadMaskOutMore(0, kPadR1);
    }
    fn_7F04291C(&self->mBody);
    self->mControl.mPosition.y += self->mBody.mHeight - self->mControl.mHeight;
    if (self->mControl.mPosition.y < 0.0f) {
        self->mControl.mPosition.y = 450.0f;
    }
    fn_7F023170(&self->mControl);
    if (self->mPhase != kTortureTurnsBack) {
        fn_7F0429C4(&self->mBody);
        gSnakePosition = self->mControl.mPosition;
    }
    TargetSetPlace(lbl_80580B44, &self->mControl.mPosition, gCurrentMap);
    LightsAt(&self->mControl.mPosition, &self->mLighting, NULL);
    self->mCamera->mTarget.x = NECK.x;
    self->mCamera->mTarget.y = NECK.y;
    self->mCamera->mTarget.z = NECK.z;
    now = ViewCamera(self->mCamera->mView);
    self->mCamera->mIsOn = 1;
    if ((self->mCamera->mIsOn || now == self->mCamera)
        && (self->mCamera->mPriority <= now->mPriority
            || (self->mCamera->mPriority == now->mPriority && self->mCamera->mStarted <= now->mStarted))) {
        ViewChange(self->mCamera->mView);
    } else if (gCameraWork->mViews[self->mCamera->mView].mFlags & 0x1000) {
        ViewChange(self->mCamera->mView);
    }
    gState->mLife = self->mDamage.mLife;
    self->mLifeBar.mLife = gState->mLife;
    self->mControl.mHeight = self->mBody.mHeight;
    TortureFrame(self);
    if (TortureHas(self, kTortureFirstPerson)) {
        self->mCamera->mEye.x = NECK.x;
        self->mCamera->mEye.y = NECK.y;
        self->mCamera->mEye.z = NECK.z;
        if (self->mR1Held == 1) {
            self->mCamera->mAngles = gNoAngles;
            EaseAnglesBy2(&self->mCamera->mAngles, &self->mLook, 3);
            CameraPlaceTarget(self->mCamera, &self->mCamera->mTarget, &self->mCamera->mAngles, &self->mCamera->mDistance);
        } else {
            EaseAnglesBy2(&self->mCamera->mAngles, &self->mLook, 3);
            CameraPlaceTarget(self->mCamera, &self->mCamera->mTarget, &self->mCamera->mAngles, &self->mCamera->mDistance);
        }
    }
}

static void TortureEnd(Torture* self) {
    gTorture = NULL;
    PADSetSamplingCallback(self->mOldSampled);
    if (self->mLeaveScript >= 0) {
        ScriptArgs args;
        s32 life;

        args.mCount = 1;
        args.mValues = &life;
        life = lbl_80580B44->mDamage->mLife;
        ScriptCall(self->mLeaveScript, &args);
    }
    HudFlagsClear(4);
    HudFlagsClear(0x40000);
    fn_7F023E10(&self->mControl);
    fn_7F042AAC(&self->mBody);
    gSnakeStatus &= ~0x6000000ULL;
    SpeechClear();
    gState->mLife = gState->mMaxLife;
    gSnakeControl = NULL;
    SnakeActorPtr = NULL;
    lbl_80580B44 = NULL;
    fn_7F27E1C0(&self->mLifeBar);
    fn_7F27E1C0(&self->mTimeBar);
    fn_7F0259FC(self->mCamera);
    lbl_805594B8 = 0;
}

static void TortureReadViews(Torture* self) {
    s32 values[7];
    s32* to;
    char* at;

    if (ScriptFind('b') != NULL) {
        to = values;
        for (;;) {
            at = ScriptMore();
            if (at == NULL) {
                break;
            }
            *to = ScriptValue(at);
            to++;
        }
        self->mViewFrom.x = values[1];
        self->mViewFrom.y = values[2];
        self->mViewFrom.z = values[0];
        self->mViewTo.x = values[3];
        self->mViewTo.y = values[4];
        self->mViewFrames[0] = values[5];
        self->mViewFrames[1] = values[6];
        self->mCurrentScript = ScriptNumber('z', -1);
    }
}

static void TortureReadPoints(Torture* self) {
    Vec4* to;
    s32 count;

    if (ScriptFind('x') != NULL) {
        to = self->mPoints;
        count = 0;
        for (;;) {
            if (ScriptMore() == NULL) {
                break;
            }
            ScriptFloats3(ScriptMore(), (f32*)&to);     /* the game's mistake: over the pointer, not where it points */
            count++;
            to++;
        }
        self->mPointCount = count;
    }
}

static void TortureReset(Torture* self) {
    char* at;

    self->mPhaseTime = 0;
    self->mFlags = 0;
    self->mFlags2 = 0;
    lbl_80580B44->mDamage->mLife = gState->mMaxLife;
    self->mPressTime = 0;
    self->mHideTime = 0;
    self->mCount = 0;
    self->mStep = 0;
    self->x66a_ = 0;
    self->mLine = 0;
    self->mPlace = self->mControl.mPosition;
    self->mPad = gPads;
    self->mLook = self->mControl.mRotation;
    self->x888_ = NULL;
    self->mFade = NULL;
    self->mR1Held = 0;
    self->mKind = ScriptNumber('c', 0);
    self->mPhase = ScriptNumber('m', 0);
    if (self->mKind > 0 && self->mPhase == kTortureWaits) {
        self->mPhase = kTortureCurrent;
    }
    gTortureKind = self->mPhase;
    if (self->mPhase <= kTortureTurns) {
        FirstPersonFlag[0] = 2;
        TortureClear2(self, kTortureHeadStill);
        TortureSet2(self, kTortureOnlyFirstPerson);
    } else {
        FirstPersonFlag[0] = 0;
    }
    if ((at = ScriptFind('f')) != NULL && ScriptValue(at) != 0) {
        TortureSet2(self, kTortureX80);
    }
}

static void TortureReadLines(Torture* self) {
    s32 i;
    s32* text;
    char* at;

    if (self->mKind == 0 && self->mControl.mTurn.x == 0) {
        self->mVoices[0] = 0x13F7;
        self->mVoices[1] = 0x13F8;
        self->mVoices[2] = 0x13F9;
        self->mVoices[3] = 0x14F0;
        self->mVoices[4] = 0x13FA;
        self->mVoices[5] = 0x13FB;
        self->mVoices[6] = 0x13FC;
        self->mVoiceCount = 7;
    } else {
        self->mVoices[0] = 0x1411;
        self->mVoices[1] = 0x1412;
        self->mVoices[2] = 0x14EC;
        self->mVoiceCount = 3;
    }
    if (ScriptFind('v') != NULL) {
        i = 0;
        text = self->mTexts;
        for (;;) {
            at = ScriptMore();
            if (at == NULL || i == kTortureVoices) {
                break;
            }
            *text = ScriptValue(at);
            text++;
            i++;
        }
    }
}

static s32 TortureInit(Torture* self, s32 name, s32 map) {
    Vec4 eye = {-10954.0f, 3395.0f, 959.0f, 0.0f};
    Control* control = &self->mControl;
    Body* body;

    TortureMakeControl(control, name, map);
    body = &self->mBody;
    TortureMakeBody(body, 0x69B995, control, &self->mLighting);
    TortureMakeTarget(self, name);
    self->mEndScript = ScriptNumber('e', -1);
    self->mGiveUpScript = ScriptNumber('s', -1);
    self->mRoundScript = ScriptNumber('a', -1);
    TortureReadPoints(self);
    TortureReadViews(self);
    TortureReadLines(self);
    TortureShowLife(self);
    TortureShowTime(self, 0x5FE);
    TortureMakeCamera(self);
    TortureReset(self);
    gSnakeControl = control;
    SnakeActorPtr = body;
    gState->x13e_ = 10;
    gSnakeStatus |= 0x6000000;
    self->mCamera->mEye = eye;
    self->mCamera->mTarget = control->mPosition;
    self->mCamera->mAngles = control->mRotation;
    NECK.x = self->mCamera->mTarget.x;
    NECK.y = self->mCamera->mTarget.y;
    NECK.z = self->mCamera->mTarget.z;
    SpeechClear();
    fn_7F04291C(body);
    self->mControl.mHeight = self->mBody.mHeight;
    fn_7F023170(control);
    fn_7F0429C4(body);
    ScriptCall(ScriptValue(ScriptFind('n')), NULL);
    PadMaskOutMore(0, 0x813);
    PadSetFlags(0, kPadMasked | kPadMaskedByScript);
    PadMaskIn(0, 0xF1C0);
    HudFlagsSet(4);
    HudFlagsSet(0x40000);
    self->mLeaveScript = ScriptNumber('i', -1);
    self->mPressGap = 0;
    self->mPressedAt = 0;
    self->mPressState = 0;
    self->mEvenPresses = 0;
    self->mIsCheating = 0;
    self->mLater = 0;
    self->mSooner = 0;
    self->mOldSampled = PADSetSamplingCallback(TortureCountSamples);
    return 0;
}

void* NewTorture(s32 name, s32 map) {
    Torture* self = ActorNew(6, 0x2000, sizeof(Torture), 0);

    if (self == NULL) {
        return NULL;
    }
    ActorSetFuncs(self, (ActorFunc)TortureUpdate, (ActorFunc)TortureEnd);
    if (TortureInit(self, name, map) < 0) {
        ActorEnd(self);
        return NULL;
    }
    gTorture = self;
    lbl_805594B8 = 1;
    return self;
}

static s32 TortureMakeTarget(Torture* self, s32 name) {
    Target* target = &self->mTarget;
    Vec4 size;
    Matrix matrix;

    lbl_80580B44 = target;
    size.y = size.x = size.z = 100.0f;
    TargetInit(target, 0x2004010, 0, 1, &size, &lbl_7F493220);
    TargetSetName(target, name);
    TargetSetDamage(target, &self->mDamage, 1, gState->mLife, 0, 0, &lbl_7F493220);
    TransformMake(&self->mControl.mPosition, &self->mControl.mRotation);
    TransformGet2(&matrix);
    TargetSetMatrix(target, &matrix, gCurrentMap);
    TargetAdd(target);
    return 0;
}

static void TortureMakeControl(Control* control, s32 name, s32 map) {
    fn_7F022FB4(control, name, map, 0);
    control->x38_[0] = 750.0f;
    control->mHeight = 1049.0f;
    fn_7F0242F4(control, ScriptFind('p'), ScriptFind('d'));
    fn_7F023F7C(control, 750, 300, 300);
    fn_7F023FEC(control);
    fn_7F024034(control);
    fn_7F023FDC(control);
    fn_7F023FCC(control);
    control->mFlags |= 3;
    control->xb4_ |= 0x2000000;
    fn_7F024060(control, 4);
}

static void TortureMakeBody(Body* body, s32 name, Control* control, Lighting* light) {
    fn_7F04272C(body, name, 0x22);
    BodyNothing(body, name, 0x10);
    fn_7F042B20(body, light);
    fn_7F042C2C(body, 3, 0xD71A29, 0x20000);
    fn_7F042B6C(body, &control->mStep);
    fn_7F042C94(body, 0, 0, 0, 0xFFFFF, 0);
    fn_7F023E5C(control, body);
}

static void TortureMakeCamera(Torture* self) {
    Camera* camera = CameraNew(0xC8B8BA, 0, 3, 0x80);

    self->mCamera = camera;
    if (camera != NULL) {
        CameraSetKind(camera, 1, 0x400 | kCameraEyeStays);
        CameraSetDistance(camera, 3300);
        CameraSetZoom(camera, 2.0f);
        if (SnakeStatus(0, 0x8000000000000002ULL)) {
            CameraSetBlend(camera, 0, 0, 0, 0);
        } else {
            CameraSetBlend(camera, 0, 0, 0, 0);
        }
    }
}

static void TortureSetAct(Torture* self, TortureAct act) {
    self->mAct = act;
    self->mCount = 0;
    self->mStep = 0;
    self->mTime = 0;
}

static void TortureSetMotion(Torture* self, s32 motion, s32 r5) {
    if (self->mBody.mMotion->mLayers->mNumber != motion) {
        fn_7F042C94(&self->mBody, 0, motion, 0, 0xFFFFFF, 40);
    }
}

static s32 TortureMotionDone(Torture* self) {
    return (self->mBody.mMotion->mLayers->mFlags & 4) != 0;
}

static s32 TortureHas(Torture* self, s32 flags) {
    return (self->mFlags & flags) != 0;
}

static void TortureSet(Torture* self, s32 flags) {
    self->mFlags |= flags;
}

static void TortureClear(Torture* self, s32 flags) {
    self->mFlags &= ~flags;
}

static s32 TortureHas2(Torture* self, s32 flags) {
    return (self->mFlags2 & flags) != 0;
}

static void TortureSet2(Torture* self, s32 flags) {
    self->mFlags2 |= flags;
}

static void TortureClear2(Torture* self, s32 flags) {
    self->mFlags2 &= ~flags;
}

static void TortureHideIn(Torture* self, s32 frames) {
    self->mHideTime = frames;
}

static void TortureNothing(Torture* self) {
}

static void TortureCheckPresses(Torture* self, s32 now);

static void TortureRunAct(Torture* self) {
    TortureAct act;
    s32 time;

    time = self->mTime;
    act = self->mAct;
    self->mTime = time + 1;
    if (self->mIsCheating == 0) {
        TortureCheckPresses(self, self->mSamples);
    }
    act(self, time);
}

static void TortureRunPresses(Torture* self) {
    if (TortureHas2(self, kTorturePresses)) {
        s32 time = self->mPressTime;

        self->mPressTime = time + 1;
        TorturePress(self, time);
    }
}

/* Does the player press the button himself? 29 gaps that differ by two readings of the controller at most, with no more than four
 * changes among them, as many up as down, are a machine's. */
static void TortureCheckPresses(Torture* self, s32 now) {
    if (self->mPressState == 0) {
        if (self->mPad->mPressed & kPadSquare) {
            self->mPressedAt = now;
            self->mPressState = 1;
        }
    } else if (self->mPressState == 1) {
        if (self->mPad->mPressed & kPadSquare) {
            self->mPressGap = now - self->mPressedAt;
            self->mPressedAt = now;
            self->mPressState = 2;
        }
    } else if (self->mPressState == 2) {
        if (self->mPad->mPressed & kPadSquare) {
            if (ABS(self->mPressedAt + (self->mPressGap - now)) <= 2) {
                if (self->mPressGap > now - self->mPressedAt) {
                    self->mSooner++;
                    self->mPressGap = now - self->mPressedAt;
                } else if (self->mPressGap < now - self->mPressedAt) {
                    self->mLater++;
                    self->mPressGap = now - self->mPressedAt;
                }
                self->mEvenPresses++;
                if (self->mEvenPresses >= 28) {
                    if (self->mLater + self->mSooner <= 4 && ABS(self->mLater - self->mSooner) <= 1) {
                        self->mIsCheating = 1;
                    } else {
                        self->mEvenPresses = 0;
                        self->mLater = 0;
                        self->mSooner = 0;
                    }
                }
                self->mPressedAt = now;
            } else {
                s32 gap = now - self->mPressedAt;

                if (gap < 0) {
                    self->mPressedAt = now;
                } else {
                    self->mPressGap = gap;
                    self->mPressedAt = now;
                    self->mEvenPresses = 0;
                    self->mIsCheating = 0;
                    self->mLater = 0;
                    self->mSooner = 0;
                }
            }
        }
    }
}

/* His body isn't drawn in first person. */
static void TortureHideBody(Torture* self) {
    if (self->mHideTime == 0) {
        return;
    }
    if (self->mHideTime > 0) {
        if (FirstPersonFlag[0] == 0) {
            if (--self->mHideTime == 0) {
                self->mBody.mObject->mFlags &= ~0x3000;
            }
        }
    } else {
        if (FirstPersonFlag[0] != 0) {
            if (++self->mHideTime == 0) {
                self->mBody.mObject->mFlags |= 0x3000;
            }
        }
    }
}

/* 1: a direction is held with one of the sticks, not with the cross. */
static s32 PadUsesStick(Pad* pad) {
    s32 i;
    u8* at;

    if ((pad->mButtons & kPadDirections) == 0) {
        return 0;
    }
    at = &pad->mRightX;
    for (i = 0; i < 4; i++) {
        if (*at < 0x7F || *at > 0x81) {
            return 1;
        }
        at++;
    }
    return 0;
}

/* The player turns his head in first person. */
static void TortureTurnHead(Torture* self) {
    if (!TortureHas(self, kTortureFirstPerson)) {
        self->mControl.mTurn.y = 0;
        self->mControl.mTurn.z = 0;
        self->mControl.mTurn.x = self->mPitch;
        self->mControl.mRotation = self->mControl.mTurn;
        self->mLook = self->mControl.mRotation;
    } else if (!TortureHas2(self, kTortureHeadStill)) {
        s16 buttons;
        Pad* pad;
        u8 up;
        s32 pitch;
        s32 yaw;

        pad = self->mPad;
        buttons = pad->mButtons;
        up = pad->mLeftY;
        if (pad->mPressed & kPadDirections) {
            SoundPlayAt(0x75D, &self->mControl.mPosition, 1);
        }
        if (PadUsesStick(pad)) {
            pitch = self->mPitch;
            if (buttons & kPadUp) {
                pitch -= (u8)(0x7F - up) * 640 / 0x7F;
            } else if (buttons & kPadDown) {
                pitch += (u8)(up - 0x81) * 640 / 0x7F;
            }
            self->mLook.x = pitch;
            yaw = 0;
            if (buttons & kPadLeft) {
                yaw = (u8)(0x7F - pad->mLeftX) * 320 / 0x7F;
            } else if (buttons & kPadRight) {
                yaw = -((u8)(pad->mLeftX - 0x81) * 320 / 0x7F);
            }
            self->mLook.y = yaw;
        } else {
            pitch = self->mPitch;
            if (buttons & kPadUp) {
                pitch -= 640;
            } else if (buttons & kPadDown) {
                pitch += 640;
            }
            self->mLook.x = pitch;
            yaw = 0;
            if (buttons & kPadLeft) {
                yaw = 320;
            } else if (buttons & kPadRight) {
                yaw = -320;
            }
            self->mLook.y = yaw;
        }
        if (self->mLook.x < -1000) {
            self->mLook.x = -1000;
        }
        if (self->mLook.x > self->mControl.mTurn.x + 438) {
            self->mLook.x = self->mControl.mTurn.x + 438;
        }
    }
}

static void TortureFirstPersonOn(Torture* self) {
    TortureSet(self, kTortureFirstPerson);
    if (FirstPersonFlag[0] < 1) {
        FirstPersonFlag[0] = 1;
        TortureHideIn(self, -4);
    } else {
        TortureHideIn(self, -1);
    }
}

static void TortureFirstPersonOff(Torture* self) {
    Vec4 eye = {-10954.0f, 3395.0f, 959.0f, 0.0f};

    TortureClear(self, kTortureFirstPerson);
    self->mCamera->mEye = eye;
    self->mCamera->mTarget.x = NECK.x;
    self->mCamera->mTarget.y = NECK.y;
    self->mCamera->mTarget.z = NECK.z;
    FirstPersonFlag[0] = 0;
    TortureHideIn(self, 4);
}

static void TortureChooseView(Torture* self) {
    if (TortureHas2(self, kTortureOnlyFirstPerson)) {
        if (!TortureHas(self, kTortureFirstPerson)) {
            TortureFirstPersonOn(self);
        }
    } else if (TortureHas2(self, kTortureNoFirstPerson)) {
        if (TortureHas(self, kTortureFirstPerson)) {
            TortureFirstPersonOff(self);
        }
    } else if (self->mPad->mButtons & kPadR1) {
        if (!TortureHas(self, kTortureFirstPerson)) {
            TortureFirstPersonOn(self);
            self->mR1Held = 1;
        }
    } else if (TortureHas(self, kTortureFirstPerson)) {
        TortureFirstPersonOff(self);
        self->mR1Held = 0;
    }
}

/* 1: the player gives up. */
static s32 TortureGivesUp(Torture* self) {
    if (TortureHas(self, kTortureNoGivingUp)) {
        return 0;
    }
    if (self->mPad->mPressed & kPadSelect) {
        self->mPhase = kTortureGivesUp;
        self->mPhaseTime = 0;
        return 1;
    }
    return 0;
}

/* The bed goes to that angle, or stays at his. */
static void TortureTurnBed(Torture* self, s32 angle) {
    Message message;
    s32 words[2];

    message.mWords = words;
    if (TortureHas2(self, kTortureTurnsBed)) {
        message.mTo = kBedName;
        message.mWordCount = 2;
        message.mWords[0] = kSayTurn;
        message.mWords[1] = ABS(angle) < 0x800 ? angle : self->mControl.mRotation.x;
        MessageSend(&message);
    }
}

static void TortureTellTorturer(Torture* self, s32 what, s32 value) {
    Message message;
    s32 words[2];

    message.mWords = words;
    message.mTo = kTorturerName;
    message.mWordCount = 2;
    message.mWords[0] = what;
    message.mWords[1] = value;
    MessageSend(&message);
}

/* way < 0: the bar of the time fills up, 0: it runs down, 1: it is empty. */
static void TortureSetTime(Torture* self, s32 time, s32 way) {
    s32 left;
    s32 all = self->mRoundTimes[self->mRound];

    if (way < 0) {
        left = time * 4;
        if (left > all) {
            left = all;
        }
    } else if (way == 0) {
        left = all - time;
        if (all == left) {
            left = all - 1;
        }
    } else {
        left = 0;
    }
    if (time == 0) {
        fn_7F27E638(&self->mTimeBar);
    }
    self->mTimeBar.mLife = left;
}

static s32 TortureShowLife(Torture* self) {
    fn_7F27E314(&self->mLifeBar, "LIFE", 16, 160, 4, gState->mLife, gState->mMaxLife, 0, 30, 0);
    fn_7F27E4C4(&self->mLifeBar, 0);
    fn_7F27E0C8(&self->mLifeBar);
    fn_7F27E638(&self->mLifeBar);
    return 0;
}

static s32 TortureShowTime(Torture* self, s32 time) {
    fn_7F27E314(&self->mTimeBar, "Time", 16, time, 3, 0, time, 0, 30, 6);
    fn_7F27E4C4(&self->mTimeBar, 3);
    fn_7F27E0C8(&self->mTimeBar);
    return 0;
}

/* A message can say that the act is over. */
static void TortureReadDone(Torture* self) {
    s32 count = self->mControl.mMessageCount;
    Message* message;

    if (count != 0) {
        s32 i;

        message = self->mControl.mMessages + count - 1;
        for (i = count; i > 0; i--, message--) {
            switch (message->mWords[0]) {
            case 4:
                TortureSet2(self, kTortureDone);
                break;
            }
        }
    }
}

static void TortureActLeave(Torture* self, s32 time) {
    if (time == 0) {
        fn_7F1F3158(0, 0, 0, 0, 1, 0, 56, -1, &self->mControl.mPosition);
        SpeechClear();
        self->mLine = 0;
        if (self->x888_ != NULL) {
            ActorEndIfAlive(self->x888_);
        }
        self->x888_ = NULL;
    }
    if (time == 64) {
        FirstPersonFlag[0] = 0;
        if (self->mEndScript >= 0) {
            ScriptCall(self->mEndScript, NULL);
        }
    }
}

/* What he says while he hangs there: by himself, and once each for the buttons the player tries. */
static void TortureTalk(Torture* self) {
    if (gPads[0].mPressed & kPadCircle || gPads[0].mPressed & 0x100000) {
        TortureSetAct(self, TortureActLeave);
        return;
    }
    switch (self->mStep) {
    case 0:
        if (self->x888_ == NULL) {
            self->x888_ = fn_7F0DC5AC();
        }
        if (++self->mCount == 400) {
            self->mCount = 0;
            self->mStep++;
        }
        break;
    case 1:
        SpeechAddVoice(self->mVoices[self->mLine + 3]);
        SpeechAddText(self->mTexts[self->mLine + 3]);
        self->mLine++;
        self->mStep = 2;
        break;
    case 2:
        if (SpeechHasEnded()) {
            if (self->mLine == 4) {
                TortureSet2(self, kTortureDone);
            } else {
                self->mStep = 3;
            }
        }
        break;
    case 3:
        if ((self->mFlags2 & kTortureSaidAll) != kTortureSaidAll) {
            self->mCount = 150;
            self->mStep = 4;
        } else {
            self->mCount = 0;
            self->mStep = 1;
        }
        break;
    case 4:
        if (--self->mCount == 0) {
            self->mStep = 1;
        } else {
            u64 buttons = self->mPad->mButtons;
            s32 voice;
            s32 text;

            if (buttons != 0) {
                voice = -1;
                if (buttons & kPadDirections && !TortureHas2(self, kTortureSaid1)) {
                    voice = self->mVoices[2];
                    text = self->mTexts[2];
                    TortureSet2(self, kTortureSaid1);
                } else if (buttons & 0xF && !TortureHas2(self, kTortureSaid2)) {
                    voice = self->mVoices[0];
                    text = self->mTexts[0];
                    TortureSet2(self, kTortureSaid2);
                } else if (buttons & 0xE0 && !TortureHas2(self, kTortureSaid3)) {
                    voice = self->mVoices[1];
                    text = self->mTexts[1];
                    TortureSet2(self, kTortureSaid3);
                }
                if (voice >= 0) {
                    SpeechAddVoice(voice);
                    SpeechAddText(text);
                    self->mStep = 5;
                }
            }
        }
        break;
    case 5:
        if (SpeechHasEnded()) {
            self->mCount -= 400;
            if (self->mCount <= 0) {
                self->mCount = 0;
                self->mStep = 1;
            } else {
                self->mStep = 4;
            }
        }
        break;
    }
}

static void TortureWaitShort(Torture* self);

static void TortureHang(Torture* self) {
    HudFlagsSet(11);
    if (self->mKind == 0) {
        TortureTalk(self);
    } else {
        TortureWaitShort(self);
    }
}

static void TortureWaitShort(Torture* self) {
    if (++self->mCount == 90) {
        TortureSet2(self, kTortureDone);
    }
}

static void TortureListen(Torture* self) {
    TortureReadDone(self);
}

static void TortureListenByKind(Torture* self) {
    if (self->mKind == 0) {
        TortureListen(self);
    } else {
        TortureListen(self);
    }
}

/* Flashes from one part of his body to the next, on to the one after it, with their sounds. Uses the locals i, part, next and size. */
#define FLASH(count, at, frames)                                                                                   \
    for (i = 0; i < (count); i++) {                                                                                \
        part = RandomUnsigned(64) % 19;                                                                            \
        next = part + 1;                                                                                           \
        size = RandomBothWays() * 10.0f + 20.0f;                                                                   \
        fn_7F188BE8(&self->mBody.mObject->mParts[part].mMatrix.mRow[3],                                            \
                    &self->mBody.mObject->mParts[next].mMatrix.mRow[3],                                            \
                    &self->mBody.mObject->mParts[next + 1].mMatrix.mRow[3], size, 1.0f, &color, 1, frames);        \
        SoundPlayAt(0x54C, at, 0);                                                                                 \
        SoundPlayAt(0x4E, at, 0);                                                                                  \
    }

static void TortureActGiveUp(Torture* self, s32 time) {
    Vec4 color;
    s32 i;
    s32 part;
    s32 next;
    f32 size;

    color.x = 32.0f;
    color.y = 100.0f;
    color.z = 190.0f;
    color.w = 64.0f;
    if (time == 0) {
        TortureClear2(self, kTortureTurnsBed);
        if (self->mSparks != NULL) {
            ActorEnd(self->mSparks);
            self->mSparks = NULL;
        }
        TortureNothing(self);
        PadOff(0);
        SpeechClear();
        fn_80050B54(self->mScream, 3);
        SpeechAddLater(self->mVoices[2], 8);
        SpeechAddText(self->mTexts[2]);
        SoundCommandNow(0xFF0000FE);
        TortureSetMotion(self, 2, 4);
    }
    if (SpeechWasSaid(self->mVoices[2])) {
        TortureSetAct(self, TortureActCollapse);
    }
    if (TortureMotionDone(self) && self->mBody.mMotion->mLayers->mNumber == 2) {
        TortureSetMotion(self, 3, 4);
    }
    if (self->mFlags & kTortureCurrentFlows && time % 32 == 0) {
        FLASH(2, &self->mControl.mPosition, 16);
    }
}

/* Drops fly off a part of him. */
#define SPLASH(parts)                                                       \
    {                                                                       \
        s32 part = RandomUnsigned(64) % (parts);                            \
        Matrix matrix;                                                      \
                                                                            \
        matrix = self->mBody.mObject->mParts[part].mMatrix;                 \
        matrix.mRow[3].x += RandomSigned(128);                              \
        matrix.mRow[3].y += RandomSigned(128);                              \
        matrix.mRow[3].z += RandomSigned(128);                              \
        self->mSparks = fn_7F2600FC(40, &matrix, &zero, &speed, 25, 320.0f, &spread, 10.0f); \
    }

static void TortureActCollapse(Torture* self, s32 time) {
    Vec4 spread = {50.0f, 50.0f, 50.0f, 0.0f};
    Vec4 zero = {0.0f, 0.0f, 0.0f, 1.0f};
    Vec4 speed = {20.0f, -30.0f, 30.0f, 0.0f};

    if (time == 0) {
        TortureTellTorturer(self, kSayPhase, 4);
        TortureSetMotion(self, 3, 4);
        if (self->mFlags & kTortureCurrentFlows) {
            SoundPlayFull(&self->mControl.mPosition, 0x759);
        }
    }
    if (self->mFlags & kTortureCurrentFlows && time < 96 && time & 1) {
        SPLASH(21);
    }
    TortureReadDone(self);
    if (time == 130) {
        fn_7F1F3158(1, 0, 0, 0, 1, 0, 56, -1, &self->mControl.mPosition);
    }
    if (time == 186) {
        TortureSet2(self, kTortureDone);
    }
}

static void TortureActHang(Torture* self, s32 time) {
    if (time == 0) {
        fn_7F1F3158(1, 0, 0, 0, 0, 0, 256, -1, &self->mControl.mPosition);
        TortureSetMotion(self, 0, 1);
        self->mControl.mTurn.x = self->mControl.mRotation.x = self->mPitch = kPitchHanging;
        TortureSet2(self, kTortureOnlyFirstPerson);
    }
    TortureHang(self);
}

static const u8 sBump[12] = {0, 1, 3, 2, 0, 0x76, 3, 4, 0, 0, 0, 0};
static const u8 sBump2[12] = {1, 9, 1, 0x15, 1, 0xD5, 3, 8, 0, 0, 0, 0};

static void TortureActTurn(Torture* self, s32 time) {
    s32 most = self->mKind == 0 ? -19 : 0;

    if (time == 0) {
        TortureSet2(self, kTortureOnlyFirstPerson);
        TortureSetMotion(self, 0, 4);
        NewPadVibration(sBump, 1);
        NewPadVibration(sBump2, 2);
        SoundPlayFull(&self->mControl.mPosition, 0x754);
    }
    self->mPitch = time * 3 + kPitchHanging;
    if (self->mPitch > most) {
        self->mPitch = most;
    }
    self->mControl.mTurn.x = self->mPitch;
}

static void TortureActTurnBack(Torture* self, s32 time) {
    if (time == 0) {
        ScriptCall(self->mCurrentScript, NULL);
        TortureSetMotion(self, 0, 4);
        NewPadVibration(sBump, 1);
        NewPadVibration(sBump2, 2);
        SoundPlayFull(&self->mControl.mPosition, 0x754);
    }
    self->mPitch = time * -3;
    if (self->mPitch < kPitchHanging) {
        if (self->mStep == 0) {
            self->mStep = 1;
        }
        self->mPitch = kPitchHanging;
    }
    self->mControl.mTurn.x = self->mPitch;
    if (time == 180) {
        TortureSet2(self, kTortureOnlyFirstPerson);
        FirstPersonFlag[0] = 2;
    }
    if (time == 400) {
        self->mFade = fn_7F1F3158(0, 255, 255, 255, 0, 0, 64, -1, &self->mControl.mPosition);
    }
    if (time == 320) {
        PadOff(0);
        SoundPlay(0, 63, 0x75A);
    }
    if (time == 500) {
        TortureSet2(self, kTortureDone);
    }
}

static void TortureActListen(Torture* self, s32 time) {
    if (time == 0) {
        TortureClear2(self, kTortureOnlyFirstPerson);
        TortureSetMotion(self, 0, 4);
        self->mPitch = 10;
    }
    TortureListenByKind(self);
}

/* A round: the machine is set for two seconds, then the current flows for mRoundTimes. */
static void TortureActCurrent(Torture* self, s32 time) {
    Vec4 color;
    s32 part;
    s32 next;
    f32 size;
    s32 beat;
    s32 start;
    s32 i;
    s32 yaw;
    s32 step;

    color.x = 32.0f;
    color.y = 100.0f;
    color.z = 190.0f;
    color.w = 64.0f;
    if (time == 0) {
        PadMaskOutMore(0, kPadR1);
        TortureClear2(self, kTortureOnlyFirstPerson);
        self->mPitch = 10;
        self->mControl.mPosition.y = 1300.0f;
        TortureTellTorturer(self, kSayStop, 9);
        self->mView = self->mViewFrom;
        self->mView.z = 0;
        ScriptCall(self->mCurrentScript, NULL);
        CameraSetDistance(self->mCamera, self->mViewFrom.z);
        CameraSetAngles(self->mCamera, &self->mView);
        self->mBody.mObject->mParts[12].mMatrix.mRow[3] = self->mCamera->mTarget;
        self->mCount2 = 0;
    }
    if (self->mRound == 0) {
        start = 32;
    } else {
        start = 0;
    }
    if (time == start + 32 && self->mRound == 0) {
        fn_7F0A82EC(self);
    }
    if (time == start + 32 || time == start + 42 || time == start + 64) {
        SoundPlay(0, 63, 0x758);
    }
    if (time == start + 108) {
        SoundPlay(0, 63, 0x756);
    }
    if (time - (start + 136) < 0) {
        TortureSetTime(self, time, -1);
    } else {
        TortureSetTime(self, time - (start + 136), 0);
    }
    if (time >= start + 136) {
        if (!fn_80051BB0(self->mHum, 0, 0)) {
            self->mHum = SoundStartWith(0x83E, 63, NULL, 37, 0);
        }
        self->mFlags |= kTortureCurrentFlows;
        beat = time % 16;
        if (beat == 0) {
            FLASH(1, &self->mBody.mObject->mParts[next].mMatrix.mRow[3], 4);
        }
        if (beat == 3) {
            FLASH(1, &self->mBody.mObject->mParts[next].mMatrix.mRow[3], 4);
        }
        if (beat == 7) {
            FLASH(1, &self->mBody.mObject->mParts[next].mMatrix.mRow[3], 4);
        }
        if (beat == 11) {
            FLASH(1, &self->mBody.mObject->mParts[next].mMatrix.mRow[3], 4);
        }
        if (beat == 15) {
            FLASH(1, &self->mBody.mObject->mParts[next].mMatrix.mRow[3], 4);
        }
        if (time == start + 136) {
            self->mPressEnd = self->mRoundTimes[self->mRound] + 64;
            TortureSet2(self, kTorturePresses);
            self->mScream = SoundStartWith(0x6F5, 63, &self->mControl.mPosition, 0, 0);
            self->mControl.mPosition = self->mPlace;
            TortureSetMotion(self, gFrames & 1 ? 1 : 7, 4);
            PadMaskIn(0, kPadR1);
        }
        if ((time - 136 - start) % 30 == 0) {
            lbl_80580B44->mDamage->mLife -= self->mRoundPains[self->mRound] / 8;
        }
        if (time >= start + 136 + self->mRoundTimes[self->mRound]) {
            SoundCommandNow(0xFF0000FE);
            self->mFlags &= ~kTortureCurrentFlows;
            /* for a machine's presses it goes on until he is dead */
            if (self->mIsCheating && lbl_80580B44->mDamage->mLife > 0) {
                if (time == start + 136 + self->mRoundTimes[self->mRound]) {
                    self->mScream = SoundStartWith(0x6F5, 63, &self->mControl.mPosition, 0, 0);
                }
            } else if (lbl_80580B44->mDamage->mLife <= 0) {
                TortureClear2(self, kTorturePresses);
                self->mPressTime = 0;
                TortureSetAct(self, TortureActDie);
                lbl_8057F918 = 1;
            } else {
                PadMaskOutMore(0, kPadR1);
                TortureSetAct(self, TortureActAfter);
                if (fn_80051BB0(self->mHum, 0, 0)) {
                    fn_80050B54(self->mHum, 0);
                    self->mHum = 0;
                }
            }
        } else {
            gPadMotors2[0] = RandomUnsigned(3) + 5;
            gPadMotors[0] = RandomUnsigned(3) + 5;
            if (self->mCount == 0) {
                SoundPlay(0, 63, 0x755);
                self->mCount = RandomUnsigned(4096) % 11 + 2;
            } else {
                self->mCount--;
            }
            switch (self->mStep) {
            case 0:
                step = (self->mViewTo.y - self->mViewFrom.y) / self->mViewFrames[1];
                yaw = self->mView.y + step;
                if (yaw > self->mViewTo.y) {
                    yaw = self->mViewTo.y;
                    self->mStep++;
                }
                self->mView.y = yaw;
                break;
            case 1:
                if (++self->mCount2 == 64) {
                    self->mStep++;
                    self->mCount2 = 0;
                }
                break;
            case 2:
                step = (self->mViewFrom.y - self->mViewTo.y) / self->mViewFrames[1];
                yaw = self->mView.y + step;
                if (yaw < self->mViewFrom.y) {
                    yaw = self->mViewFrom.y;
                    self->mStep++;
                }
                self->mView.y = yaw;
                break;
            case 3:
                if (++self->mCount2 == 64) {
                    self->mStep = 0;
                    self->mCount2 = 0;
                }
                break;
            }
            CameraSetAngles(self->mCamera, &self->mView);
            CameraPlaceEye(self->mCamera, &self->mCamera->mTarget, &self->mCamera->mAngles, &self->mCamera->mDistance);
            if (TortureMotionDone(self)) {
                self->mControl.mPosition = self->mPlace;
            }
        }
    }
}

static void TortureActAfter(Torture* self, s32 time) {
    Vec4 spread = {50.0f, 50.0f, 50.0f, 0.0f};
    Vec4 zero = {0.0f, 0.0f, 0.0f, 1.0f};
    Vec4 speed = {20.0f, -20.0f, 30.0f, 0.0f};

    if (time == 0) {
        TortureTellTorturer(self, kSayStop, 7);
        TortureSetMotion(self, 2, 4);
        SoundPlayFull(&self->mControl.mPosition, 0x759);
    }
    TortureSetTime(self, 0, 1);
    if (time < 8) {
        EaseFAllBy4(&self->mControl.mPosition, &self->mPlace, 3);
    }
    if (time < 96 && time & 1) {
        SPLASH(21);
    }
    if (TortureMotionDone(self)) {
        if (self->mSparks != NULL) {
            ActorEnd(self->mSparks);
            self->mSparks = NULL;
        }
        self->mRound++;
        fn_7F27E1C0(&self->mTimeBar);
        TortureShowTime(self, self->mRoundTimes[self->mRound]);
        if (self->mRound != (s32)self->mRounds) {
            TortureTellTorturer(self, kSayStop, 7);
            TortureTellTorturer(self, kSaySpeak, self->mRound + 2);
        }
        TortureSetAct(self, TortureActBetween);
    }
}

static void TortureActBetween(Torture* self, s32 time) {
    s32 rounds = self->mRounds;

    if (time == 0) {
        TortureSetMotion(self, 3, 4);
        if (self->mRound < 3 && self->mRoundScript >= 0) {
            ScriptArgs args;
            s32 round;

            args.mCount = 1;
            args.mValues = &round;
            round = self->mRound == rounds ? 0 : self->mRound;
            ScriptCall(self->mRoundScript, &args);
        }
    }
    if (self->mRound != rounds) {
        if (self->mStep == 0 && !TortureHas2(self, kTorturePresses) && self->mCount == 1) {
            RandomUnsigned(16);
            TortureTellTorturer(self, kSayWork, 0);
            TortureTellTorturer(self, kSaySpeak, self->mRound + 8);
            self->mStep = 1;
        }
        if (SpeechHasEnded()) {
            self->mCount++;
        }
        if (self->mCount == 2) {
            TortureSetAct(self, TortureActCurrent);
        }
    } else {
        if (self->mStep == 0 && !TortureHas2(self, kTorturePresses)) {
            TortureSet(self, kTortureNoGivingUp);
            HudFlagsSet(0);
            fn_7F0A844C(self);
            TortureTellTorturer(self, kSayPhase, 2);
            self->mStep = 1;
        }
        if (self->mStep != 0) {
            TortureReadDone(self);
        }
    }
}

static const u8 sDying[12] = {7, 0xA, 3, 0x14, 2, 0x28, 1, 0x3C, 4, 0xA, 0, 0};
static const u8 sDying2[12] = {7, 0xA, 3, 0x14, 2, 0x28, 1, 0x3C, 4, 0xA, 0, 0};

static void TortureActDie(Torture* self, s32 time) {
    Vec4 spread = {50.0f, 50.0f, 50.0f, 0.0f};
    Vec4 zero = {0.0f, 0.0f, 0.0f, 1.0f};
    Vec4 speed = {100.0f, -30.0f, 0.0f, 0.0f};

    if (time == 0) {
        NewPadVibration(sDying, 1);
        NewPadVibration(sDying2, 2);
        PadOff(0);
        SoundPlay(0, 63, 0x1A);
        gState->x15dc_ = 7;
        TortureSetMotion(self, 4, 4);
        TortureSet2(self, kTortureDead);
        fn_7F0A844C(self);
    }
    if (time < 8) {
        EaseFAllBy4(&self->mControl.mPosition, &self->mPlace, 3);
    }
    if (time < 96 && time & 1) {
        SPLASH(16);
    }
    switch (self->mStep) {
    case 0:
        if (TortureMotionDone(self)) {
            if (self->mSparks != NULL) {
                ActorEnd(self->mSparks);
                self->mSparks = NULL;
            }
            self->mStep++;
            TortureSetMotion(self, 5, 4);
        }
        break;
    case 1:
        if (++self->mCount == 32) {
            self->mStep++;
            PadOn(0);
            ScriptEventCall(kScriptEventE);
            PlayOver(self);
            gPlayStopWait = 4;
            HudFlagsSet(0);
        }
        break;
    }
}

/* Each press gives him some life back. */
static void TorturePress(Torture* self, s32 time) {
    if (self->mPad->mPressed & kPadSquare && self->mIsCheating == 0) {
        lbl_80580B44->mDamage->mLife += 2;
    }
    if (lbl_80580B44->mDamage->mLife > gState->mMaxLife) {
        lbl_80580B44->mDamage->mLife = gState->mMaxLife;
    }
    if (time == self->mPressEnd) {
        TortureClear2(self, kTorturePresses);
        self->mPressTime = 0;
    }
}

/* The script tells it the rounds. */
static void TortureMessages(Torture* self) {
    Message* message;
    s32 count = MessagesFor(kTortureName, &message);
    s32 i;

    while (count-- > 0) {
        switch (message->mWords[0]) {
        case 0:
            self->mRound = 0;
            self->mRounds = message->mWords[1];
            TortureSet2(self, kTortureTold);
            break;
        case 3:
            for (i = 1; i < message->mWordCount; i++) {
                self->mRoundTimes[i - 1] = message->mWords[i];
            }
            TortureSet2(self, kTortureTold);
            fn_7F27E1C0(&self->mTimeBar);
            TortureShowTime(self, self->mRoundTimes[self->mRound]);
            break;
        case 2:
            for (i = 1; i < message->mWordCount; i++) {
                self->mRoundPains[i - 1] = message->mWords[i];
            }
            TortureSet2(self, kTortureTold);
            break;
        case 1:
            self->x69c_ = message->mWords[1];
            TortureSet2(self, kTortureTold);
            break;
        case 4:
            break;
        }
        message++;
    }
}

static void TorturePhaseWait(Torture* self) {
    if (self->mPhaseTime == 0) {
        TortureSet2(self, kTortureTurnsBed);
        TortureSetAct(self, TortureActHang);
    }
    if (TortureHas2(self, kTortureDone)) {
        TortureClear2(self, kTortureDone);
        self->mPhase = kTortureTurns;
        self->mPhaseTime = 0;
    }
}

static void TorturePhaseTurn(Torture* self) {
    if (self->mPhaseTime <= 1) {
        gTortureKind = 1;
    }
    if (self->mPhaseTime < 40 && (self->mPhaseTime == 1 || self->mPhaseTime == 23 || self->mPhaseTime == 33)) {
        SoundPlay(0, 63, 0x758);
    }
    if (self->mPhaseTime == 40) {
        if (self->x888_ != NULL) {
            ActorEndIfAlive(self->x888_);
            self->x888_ = NULL;
        }
        TortureSet2(self, kTortureTurnsBed);
        TortureSetAct(self, TortureActTurn);
    }
    if (self->mPhaseTime == 39) {
        fn_7F1F3158(0, 0, 0, 0, 1, 0, 60, -1, &self->mControl.mPosition);
    }
    if (self->mPhaseTime == (self->mKind == 0 ? 100 : 100)) {
        if (self->mKind == 0 && self->mEndScript >= 0) {
            FirstPersonFlag[0] = 0;
            ScriptCall(self->mEndScript, NULL);
        } else {
            TortureClear2(self, kTortureTurnsBed);
            self->mPhase = kTortureTalks;
            if (self->mKind > 0) {
                self->mBody.mObject->mFlags &= ~0x3000;
            }
            self->mPhaseTime = 0;
        }
    }
}

static void TorturePhaseTurnBack(Torture* self) {
    if (self->mPhaseTime <= 1) {
        TortureSet2(self, kTortureTurnsBed);
        TortureSetAct(self, TortureActTurnBack);
    }
    if (TortureHas2(self, kTortureDone)) {
        TortureClear2(self, kTortureDone | kTortureTurnsBed);
        self->mPhase = kTortureEnds;
        self->mPhaseTime = 0;
    }
}

static void TorturePhaseEnd(Torture* self) {
    if (self->mPhaseTime <= 1) {
        if (self->mEndScript >= 0) {
            ScriptCall(self->mEndScript, NULL);
            ActorEnd(self);
        }
    }
}

static void TorturePhaseTalk(Torture* self) {
    if (self->mPhaseTime <= 1) {
        TortureSetAct(self, TortureActListen);
    }
    if (self->mPhaseTime == 30) {
        TortureFirstPersonOff(self);
    }
    if (TortureHas2(self, kTortureDone)) {
        TortureClear2(self, kTortureDone);
        PadOn(0);
        self->mPhase = kTortureCurrent;
        self->mPhaseTime = 0;
    }
}

static void TorturePhaseCurrent(Torture* self) {
    if (self->mPhaseTime <= 1) {
        TortureSetAct(self, TortureActCurrent);
    }
    if (!TortureGivesUp(self) && TortureHas2(self, kTortureDone)) {
        TortureClear2(self, kTortureDone);
        self->mLine = 0;
        self->mPhase = kTortureTurnsBack;
        self->mPhaseTime = 0;
    }
}

static void TorturePhaseGiveUp(Torture* self) {
    if (self->mPhaseTime <= 1) {
        fn_7F0A844C(self);
        PadOff(0);
        HudFlagsSet(8);
        HudFlagsSet(0x40000);
        TortureSet2(self, kTortureTurnsBed);
        TortureSetAct(self, TortureActGiveUp);
    }
    if (TortureHas2(self, kTortureDone)) {
        self->mEndScript = self->mGiveUpScript;
        TortureClear2(self, kTortureDone | kTortureTurnsBed);
        PadOn(0);
        self->mPhase = kTortureEnds;
        self->mPhaseTime = 0;
    }
}

static void TortureFrame(Torture* self) {
    TortureMessages(self);
    switch (self->mPhase) {
    case kTortureWaits:
        TorturePhaseWait(self);
        break;
    case kTortureTurns:
        TorturePhaseTurn(self);
        break;
    case kTortureTalks:
        TorturePhaseTalk(self);
        break;
    case kTortureCurrent:
        TorturePhaseCurrent(self);
        if (self->mPhase == kTortureGivesUp) {
            self->mPhaseTime = 1;
            TortureClear2(self, kTortureDone);
            goto givesUp;
        }
        break;
    case kTorturePhase4:
        break;
    case kTortureTurnsBack:
        TorturePhaseTurnBack(self);
        break;
    case kTortureGivesUp:
    givesUp:
        TorturePhaseGiveUp(self);
        break;
    case kTortureEnds:
        TorturePhaseEnd(self);
        break;
    }
    if (self->mPhaseTime < 16000) {
        self->mPhaseTime++;
    }
    SpeechUpdate();
    TortureTurnBed(self, 4000);
    TortureHideBody(self);
    TortureRunAct(self);
    TortureRunPresses(self);
    TortureChooseView(self);
    TortureTurnHead(self);
}
