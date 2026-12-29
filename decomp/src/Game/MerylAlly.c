#include "Engine/GameState.h"
#include "Engine/Resource.h"
#include "Engine/Script.h"
#include "Game/Camera.h"
#include "Game/Effects.h"
#include "Game/Font.h"
#include "Game/GameTask.h"
#include "Game/Gear.h"
#include "Game/Items.h"
#include "Game/MantisThing.h"
#include "Game/MerylAlly.h"
#include "Game/Situation.h"
#include "Game/SoundPlace.h"
#include "Game/SpeechQueue.h"
#include "Game/StageTexts.h"
#include "Game/Status.h"

/* Meryl at Snake's side: made by the script, her frame, her end, and what hits her. What she does is in MerylAllyActs.c and
 * MerylAllyMoves.c. */

extern s32 gAllyIsScene1Or2;        /* 80558EBC */
extern s32 gAllyLife;               /* 80558F14 */

void* fn_7F19CE98(s32 width, s32 height, s32 r5);           /* an actor with a picture that texts are drawn into */
void fn_7F19C738(void* window);                             /* clears it */
s32 fn_7F19C814(void* window, s32 r4, s32 r5, s32 width, s32 height, s32 r8, s32 r9, const char* text);     /* how wide it came out */
void fn_7F19C9BC(void* window, s32 left, s32 top, s32 right, s32 bottom, s32 r8, s32 r9, s32 width, s32 height, u32 color);


static void AllyMoveMark(MerylAlly* self);
static void AllyCopyLife(MerylAlly* self);
static void AllyShake(MerylAlly* self);
static s32 AllyInit(MerylAlly* self, s32 name, s32 map);
static void AllyInitControl(Control* control, s32 name, s32 map);
static void AllyInitBody(Body* body, s32 name, Control* control, Lighting* light);
static s32 AllyInitLifeBar(MerylAlly* self);
static s32 AllyInitMark(MerylAlly* self);
static void AllyHeld(MerylAlly* self);
static void AllyInitCamera(MerylAlly* self);

/* How she fell, for others. -1: she isn't there or hasn't fallen. */
s32 fn_7F07AA00(void) {
    if (gMerylAlly != NULL) {
        switch (gMerylAlly->mFall) {
        case 1:
            return 0;
        case 3:
            return 1;
        case 2:
            return 2;
        }
    }
    return -1;
}

/* Puts bits into Snake's status, the counterpart of SnakeStatusClear. */
void fn_7F07AA5C(u64 bits, u64 bits2) {
    gSnakeStatus |= bits;
    gSnakeStatus2 |= bits2 & 0x7FFFFFFFFFFFFFFFULL;
}

static void AllyTurnBones(MerylAlly* self) {
    s32 i;

    for (i = 0; i < 21; i++) {
        BodyTurnBone(&self->mBody, &self->mTurns[i], i);
    }
}

static s32 sAllySwings = 1;

static void AllyUpdate(MerylAlly* self) {
    if (fn_7F07D0F4(self, 1)) {
        lbl_80580780 = 1;
        lbl_80558EF4 = 1;
    } else {
        lbl_80558EF4 = 0;
        lbl_80580780 = 0;
    }
    if (self->mScene == kAllyScene4) {
        fn_7F07BB50(&self->mTextWindow, &self->mTextX, 0);
    }
    self->mPad = gPads;
    fn_7F04291C(&self->mBody);
    fn_7F023170(&self->mControl);
    fn_7F0429C4(&self->mBody);
    self->mBody.mFlags &= ~1;
    LightsAt(&self->mControl.mPosition, &self->mLighting, NULL);
    self->mControl.mHeight = self->mBody.mHeight;
    AllyShake(self);
    self->mShakeAll = 0;
    self->mShakeStrength = 0;
    if (self->xfa8_ < 0.0f && self->mControl.mOnGround) {
        self->xfa8_ = 0.0f;
    }
    self->xfa8_ -= 16.0f;
    self->mControl.mTurn.z = 0;
    gAllyPosition = self->mControl.mPosition;
    self->mGunBits = 0;
    fn_7F08459C(self);
    fn_7F07E230(self);
    AllyHeld(self);
    AllyCopyLife(self);
    if (self->mTargets[0].mDamage->x16_ <= 0) {
        fn_7F03C1CC(&self->mMark, 2);
    }
    AllyMoveMark(self);
    AllyTurnBones(self);
    self->mControl.mTurn.x &= 0xFFF;
    if (self->mControl.mTurn.x > 0x800) {
        self->mControl.mTurn.x -= 0x1000;
    }
    if (self->mCamera != NULL) {
        Camera* now = ViewCamera(self->mCamera->mView);
        Camera* camera = self->mCamera;

        if ((camera->mIsOn || now == camera)
            && (camera->mPriority <= now->mPriority
                || (camera->mPriority == now->mPriority && camera->mStarted <= now->mStarted))) {
            ViewChange(camera->mView);
        } else if (gCameraWork->mViews[camera->mView].mFlags & 0x1000) {
            ViewChange(camera->mView);
        }
    }
    if (sAllySwings) {
        if (self->mSwing[0] != NULL) {
            fn_7F306938(self->mSwing[0]);
        }
        if (self->mSwing[1] != NULL) {
            fn_7F306938(self->mSwing[1]);
        }
    }
    gAllyLife = self->mTargets[0].mDamage->mLife;
    fn_7F0B1F28(self->mTargets, &self->mTouch, &self->mBody, &self->mControl);
    gMerylAlly = self;
    gAllyControl = &self->mControl;
}

static void AllyEnd(MerylAlly* self) {
    gMerylAlly = NULL;
    lbl_80558EF4 = 0;
    if (self->mScene <= 1) {
        gAllyLife = self->mTargets[0].mDamage->mLife;
    } else if (self->mScene == kAllyScene4) {
        fn_7F07DD44(self);
    }
    if (self->mMode != kAllyDown) {
        lbl_80558F10 = self->x1214_;
    }
    if (self->mTargets[0].mDamage->mLife <= 0) {
        gMerylLife = gState->mMaxLife;
        gMerylStamina = gState->mMaxLife;
    } else {
        gMerylLife = self->mTargets[0].mDamage->mLife;
        gMerylStamina = self->mTargets[0].mDamage->x16_;
    }
    fn_7F023E10(&self->mControl);
    fn_7F042AAC(&self->mBody);
    fn_7F27E1C0(&self->mLifeBar);
    TargetEnd(self->mTargets);
    if (self->x3cc_ != NULL) {
        ActorEndIfAlive(self->x3cc_);
    }
    if (self->mGun != NULL) {
        ActorEndIfAlive(self->mGun);
    }
    if (self->mStealth != NULL) {
        ActorEndIfAlive(self->mStealth);
    }
    fn_7F0259FC(self->mCamera);
    fn_7F2D23E8(self->mShake);
    SpeechClear();
    lbl_805577E8 = 0;
    if (self->mSwing[0] != NULL) {
        fn_7F306768(self->mSwing[0]);
    }
    if (self->mSwing[1] != NULL) {
        fn_7F306768(self->mSwing[1]);
    }
    if (self->mGear != NULL) {
        ActorEndIfAlive(self->mGear);
    }
    if (self->mTextWindow != NULL) {
        ActorEndIfAlive(self->mTextWindow);
        self->mTextWindow = NULL;
    }
}

static s32 AllyInitNothing(MerylAlly* self) {
    return 0;
}

static void AllyInitTargets(MerylAlly* self, TargetFunc hit, TargetFunc touched) {
    FigureTargetsSetup setup;
    Vec4 size = {370.0f, 800.0f, 370.0f, 0.0f};

    setup.mData = self;
    setup.mDamage = &self->mDamage;
    setup.mFunc = hit;
    setup.mTargets = self->mTargets;
    setup.mSize = &size;
    setup.mLife = self->mLife;
    setup.mStamina = self->mStamina;
    setup.x20_ = (Vec4*)self->xf50_;
    setup.mControl = &self->mControl;
    setup.mBody = &self->mBody;
    setup.mSide = 2;
    self->mTouch.xbc_ = 0x45791;
    setup.mTouch = &self->mTouch;
    setup.mTouchSide = 2;
    setup.mTouchFunc = touched;
    fn_7F0B1A5C(&setup, 1);
}

/* The most of the script's options. */
static s32 AllyInitOptions(MerylAlly* self) {
    s32 life;
    ScriptArgs args;
    s32 i, level;

    self->mGun = NewMerylAllyGun(&self->mControl, &self->mBody, 6, &self->mGunBits, 1);
    if (ScriptFind('x') != NULL) {
        for (i = 0; i < gState->mDifficulty / 10 - 1; i++) {
            ScriptNextNumber();
        }
        gAllyAim = ScriptNextNumber();
    }
    self->mShots = 7;
    gAllyState = &self->mState;
    fn_7F07CF30(self, fn_7F082350);
    fn_7F056DE8(&self->mWay, &self->mControl.mMap, &self->mControl.mPosition);
    self->mPad = gPads;
    self->mNextMode = -1;
    self->mStealth = NULL;
    if (ScriptFind('v') != NULL) {
        ScriptFloats3(ScriptMore(), (f32*)&self->mPost);
    }
    if (ScriptFind('s') != NULL) {
        self->mScene = ScriptValue(ScriptMore());
        if (self->mScene == 1 || self->mScene == 2) {
            gAllyIsScene1Or2 = 1;
        } else {
            gAllyIsScene1Or2 = 0;
        }
        if (self->mScene == kAllyScene4) {
            PadsExchange(0);
            gState->mItem = 0;
            gState->mWeapon = 0;
        }
    }
    if (ScriptFind('g') != NULL && ScriptValue(ScriptMore()) == 1) {
        fn_7F07D0AC(self, 0x400);
    }
    if (ScriptFind('m') != NULL) {
        self->mMode = ScriptValue(ScriptMore());
    }
    if (self->mMode == kAllyDown && self->mBody.mMotion->mLayers[0].mNumber != 8) {
        fn_7F042C94(&self->mBody, 0, 8, 0, 0xFFFFFF, 0);
    }
    if (ScriptFind('e') != NULL) {
        self->mOptionE = ScriptValue(ScriptMore());
    } else {
        self->mOptionE = -1;
    }
    if (ScriptFind('l') != NULL) {
        self->mLife = ScriptValue(ScriptMore());
        self->mStamina = gState->mMaxLife;
    }
    if (self->mLife <= 0) {
        self->mLife = gMerylLife;
        self->mStamina = gMerylStamina;
    }
    if (self->mLife < 33) {
        self->mLife = 33;
    }
    if (self->mStamina < 10) {
        self->mStamina = self->mLife;
    }
    args.mCount = 1;
    args.mValues = &life;
    life = self->mLife;
    if (self->mScripts[11] > 0) {
        ScriptCall(self->mScripts[11], &args);
    }
    if (self->mScene == 2 || self->mScene == kAllyScene4) {
        self->mLife = gState->mMaxLife;
        self->mStamina = gState->mMaxLife;
    }
    AllyInitTargets(self, fn_7F07BFCC, fn_7F07CB90);
    self->x1f8_ = fn_7F2D8CF0(self->mBody.mObject, 0xF13930);
    if (ScriptFind('j') != NULL) {
        level = 0;
        switch (gState->mDifficulty) {
        case 10:
            break;
        case 20:
            level = 1;
            break;
        case 30:
            level = 2;
            break;
        case 40:
            level = 3;
            break;
        case 50:
            level = 4;
            break;
        }
        self->mTag.mIsShown = 0;
        self->mTag.mPocket.mScripts[0] = ScriptNextNumber();
        {
            char* at = ScriptNextBlock();

            for (i = 0; i < level; i++) {
                at = ScriptNextBlock();
            }
            ScriptGoOnAt(at);
        }
        self->mTag.mNumber = ScriptNextNumber();
        self->mTag.mPocket.mName = ScriptNextString();
        ScriptNextString();
        ScriptNextNumber();
        self->mTag.mPocket.mChances[0] = 100;
        self->mTag.mPocket.mMost = 1;
        self->mTag.mPocket.mCount = 0;
        if (fn_7F37CE50(self->mTag.mNumber)) {
            self->mTag.mPocket.mCount = 1;
        } else {
            ActorLink(self, fn_7F17D79C(&self->mBody, &self->mTag.mIsShown));
            ActorLink(self, fn_7F2136D0(&self->mBody, 0x938048, &lbl_7F493220, &self->mTag.mIsShown));
        }
    } else {
        self->mTag.mNumber = -1;
        self->mTag.mPocket.mMost = 0;
        self->mTag.mPocket.mCount = 0;
    }
    self->mHurtKind = -1;
    return 0;
}

static void AllyReadAreas(MerylAlly* self) {
    char* at;
    s32 i;

    if (ScriptFind('t') != NULL) {
        s32* to;

        i = 0;
        to = self->mAreas;
        for (;;) {
            at = ScriptMore();
            if (at == NULL || i == 5) {
                break;
            }
            *to = ScriptValue(at);
            to++;
            i++;
        }
    } else {
        self->mAreas[0] = 0x2AE56F;
        self->mAreas[1] = 0xADDA69;
    }
}

static const s16 kVoices[19] = {0x13E0, 0x13E1, 0x13E2, 0x150F, 0x150E, 0x13E4, 0x13E5, 0x13E3, 0x13EB, 0x134, 0x135, 0x136, 0x137, 0x138,
                                0x12E, 0x12F, 0x130, 0x131, 0x132};

static void AllyReadTexts(MerylAlly* self) {
    char* at;
    s32 i;

    for (i = 0; i < 19; i++) {
        self->mVoices[i] = kVoices[i];
    }
    if (ScriptFind('c') != NULL) {
        s32* to;

        i = 0;
        to = self->mTexts;
        for (;;) {
            at = ScriptMore();
            if (at == NULL || i == 19) {
                break;
            }
            *to = ScriptValue(at);
            to++;
            i++;
        }
    }
}

static void AllyReadScripts(MerylAlly* self) {
    char* at;
    s32 i;

    if (ScriptFind('r') != NULL) {
        s32* to;

        i = 0;
        to = self->mScripts;
        for (;;) {
            at = ScriptMore();
            if (at == NULL || i == 12) {
                break;
            }
            *to = ScriptValue(at);
            to++;
            i++;
        }
    }
}

static void AllyReadSteps(MerylAlly* self) {
    char* at;
    s32 i;

    if (ScriptFind('f') != NULL) {
        s32* to;

        i = 0;
        to = self->mSteps;
        for (;;) {
            at = ScriptMore();
            if (at == NULL || i == 8) {
                break;
            }
            *to = ScriptValue(at);
            to++;
            i++;
        }
    }
}

static s32 AllyInit(MerylAlly* self, s32 name, s32 map) {
    Body* body;
    Control* control = &self->mControl;

    AllyInitControl(control, name, map);
    body = &self->mBody;
    gAllyBody = body;
    AllyInitBody(body, 0xF13930, control, &self->mLighting);
    if ((self->mSwing[0] = fn_7F306788(body->mObject, 21, 87, 87, 2)) == NULL) {
        return -1;
    }
    if ((self->mSwing[1] = fn_7F306788(body->mObject, 22, 87, 87, 12)) == NULL) {
        return -1;
    }
    self->mBody.mObject->mLight->mPlaces.mRow[3].x = 0.0f;
    self->mBody.mObject->mLight->mPlaces.mRow[3].y = 0.0f;
    self->mBody.mObject->mLight->mPlaces.mRow[3].z = 0.0f;
    self->mShake = fn_7F2D2410(control, &self->mBody);
    AllyReadScripts(self);
    if (AllyInitOptions(self) < 0) {
        return -1;
    }
    if (AllyInitNothing(self) < 0) {
        return -1;
    }
    AllyInitLifeBar(self);
    AllyInitMark(self);
    self->x10dc_ = 0;
    AllyReadTexts(self);
    AllyReadSteps(self);
    AllyReadAreas(self);
    self->mBlowKind = 0;
    self->mStrikesBack = 0;
    gAllyFalls = 0;
    NewButtonsOff();
    self->mGear = MerylGear(body);
    self->x1220_ = 0;
    if (self->mScene == kAllyScene4) {
        ActorLink(self, HairNew(0x3BF8E, 0x2916F0, 14, body, &lbl_7F493220, &gNoAngles, 0, 0, 0xF6172D, 1.5f));
        fn_7F07B92C(&self->mTextWindow, &self->mTextX);
    } else {
        ActorLink(self, HairNew(0x3BF8E, 0x79F80D, 14, body, &lbl_7F493220, &gNoAngles, 0, 0, 0xF6172D, 1.5f));
    }
    self->mMarksKind = 0;
    ActorLink(self, self->mMarks = fn_7F22DD68(&self->mBody.mObject->mParts[12], &self->mTargets[2], &self->mControl));
    AllyInitCamera(self);
    self->mFirstPersonMost = (60 - gState->mDifficulty) * 6;
    PadWatchOther(1, PadActive());
    return 0;
}

void fn_7F07B92C(void** window, s32* x) {
    char* text;

    *window = fn_7F19CE98(720, gFontMargin + 110, 0);
    fn_7F19C738(*window);
    switch (GameLanguage) {
    case 0:
        text = StageText(0x5662AB, 0);
        fn_7F0B9990(0, 40, 350, 0);
        break;
    case 1:
        fn_7F0B9990(0, 40, 350, 0);
        text = StageText(0x5662AB, 0);
        break;
    case 2:
        fn_7F0B9990(0, 20, 350, 0);
        text = StageText(0x5662AC, 0);
        break;
    case 3:
        fn_7F0B9990(0, 90, 350, 0);
        text = StageText(0x5662AD, 0);
        break;
    case 4:
        fn_7F0B9990(0, 95, 350, 0);
        text = StageText(0x5662AF, 0);
        break;
    case 5:
        fn_7F0B9990(0, 35, 350, 0);
        text = StageText(0x5662B9, 0);
        break;
    case 6:
        fn_7F0B9990(0, 40, 350, 0);
        text = StageText(0x5662AB, 0);
        break;
    case 7:
        fn_7F0B9990(0, 40, 350, 0);
        text = StageText(0x5662B0, 0);
        break;
    }
    *x = fn_7F19C814(*window, 0, 0, 720, gFontMargin + 110, 0, 0, text);
    *x = 256 - (*x >> 1) * 18 / 24;
}

void fn_7F07BB50(void** window, s32* x, s32 high) {
    if (PadOther()) {
        s32 up = 0;

        if (high) {
            up = 100;
        }
        fn_7F19C9BC(*window, *x, 378 - up, *x + 540, (gFontMargin + 110) * 18 / 24 + 378 - up, 0, 0, 720, gFontMargin + 110, 0x80909090);
    }
}

void* NewMerylAlly(s32 name, s32 map) {
    MerylAlly* self = ActorNew(8, 0x2000, sizeof(MerylAlly), 0);

    if (self == NULL) {
        return NULL;
    }
    ActorSetFuncs(self, (ActorFunc)AllyUpdate, (ActorFunc)AllyEnd);
    self->mActor.mFlags |= 0x80;
    self->mActor.mSibling = NULL;
    self->mActor.mOwner = NULL;
    self->mActor.mChild = NULL;
    self->mActor.mMessage = ActorDefaultMessage;
    if (AllyInit(self, name, map) < 0) {
        gMerylAlly = NULL;
        ActorEnd(self);
        return NULL;
    }
    return self;
}

static void AllyInitControl(Control* control, s32 name, s32 map) {
    fn_7F022FB4(control, name, map, 0);
    control->mHeight = 1049.0f;
    fn_7F0242F4(control, ScriptFind('p'), ScriptFind('d'));
    fn_7F023F7C(control, 750, 450, 450);
    fn_7F023FEC(control);
    fn_7F024034(control);
    fn_7F023FDC(control);
    fn_7F023FCC(control);
    fn_7F023EA8(control);
    control->x9c_ |= 0x20;
    control->xb4_ |= 0x2000000;
}

static void AllyInitBody(Body* body, s32 name, Control* control, Lighting* light) {
    fn_7F04272C(body, name, 0x122);
    BodyNothing(body, name, 0x10);
    fn_7F042B20(body, light);
    fn_7F042C2C(body, 3, 0x1C2AC, 0x20000);
    fn_7F042B6C(body, &control->mStep);
    fn_7F042C94(body, 0, 0, 0, 0xFFFFF, 0);
    fn_7F023E5C(control, body);
}

static void AllyCopyLife(MerylAlly* self) {
    self->mLifeBar.mLife = self->mTargets[0].mDamage->mLife;
}

static s32 AllyInitLifeBar(MerylAlly* self) {
    fn_7F27E314(&self->mLifeBar, "Meryl", 16, 100, 3, gMerylLife, gState->mMaxLife, 0, 30, 10);
    fn_7F27E4C4(&self->mLifeBar, 4);
    fn_7F27E0C8(&self->mLifeBar);
    fn_7F27E638(&self->mLifeBar);
    fn_7F2BB23C(1);
    return 0;
}

static s32 AllyInitMark(MerylAlly* self) {
    RadarAdd(&self->mMark, &self->mControl.mPosition, 11, self->mControl.mMapBit);
    fn_7F03C1DC(&self->mMark, 2000.0f, -1600.0f);
    if (self->mScene == kAllyScene4) {
        fn_7F041A9C(&self->mMark, self->mControl.mRotation.y, 0x200, 8128.0f, 0);
    } else {
        fn_7F041A9C(&self->mMark, self->mControl.mRotation.y, 0x200, 8128.0f, 1);
    }
    return 0;
}

static void AllyMoveMark(MerylAlly* self) {
    if (self->mScene == kAllyScene4) {
        fn_7F041A9C(&self->mMark, self->mControl.mRotation.y, 0x200, 8128.0f, 0);
    } else {
        fn_7F041A9C(&self->mMark, self->mControl.mRotation.y, 0x200, 8128.0f, 1);
    }
}

void fn_7F07BFCC(Target* attack, Target* target, void* data) {
    MerylAlly* self = data;
    s32 which;
    s32 i, isOff;

    for (i = 0; i < kFigureTargets; i++) {
        if (target == &self->mTargets[i]) {
            which = i;
            break;
        }
    }
    if (fn_7F07D0F4(self, 2)) {
        fn_7F07E364(self);
        return;
    }
    for (i = 0; i < kPads; i++) {
        isOff = 0;
        if (gPads[i].mFlags & (kPadOff | kPadOffByScript | kPadOffInPause)) {
            isOff = 1;
            break;
        }
    }
    if (isOff) {
        return;
    }
    if (target->mHit & 1) {
        if (!(attack->mFlags & 1)) {
            return;
        }
        if (!fn_7F07D140(self, 1)) {
            self->mStrikesBack = 1;
            if (attack->mKind & 0x30100000000LL) {                      /* a blow */
                if (gWeaponFlags[SnakeStance()] & 0x70000) {
                    target->mDamage->mLife -= 20;
                    target->mDamage->x16_ -= 40;
                } else {
                    target->mDamage->mLife -= 10;
                    target->mDamage->x16_ -= 20;
                }
                if (target->mDamage->mLife <= 0) {
                    fn_7F07CF30(self, fn_7F080954);
                } else if (target->mDamage->x16_ <= 0) {
                    self->x1214_ = 0;
                    lbl_80558F10 = 0;
                    fn_7F07CF30(self, fn_7F07EECC);
                } else {
                    fn_7F07CF30(self, fn_7F07EDDC);
                }
                SoundPlayFull(&self->mControl.mPosition, 0x34);
                SoundPlayFull(&self->mControl.mPosition, 0x6BD);
            } else if ((attack->mKind & 0x210000000LL) && !fn_7F07D0F4(self, 4)) {       /* knocks her down */
                TargetClearFlagsCopy(self->mTargets, 0x13);
                fn_7F0B1F08(self->mTargets, 0x80000);
                if (gSnakeStatus & 0x10000000000000LL) {
                    target->mDamage->x16_ -= 34;
                    target->mDamage->mLife -= 17;
                } else if (gWeaponFlags[SnakeStance()] & 0x80000) {
                    target->mDamage->mLife -= 50;
                    target->mDamage->x16_ = 0;
                } else {
                    target->mDamage->mLife -= 10;
                    target->mDamage->x16_ -= 20;
                }
                if (target->mDamage->x16_ <= 0) {
                    lbl_80558F10 = 0;
                    self->x1214_ = 0;
                }
                fn_7F07CF30(self, fn_7F07F0E8);
                SoundPlayFull(&self->mControl.mPosition, 0x35);
            } else if (attack->mKind & 0x800000004801CLL) {              /* a bullet */
                target->mDamage->mLife -= 24;
                fn_7F3A1F28(self->x1f8_, which, target->mKind, target, &attack->mPosition);
                if (target == &self->mTargets[3] || target == &self->mTargets[2]) {
                    fn_7F20AD2C(&self->mBody.mObject->mParts[11].mMatrix, &self->mBody.mObject->mParts[11].mMatrix.mRow[3],
                                &attack->mDamage->x00_, 0);
                    self->mHurtKind = 2;
                    target->mDamage->mLife = 0;
                }
                if (target->mDamage->mLife <= 0) {
                    if (!fn_7F07D0F4(self, 4)) {
                        if (self->mHurtKind != 2 && (self->mScene == 2 || self->mScene == 3)) {
                            self->mHurtKind = 3;
                        }
                        fn_7F07CF30(self, fn_7F080954);
                    } else {
                        self->mSpeaks = 1;
                        fn_7F07CF30(self, fn_7F080D44);
                        fn_7F0DCF70(&self->mBody, 3000, 0, self->mControl.mMapBit, 500.0f);
                    }
                } else if (target->mDamage->x16_ <= 0 && !fn_7F07D0F4(self, 4)) {
                    lbl_80558F10 = 0;
                    self->x1214_ = 0;
                    fn_7F07CF30(self, fn_7F07EECC);
                } else if (!fn_7F07D0F4(self, 4)) {
                    fn_7F07CF30(self, fn_7F07EDDC);
                }
                if (target->mDamage->mLife > 0) {
                    ActorLink(self, fn_7F1E50F0(&target->mMatrix, &target->x80_, &target->mDamage->x00_, 0, 0));
                    SoundPlayFull(&self->mControl.mPosition, 0x6BD);
                }
                if (fn_7F07D0F4(self, 4)) {
                    self->mShakeAll = 1;
                }
            } else if (attack->mKind & 0x80002) {                       /* puts her to sleep */
                s32 part = fn_7F0B2170(which);

                fn_7F12BFFC(&self->mBody, part, &target->x80_);
                target->mDamage->x16_ -= 25;
                if (fn_7F07D0F4(self, 4)) {
                    self->mShakeAll = 1;
                    lbl_80558F10 = 1;
                    self->x1214_ = 1;
                    target->mDamage->x16_ = 0;
                    fn_7F07CF30(self, fn_7F07F4F4);
                } else {
                    if (target->mDamage->mLife <= 0 || target->mDamage->x16_ <= 0 || target == &self->mTargets[3]
                        || target == &self->mTargets[2]) {
                        if (target->mDamage->mLife <= 0 && (target == &self->mTargets[3] || target == &self->mTargets[2])) {
                            self->mHurtKind = 2;
                        }
                        lbl_80558F10 = 1;
                        self->x1214_ = 1;
                        target->mDamage->x16_ = 0;
                    }
                    if (target->mDamage->x16_ <= 0) {
                        lbl_80558F10 = 1;
                        self->x1214_ = 1;
                        if (self->mScene == 2 || self->mScene == 3) {
                            self->mHurtKind = 3;
                        }
                        SoundPlayFull(&self->mControl.mPosition, 0x6BF);
                        fn_7F07CF30(self, fn_7F07EECC);
                    } else {
                        SoundPlayFull(&self->mControl.mPosition, 0x6BD);
                        fn_7F07CF30(self, fn_7F07EDDC);
                    }
                }
            } else if ((attack->mKind & 0x400000000800LL) && !fn_7F07D0F4(self, 4)) {    /* stuns her */
                target->mDamage->x16_ = 0;
                lbl_80558F10 = 0;
                self->x1214_ = 0;
                if (target->mDamage->x16_ <= 0) {
                    if (self->mScene == 2 || self->mScene == 3) {
                        self->mHurtKind = 3;
                    } else {
                        self->mHurtKind = 0;
                    }
                    fn_7F07CF30(self, fn_7F07EECC);
                }
            } else if (attack->mKind & 0x203E0) {                       /* an explosion */
                fn_7F3A1F28(self->x1f8_, which, target->mKind, target, &attack->mPosition);
                target->mDamage->mLife -= 50;
                if (!fn_7F07D0F4(self, 0x1004)) {
                    self->mHurtKind = 1;
                    fn_7F07CF30(self, fn_7F07F0E8);
                } else {
                    self->mShakeAll = 1;
                    if (target->mDamage->mLife <= 0) {
                        fn_7F0DCF70(&self->mBody, 3000, 0, self->mControl.mMapBit, 500.0f);
                        fn_7F20AD2C(&self->mBody.mObject->mParts[11].mMatrix, &self->mBody.mObject->mParts[11].mMatrix.mRow[3],
                                    &attack->mDamage->x00_, 0);
                        self->mSpeaks = 1;
                        fn_7F07CF30(self, fn_7F080D44);
                    }
                }
            }
            fn_7F07CFA4(self, 0, 4, 0);
            if (self->mTargets[0].mDamage->x16_ <= 0 && !fn_7F07D0F4(self, 0x1004)) {
                fn_7F07D120(self, 0x8000);
            }
        } else {
            self->mStrikesBack = 1;
            SoundPlayFull(&self->mControl.mPosition, 0x6BD);
            if (target->mDamage->mLife <= 0 && gState->mLife != 0) {
                SpeechClear();
                fn_7F07D120(self, 8);
                if (self->mScene < 2 || self->mScene == kAllyScene4) {
                    i = RandomUnsigned(8) % 3 + 11;
                    SpeechAddLater(self->mVoices[i], 8);
                    SpeechSetLaterText(self->mTexts[i]);
                } else {
                    fn_7F07DDC0(self);
                }
                fn_7F07CF30(self, fn_7F080D44);
                if (attack->mKind & 0x80000000683FCLL) {
                    fn_7F0DCF70(&self->mBody, 3000, 0, self->mControl.mMapBit, 500.0f);
                }
                goto done;
            }
        }
        SpeechClear();
        target->mFlags &= ~0x20;
    done:
        fn_7F07D108(self, 0x10);
        fn_7F07D0BC(self);
        fn_7F07D130(self, 4);
        if (target->mDamage->mLife <= 0) {
            fn_7F07E0AC();
        }
    } else if (gGameStatus & 0x20) {
        if (!fn_7F07D140(self, 1) && !fn_7F07D0F4(self, 2)) {
            self->mStrikesBack = 1;
            SpeechClear();
            SoundPlayFull(&self->mControl.mPosition, 0x6BD);
            fn_7F07CF30(self, fn_7F07F404);
            fn_7F07CFA4(self, 0, 4, 0);
        }
    }
}

/* What somebody who holds her does with her. */
static void AllyHeld(MerylAlly* self) {
    if (self->mHolder == NULL || lbl_80558EE8) {
        return;
    }
    if (self->mHeldFlags & 0x8000) {
        self->x1224_ = 1;
        fn_7F07CF30(self, fn_7F07F250);
        self->mHeldFlags &= ~0x8000;
        fn_7F07CFA4(self, 0, 4, 0);
    } else if (self->mHeldFlags & 0x1000) {
        self->x1224_ = 1;
        fn_7F07CFA4(self, 0, 4, 0);
        if (!fn_7F07D140(self, 4)) {
            fn_7F07D0AC(self, 4);
            SpeechClear();
            self->mHeldTime = 0;
            self->mChokes = 0;
            fn_7F07CF30(self, fn_7F07FF74);
            self->mHeldFlags &= ~0x1000;
        } else {
            self->mHeldFlags &= ~0x1000;
        }
    } else if (self->mHeldFlags & 0x30) {
        self->x1224_ = 1;
        if (!fn_7F07D140(self, 0x40000)) {
            fn_7F07CF30(self, fn_7F081358);
            fn_7F07D0AC(self, 0x40000);
        }
    }
    fn_7F07E3A0(self->mTargets);
}

void fn_7F07CB90(Target* attack, Target* target, void* data) {
    MerylAlly* self = data;
    s32 i, isOff;

    if (self->x1224_ == 1) {
        return;
    }
    if (fn_7F07D0F4(self, 2)) {
        fn_7F07E364(self);
        return;
    }
    for (i = 0; i < kPads; i++) {
        isOff = 0;
        if (gPads[i].mFlags & (kPadOff | kPadOffByScript | kPadOffInPause)) {
            isOff = 1;
            break;
        }
    }
    if (isOff) {
        return;
    }
    if (fn_7F07D0F4(self, 4) || self->mMode == kAllyDown) {
        return;
    }
    if (target->mHit & 0x80) {
        if (target->mKind & 0x4000000000LL) {
            self->x1224_ = 1;
            fn_7F07CF30(self, fn_7F081020);
        }
        target->mHit = 0;
        target->mKind = 0;
    }
}

static const Angles kAngles0 = {0x755, 0xEAB, 0x800, 0};
static const Vec4 kPlace0 = {-92.233f, -36.123f, -120.726f, 0.0f};
static const Vec4 kPlace0b = {10.267f, 93.723f, -107.652f, 0.0f};
static const GearFixed kGearFixed[1] = {{0x595CEA, 0, &kAngles0, 0, &kPlace0, 13, &kPlace0b}};

static const Angles kAngles1 = {0xF98, 0xD3, 0x37, 0};
static const Vec4 kPlace1 = {66.165f, 55.803f, 101.477f, 0.0f};
static const Angles kAngles2 = {0xF90, 0x256, 0x9, 0};
static const Vec4 kPlace2 = {99.878f, 57.878f, 70.83f, 0.0f};
static const Angles kAngles3 = {0xEA7, 0x3BB, 0xF25, 0};
static const Vec4 kPlace3 = {117.342f, 55.746f, 22.534f, 0.0f};
static const Angles kAngles4 = {0xF3E, 0x741, 0xFF9, 0};
static const Vec4 kPlace4 = {114.709f, 65.027f, -65.217f, 0.0f};
static const Angles kAngles5 = {0xF3E, 0x741, 0xFF9, 0};
static const Vec4 kPlace5 = {70.914f, 65.486f, -78.458f, 0.0f};
static const Angles kAngles6 = {0xF3D, 0x741, 0xFF9, 0};
static const Vec4 kPlace6 = {27.493f, 65.941f, -91.585f, 0.0f};
static const Angles kAngles7 = {0, 0xDDF, 0, 0};
static const Vec4 kPlace7 = {-84.231f, 72.132f, 73.933f, 0.0f};
static const GearMore kGearMore[7] = {
    {0x6F2A44, &kAngles1, 0, &kPlace1, 3},
    {0x6F2A44, &kAngles2, 0, &kPlace2, 3},
    {0x6F2A44, &kAngles3, 0, &kPlace3, 3},
    {0x6F2A44, &kAngles4, 0, &kPlace4, 3},
    {0x6F2A44, &kAngles5, 0, &kPlace5, 3},
    {0x6F2A44, &kAngles6, 0, &kPlace6, 3},
    {0x862BDD, &kAngles7, 0, &kPlace7, 3}
};

void* MerylGear(Body* body) {
    void* gear = NULL;

    if (gState->x06_ == 0) {
        if (ResourceGet(ResourceId(0x595CEA, 'k')) != NULL) {
            gear = fn_7F2F8060(body, 0, 0, kGearFixed, 1, NULL, 0);
        }
    } else {
        if (ResourceGet(ResourceId(0x6F2A44, 'k')) != NULL && ResourceGet(ResourceId(0x862BDD, 'k')) != NULL) {
            gear = fn_7F2F8060(body, 0, 0, NULL, 0, kGearMore, 7);
        }
    }
    return gear;
}

static void AllyShake(MerylAlly* self) {
    switch (self->mShakeStrength) {
    case 1:
        fn_7F2D2900(self->mShake, 0);
        break;
    case 2:
        fn_7F2D2900(self->mShake, 1);
        break;
    case 3:
        fn_7F2D2900(self->mShake, 2);
        break;
    default:
        fn_7F2D2900(self->mShake, -1);
        break;
    }
    if (self->mShakeAll > 0) {
        fn_7F2D2D64(self->mShake, -1);
    }
    fn_7F2D1DE0(self->mShake);
}

/* The camera of her own eyes, off at first. */
static void AllyInitCamera(MerylAlly* self) {
    Camera* camera = CameraNew(0x2BBABA, 0, 1, 0x80);

    self->mCamera = camera;
    if (camera != NULL) {
        CameraSetKind(camera, 1, 0x402);
        CameraSetDistance(camera, 1000);
        CameraSetZoom(camera, 2.0f);
        if (SnakeStatus(0, 0x8000000000000002ULL)) {
            CameraSetBlend(camera, 0, 0, 0, 0);
        } else {
            CameraSetBlend(camera, 0, 0, 0, 0);
        }
    }
}
