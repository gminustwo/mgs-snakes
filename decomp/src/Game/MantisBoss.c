#include "Engine/Actor.h"
#include "Engine/Ease.h"
#include "Engine/GameState.h"
#include "Engine/Math.h"
#include "Engine/Matrix.h"
#include "Engine/Message.h"
#include "Engine/Pad.h"
#include "Engine/Refraction.h"
#include "Engine/Script.h"
#include "Engine/System.h"
#include "Engine/Transform.h"
#include "Engine/Vector.h"
#include "Game/CameraWork.h"
#include "Game/Effects.h"
#include "Game/GameTask.h"
#include "Game/Ground.h"
#include "Game/HudFlags.h"
#include "Game/Items.h"
#include "Game/MantisBoss.h"
#include "Game/MantisOrbit.h"
#include "Game/MantisThing.h"
#include "Game/Map.h"
#include "Game/SoundPlace.h"
#include "Game/SpeechQueue.h"
#include "Game/Status.h"
#include "Game/Walls.h"
#include "Sdk/MTX.h"

/* Psycho Mantis's actor: what it is made of, what hits him, and what his acts (Game/MantisActs.c) do. See Game/MantisBoss.h. */

typedef struct PartBox {
    f32 x, y, z;                    /* 0x00  Target.mSize */
    f32 mPart;                      /* 0x0C  which part of the object it goes with */
    Vec4 mOffset;                   /* 0x10 */
} PartBox;

#ifdef __MWERKS__
#define ABS(x) __abs(x)
#else
#define ABS(x) __builtin_abs(x)
#endif

/* The pictures on the black screen. */


extern s32 lbl_805577EC;            /* 1: he is there */
extern s32 lbl_805577F4;            /* the port that is used */
extern s32 lbl_805577B4;            /* 1: he is beaten */
extern s32 lbl_805577C0;
extern s32 lbl_7F470F58;
extern s8 lbl_80580A24;             /* what Snake does (a guess) */
extern s32 lbl_8057F928, lbl_8057F950, lbl_8057F960, lbl_8057F96C, lbl_8057FB78;


static void MantisUpdate(Mantis* self);
static void MantisEnd(Mantis* self);
static void MantisWatchPads(Mantis* self);
static void MantisPlaceTargets(Mantis* self);
static void MantisHitHead(Target* attack, Target* target, void* data);
static void MantisHitPart(Target* attack, Target* target, void* data);
static void MantisMakeBody(Body* body, s32 name, Control* control, Lighting* light);
static void MantisMakeControl(Control* control, s32 name, s32 map);
static void MantisShowLife(Mantis* self);
static s32 MantisMakeLifeBar(Mantis* self);
static s32 MantisMakeMark(Mantis* self);
static void MantisUpdateMark(Mantis* self);
static void MantisMessages(void);
static void MantisHit(Target* attack, Target* target, MantisPart* part, s32 isHead);
static void MantisMakeCamera(Mantis* self);
static void MantisRunPortScript(Mantis* self, s32 what);
static void MantisRunTimeScript(Mantis* self, s32 what);
static void MantisMakeShake(Mantis* self);
static void MantisSetActs(void);
static void MantisPlaceSmooth(Mantis* self);
static void MantisPushApart(Mantis* self);
static void MantisCountSafe(Mantis* self);
static void MantisForgetHit(Target* attack);
static void MantisHurtAct(Mantis* self, s32 time);
static void MantisHurtLightAct(Mantis* self, s32 time);

MantisAct gMantisActs[12] = {
    MantisBlackout, MantisAppear, MantisAppear, MantisAppear, MantisCircleAct, MantisSwapAct,
    MantisSwarmAct, MantisOrbitAct, MantisStompAct, MantisThrowAct, MantisMostAct, MantisAllAct,
};

/* The numbers of some motions, */
enum { kMotionHurt1 = 18, kMotionHurt2 = 19, kMotionHurtLight = 22 };
/* and of lines: mVoices, mTexts. */
enum { kLineTease = 4, kLineHurt1 = 6, kLineHurt2 = 7 };

enum { kObjectNowhere = 0x3000 };   /* kObjectNotIn for the first two channels */

#define HIDE() (self->mBody.mObject->mFlags |= kObjectNowhere)
#define SHOW() (self->mBody.mObject->mFlags &= ~kObjectNowhere)

static void MantisUpdate(Mantis* self) {
    if (fn_7F045A60(self, kMantisUnseen)) {
        lbl_80558EF4 = 1;
        lbl_80580780 = 1;
    } else {
        lbl_80558EF4 = 0;
        lbl_80580780 = 0;
    }
    if (gPause & (fn_7F045A84(self, 0x80) ? 0 : 6)) {
        return;
    }
    MantisWatchPads(self);
    self->mPad = gPads;
    fn_7F04291C(&self->mBody);
    fn_7F023170(&self->mControl);
    MantisPlaceSmooth(self);
    fn_7F0429C4(&self->mBody);
    LightsAt(&self->mControl.mPosition, &self->mLighting, NULL);
    MantisPlaceTargets(self);
    if (self->mControl.mPosition.y > 1800.0f) {
        self->mControl.mPosition.y = 1800.0f;
    }
    self->mControl.mHeight = self->mBody.mHeight;
    self->mControl.mTurn.z = 0;
    lbl_805577E4 = self->mTarget.mDamage->mLife;
    if (fn_7F045A60(self, 2) || self->xfef_ || (*gAllyState & 8) || gState->mLife == 0) {
        MantisCountSafe(self);
    }
    if (lbl_8059F24C & 1) {
        if (self->mRefraction == 5) {
            fn_7F046FA8(self);
            self->x1027_ = 1;
        }
    } else if (self->x1027_) {
        fn_7F046FF4(self);
        self->x1027_ = 0;
    }
    MantisThink(self);
    MantisPushApart(self);
    MantisShowLife(self);
    MantisUpdateMark(self);
    lbl_805577FC = self->mControl.mPosition;
    MantisMessages();
    if (self->mCamera != NULL) {
        Camera* camera = ViewCamera(self->mCamera->mView);

        if ((self->mCamera->mIsOn || camera == self->mCamera) &&
            (self->mCamera->mPriority <= camera->mPriority ||
             (self->mCamera->mPriority == camera->mPriority && self->mCamera->mStarted <= camera->mStarted))) {
            ViewChange(self->mCamera->mView);
        } else if (gCameraWork->mViews[self->mCamera->mView].mFlags & 0x1000) {
            ViewChange(self->mCamera->mView);
        }
    }
    lbl_805577C4 = self->mControl.mPosition;
}

static void MantisEnd(Mantis* self) {
    s32 i;

    fn_7F046FA8(self);
    lbl_80558EF4 = 0;
    if (self->x4fc_ != NULL) {
        ActorEndIfAlive(self->x4fc_);
    }
    if (self->xe28_ != NULL) {
        ActorEndIfAlive(self->xe28_);
    }
    if (self->xe2c_ != NULL) {
        ActorEndIfAlive(self->xe2c_);
    }
    fn_7F023E10(&self->mControl);
    fn_7F042AAC(&self->mBody);
    fn_7F27E1C0(&self->mLifeBar);
    AimTargetRemove(&self->mAim);
    TargetEnd(&self->mTarget);
    RadarRemove(&self->mMark);
    fn_7F2D23E8(self->mShake);
    fn_7F045AE0();
    fn_7F0259FC(self->mCamera);
    lbl_805577E8 = 0;
    lbl_805577EC = 0;
    for (i = 0; i < kMantisWalls; i++) {
        fn_7F10C3F0(self->mWalls[i]);
    }
    if (self->mPadsSwapped == 1) {
        PadsExchange(0);
    }
    SpeechClear();
    DrawCallHide(self->mDrawCall);
    DrawCallFree(self->mDrawCall);
    lbl_805577F0 = NULL;
}

/* From his second phase on the player can move to another controller port, where he can't read what they do. */
static void MantisWatchPads(Mantis* self) {
    if (self->mPhase >= 2) {
        self->mPort = PadActive();
        if (self->x1114_ != 1) {
            switch (self->mPort) {
            case 3:
                MantisRunPortScript(self, 4);
                self->x1114_ = 1;
                self->x110c_ = 1;
                self->x1104_ = 1;
                break;
            case 2:
                MantisRunPortScript(self, 3);
                self->x1104_ = 1;
                break;
            case 1:
                MantisRunPortScript(self, 2);
                break;
            }
        }
        lbl_805577F4 = self->mPort;
        if (self->mPort == 1 && self->x1104_ != 1) {
            self->x1108_++;
            if (self->x1108_ >= 3600) {
                self->x1104_ = 1;
                MantisRunTimeScript(self, 2);
            }
        }
        if (self->mPort == 2 && self->x110c_ != 1) {
            self->x1110_++;
            if (self->x1110_ >= 3600) {
                self->x110c_ = 1;
                self->x1104_ = 1;
                MantisRunTimeScript(self, 3);
            }
        }
    }
}

static void MantisPlaceTargets(Mantis* self) {
    MantisPart* part = self->mParts;
    Target* target = self->mPartTargets;
    s32 i;

    TargetSetPlace(&self->mTarget, &self->mControl.mPosition, gCurrentMap);
    for (i = 0; i < 9; target++, i++, part++) {
        TargetSetMatrix(target, part->mMatrix, gCurrentMap);
    }
}

static void MantisHitHead(Target* attack, Target* target, void* data) {
    if ((gSnakeStatus & 1) || (gSnakeStatus & 0x40000000000ULL)) {
        if (!(attack->mKind & 0x20BE0)) {
            return;
        }
    }
    MantisHit(attack, target, data, 1);
}

static void MantisHitPart(Target* attack, Target* target, void* data) {
    if ((gSnakeStatus & 1) || (gSnakeStatus & 0x40000000000ULL)) {
        MantisHit(attack, target, data, 0);
    }
}

static Vec4 sBehindMeryl = {0.0f, 0.0f, -1500.0f, 0.0f};
static Vec4 sSize = {300.0f, 900.0f, 300.0f, 0.0f};
static Vec4 sOffset = {0.0f, -200.0f, 0.0f, 0.0f};
static PartBox sPartBoxes[9] = {
    {96.0f, 140.0f, 96.0f, 12.0f, {0.0f, 30.0f, 0.0f, 0.0f}},
    {45.0f, 175.0f, 65.0f, 4.0f, {0.0f, -130.0f, 0.0f, 0.0f}},
    {45.0f, 175.0f, 65.0f, 8.0f, {0.0f, -130.0f, 0.0f, 0.0f}},
    {45.0f, 275.0f, 65.0f, 9.0f, {0.0f, -160.0f, 0.0f, 0.0f}},
    {85.0f, 250.0f, 100.0f, 13.0f, {70.0f, -200.0f, 0.0f, 0.0f}},
    {85.0f, 275.0f, 120.0f, 14.0f, {75.0f, -250.0f, -20.0f, 0.0f}},
    {85.0f, 250.0f, 100.0f, 17.0f, {-50.0f, -200.0f, 0.0f, 0.0f}},
    {85.0f, 275.0f, 120.0f, 18.0f, {-60.0f, -250.0f, -20.0f, 0.0f}},
    {210.0f, 350.0f, 150.0f, 1.0f, {0.0f, 50.0f, 0.0f, 0.0f}},
};

static s32 MantisMakeTargets(Mantis* self) {
    PartBox* box;
    MantisPart* part;
    Target* whole;
    Target* target;
    s32 i;

    MapBit(MapNumber(MapsGrounds(self->mControl.mMapBit)));
    box = sPartBoxes;
    whole = &self->mTarget;
    TargetInit(whole, 0x2050095, self->mControl.mMap, 2, &sSize, &sOffset);
    TargetSetDamage(whole, &self->mDamage, 1, 96, 96, 0, &lbl_7F493220);
    TargetSetFunc(whole, MantisHitHead, &self->mParts[8]);
    TargetAdd(whole);
    target = self->mPartTargets;
    part = self->mParts;
    TargetAddParts(whole, target, 9, 0);
    for (i = 0; i < 9; target++, i++, box++, part++) {
        part->mMatrix = &self->mBody.mObject->mParts[(s32)box->mPart].mMatrix;
        part->mOwner = self;
        part->mPart = box->mPart;
        TargetInit(target, 0x2014011, self->mControl.mMap, 2, (Vec4*)&box->x, &box->mOffset);
        TargetSetKind(target, 0);
        TargetSetDamage(target, &self->mDamage, 1, 96, 96, 0, &lbl_7F493220);
        TargetSetFunc(target, MantisHitPart, part);
    }
    lbl_805577E4 = self->mTarget.mDamage->mLife;
    return 0;
}

static void MantisReset(Mantis* self) {
    s32 i;

    self->mFlags = 0;
    lbl_805577F8 = &self->mFlags;
    self->mFlags2 = 0;
    self->mGoal = lbl_7F493220;
    self->xe8c_ = lbl_7F493220;
    self->xe7c_ = lbl_7F493220;
    self->xeac_ = self->mControl.mPosition;
    self->xebc_ = self->mControl.mRotation;
    self->mIsBlack = 0;
    self->mSafeTime = 0;
    self->xfef_ = 0;
    self->mCount = 0;
    self->mStep = 0;
    self->mHitKind = self->mThrowKind = 0;
    self->mFrom = lbl_7F493220;
    self->mPad = gPads;
    self->mPad2 = &gPads[1];
    self->xe28_ = NULL;
    self->xe2c_ = NULL;
    if (ScriptFind('b') != NULL) {
        s32 ports = ScriptNextNumber();

        if (ports == 3) {
            self->x1104_ = 1;
            self->x110c_ = 1;
        } else if (ports == 2) {
            self->x1104_ = 1;
        } else {
            self->x1104_ = 0;
            self->x110c_ = 0;
        }
    } else {
        self->x1104_ = 0;
        self->x110c_ = 0;
    }
    if (ScriptFind('m') != NULL) {
        self->mPhase = ScriptValue(ScriptMore());
    } else {
        self->mPhase = 0;
    }
    if (self->mPhase >= 2) {
        PadsExchange(1);
    }
    self->mPhaseTime = 0;
    self->mNextPhase = -1;
    if (ScriptFind('n') != NULL) {
        self->mName = ScriptValue(ScriptMore());
    } else {
        self->mName = 0x7B393F;
    }
    self->mRefraction = -1;
    if (ScriptFind('k') != NULL) {
        if (ScriptValue(ScriptMore()) != 0) {
            fn_7F046FF4(self);
        }
    }
    if (ScriptFind('s') != NULL) {
        if (ScriptValue(ScriptMore()) != 0) {
            self->mPadsSwapped = 1;
        } else {
            self->mPadsSwapped = 0;
        }
    }
    if (ScriptFind('g') != NULL) {
        if (ScriptValue(ScriptMore()) != 0) {
            fn_7F045B10(self, 0x20);
        }
    }
    for (i = 0; i < 8; i++) {
        self->x1030_[i] = 0;
    }
    self->xec4_ = 0;
    self->mAttack = NULL;
}

static s32 MantisReadPatrol(Patrol* patrol, s32* count, Vec4* to) {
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

static s32 MantisReadPoints(Mantis* self) {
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
    if (MantisReadPatrol(patrol, &self->mPointCount, self->mPoints) < 0) {
        return -1;
    }
    return 0;
}

static void MantisMakePictures(Mantis* self) {
    self->mPictureTextures = fn_7F2E425C(0x99AC85);
    self->mDrawCall = DrawCallNew(0x8003, 8, 255);
    DrawCallShow(self->mDrawCall);
    DrawCallSet(self->mDrawCall, fn_7F2E44B0, (void*)2);
    self->mPictureBack = fn_7F2E17D4(5, 5, NULL);
    self->mPicture1 = fn_7F2E17D4(5, 5, self->mPictureBack);
    self->mPicture2 = fn_7F2E17D4(5, 5, self->mPictureBack);
    fn_7F2E3F94(self->mPicture1, 0xB61D15, self->mPictureTextures);
    fn_7F2E3F94(self->mPicture2, 0xB61D15, self->mPictureTextures);
    fn_7F2E1CD4(self->mPicture1, &(Pair){352.0f, 10.0f});
    fn_7F2E1D00(self->mPicture1, 150.0f, 45.0f);
    fn_7F2E1CD4(self->mPicture2, &(Pair){422.0f, 30.0f});
    fn_7F2E1D00(self->mPicture2, 75.0f, 22.0f);
    fn_7F2E1CD4(self->mPictureBack, &(Pair){0.0f, 0.0f});
    fn_7F2E1D00(self->mPictureBack, 512.0f, 384.0f);
    fn_7F2E1D24(self->mPictureBack, 0, 0, 0, 255);
    self->mBlackouts = 0;
    self->xfe8_ = 0;
}

static void MantisReadVoices(Mantis* self) {
    s32 i;
    s32* to;
    char* at;

    self->mVoices[0] = 0x1535;
    self->mVoices[1] = 0x13EC;
    self->mVoices[2] = 0x1537;
    self->mVoices[3] = 0x1536;
    self->mVoices[4] = 0x153D;
    self->mVoices[5] = 0x153E;
    self->mVoices[6] = 0x153F;
    self->mVoices[7] = 0x1540;
    if (ScriptFind('t') != NULL) {
        i = 0;
        to = self->mTexts;
        for (;;) {
            at = ScriptMore();
            if (at == NULL) {
                break;
            }
            if (i == kMantisVoices) {
                break;
            }
            *to = ScriptValue(at);
            to++;
            i++;
        }
    }
}

static void MantisReadScripts(Mantis* self) {
    s32 i;
    s32* to;
    char* at;

    if (ScriptFind('c') != NULL) {
        i = 0;
        to = self->mScripts;
        for (;;) {
            at = ScriptMore();
            if (at == NULL) {
                break;
            }
            if (i == 8) {
                break;
            }
            *to = ScriptValue(at);
            to++;
            i++;
        }
    }
}

static void MantisReadX10D8(Mantis* self) {
    s32 i;
    u8* to;
    char* at;

    if (ScriptFind('f') != NULL) {
        i = 0;
        to = self->x10d8_;
        for (;;) {
            at = ScriptMore();
            if (at == NULL) {
                break;
            }
            if (i == 4) {
                break;
            }
            *to = ScriptValue(at);
            to++;
            i++;
        }
    }
}

static s32 MantisInit(Mantis* self, s32 name, s32 map) {
    Control* control = &self->mControl;
    Body* body = &self->mBody;

    MantisMakeControl(control, name, map);
    MantisMakeBody(body, 0xC139F3, control, &self->mLighting);
    fn_7F042C1C(body, self->x1dc_);
    if (ScriptFind('e') != NULL) {
        self->x1038_ = ScriptValue(ScriptMore());
    } else {
        self->x1038_ = -1;
    }
    if (ScriptFind('i') != NULL) {
        self->mEndScript = ScriptValue(ScriptMore());
    }
    self->mBody.mObject->mLight->mPower[0] = 0.0f;
    self->mBody.mObject->mLight->mPower[1] = 0.0f;
    self->mBody.mObject->mLight->mPower[2] = 0.0f;
    if (MantisMakeTargets(self) < 0) {
        return -1;
    }
    MantisReset(self);
    MantisMakePictures(self);
    MantisReadScripts(self);
    MantisReadVoices(self);
    MantisReadX10D8(self);
    self->x1027_ = 0;
    fn_7F056DE8(&self->mWay, &control->mMap, &control->mPosition);
    MantisReadPoints(self);
    self->mWay.x30_ = lbl_80557734;
    self->mHits = 0;
    self->mActNumber = 0;
    self->xf52_ = 0;
    self->x10f0_ = 0;
    self->x10f8_ = NULL;
    self->x10fc_ = NULL;
    self->x10f4_ = (60 - gState->mDifficulty) * 6;
    self->x111c_ = 0;
    NewButtonsOff();
    lbl_805577FC = control->mPosition;
    MantisMakeLifeBar(self);
    MantisMakeMark(self);
    MantisMakeCamera(self);
    HudFlagsSet(4);
    gState->x13e_ = 1;
    MantisMakeShake(self);
    MantisSetActs();
    self->mSwayWait = 10;
    return 0;
}

void* NewMantis(s32 name, s32 map) {
    Mantis* self = ActorNew(10, 0x2000, sizeof(Mantis), 0);

    if (self == NULL) {
        return NULL;
    }
    ActorSetFuncs(self, (ActorFunc)MantisUpdate, (ActorFunc)MantisEnd);
    if (MantisInit(self, name, map) < 0) {
        ActorEnd(self);
        return NULL;
    }
    lbl_805577F0 = self;
    lbl_805577EC = 1;
    return self;
}

static void MantisMakeBody(Body* body, s32 name, Control* control, Lighting* light) {
    fn_7F04272C(body, name, 0x122);
    BodyNothing(body, name, 0x10);
    fn_7F042B20(body, light);
    fn_7F042C2C(body, 3, 0x1CED9, 0x20000);
    fn_7F042B6C(body, &control->mStep);
    fn_7F042C94(body, 0, 0, 0, 0xFFFFF, 0);
    fn_7F023E5C(control, body);
}

static void MantisMakeControl(Control* control, s32 name, s32 map) {
    fn_7F022FB4(control, name, map, 0);
    control->mHeight = 1049.0f;
    fn_7F0242F4(control, ScriptFind('p'), ScriptFind('d'));
    fn_7F023F7C(control, 750, 450, 450);
    fn_7F023FEC(control);
    fn_7F024034(control);
    fn_7F023FDC(control);
    fn_7F023FCC(control);
    control->x9c_ |= 0x20;
    control->xb4_ |= 0x2000000;
    fn_7F024060(control, 4);
    fn_7F023EA8(control);
}

static void MantisShowLife(Mantis* self) {
    self->mLifeBar.mLife = self->mTarget.mDamage->mLife;
    self->mLifeBar.mStamina = self->mTarget.mDamage->x16_;
}

static s32 MantisMakeLifeBar(Mantis* self) {
    fn_7F27E314(&self->mLifeBar, "PSYCHO MANTIS", 16, 180, 3, 96, 96, 0, 30, 10);
    fn_7F27E4C4(&self->mLifeBar, 2);
    fn_7F27E598(&self->mLifeBar, 96, 96, 0, 30);
    fn_7F27E0C8(&self->mLifeBar);
    fn_7F27E638(&self->mLifeBar);
    return 0;
}

static s32 MantisMakeMark(Mantis* self) {
    RadarAdd(&self->mMark, &self->mControl.mPosition, 11, self->mControl.mMapBit);
    fn_7F03C1DC(&self->mMark, 2000.0f, -1600.0f);
    fn_7F041A9C(&self->mMark, self->mControl.mRotation.y, 0x200, 8128.0f, 1);
    return 0;
}

static void MantisUpdateMark(Mantis* self) {
    fn_7F041A9C(&self->mMark, self->mControl.mRotation.y, 0x200, 8128.0f, 1);
}

static void MantisMessages(void) {
    Message* message;
    s32 i, count;

    count = MessagesFor(0x6E1A56, &message);
    for (i = 0; i < count; i++, message++) {
        switch (message->mWords[0]) {
        case 0:
            lbl_805577B0 = 0;
            break;
        case 1:
            lbl_805577B0 = 1;
            break;
        }
    }
}

/* What a hit does by itself, unless one is having its effect already. */
#define REACT(act)                            \
    if (!fn_7F045A84(self, 2)) {              \
        fn_7F045AB0(self, kMantisReacts);     \
        fn_7F045B20(self, act);               \
    }

/* He reads the player's mind and dodges, unless they play with another controller port than the first. */
static void MantisHit(Target* attack, Target* target, MantisPart* part, s32 unused) {
    s32 isHit, isHead, speaks;
    Mantis* self = part->mOwner;
    ThingInfo* a;
    ThingInfo* b;
    u64 kind;

    self->mPushTarget = *attack;
    speaks = 0;
    isHead = part->mPart & 0xC;
    if (fn_7F045A60(self, kMantisSafe) || self->xfef_ || (*gAllyState & 8) || fn_7F045A60(self, kMantisInScene) || gState->mLife == 0) {
        return;
    }
    if ((target->mHit & 1) && (attack->mFlags & 1)) {
        if (self->mPort == 3 || (self->mPort == 1 && self->x1104_ == 0) || (self->mPort == 2 && self->x110c_ == 0)) {
            isHit = 1;
            if (attack->mKind & 0x203E0) {
                isHit = 0;
                fn_7F045B10(self, 0x1000);
            }
        } else {
            if (++self->mHits == 8) {
                self->mHits = 0;
                isHit = 1;
            } else {
                isHit = 0;
            }
            if (self->mPhase == 0) {
                isHit = 0;
            }
        }
        if (!isHit && attack->mKind != 0x203E0) {
            a = ThingFind(0x7FCFFA);
            b = ThingFind(0x7FCFFB);
            if (a != NULL && b != NULL) {
                if ((a->mFlags & kThingBreaks) && (b->mFlags & kThingBreaks)) {
                    isHit = 1;
                    fn_7F045B10(self, 0x400);
                }
            } else if (a == NULL && b == NULL) {
                isHit = 1;
                fn_7F045B10(self, 0x400);
            }
        }
        if (isHit) {
            kind = attack->mKind;
            if (kind & 0x30100000000ULL) {
                SoundPlayFull(&self->mControl.mPosition, 0x34);
                target->mDamage->x16_ -= isHead ? 6 : 2;
                REACT(MantisHurtAct);
            } else if (kind & 0x210000000ULL) {
                SoundPlayFull(&self->mControl.mPosition, 0x35);
                if (gWeaponFlags[SnakeStance()] & 0x80000) {
                    target->mDamage->x16_ -= 4;
                } else {
                    target->mDamage->x16_ -= isHead ? 9 : 3;
                }
                REACT(MantisHurtLightAct);
            } else if (kind & 0x800000004801CULL) {
                target->mDamage->mLife -= isHead ? 12 : 4;
                REACT(MantisHurtAct);
            } else if (kind & 2) {
                target->mDamage->x16_ -= isHead ? 12 : 4;
                REACT(MantisHurtAct);
            } else if (kind & 0x203E0) {
                if (self->mPhase == 0 || self->mPhase == 6 || self->mPhase == 4) {
                    target->mDamage->mLife -= 4;
                    REACT(MantisHurtLightAct);
                } else {
                    SpeechAddVoice(self->mVoices[kLineTease]);
                    SpeechAddText(self->mTexts[kLineTease]);
                    speaks = 1;
                }
            } else {
                if (isHead) {
                    attack->mDamage->mForce *= 3;
                }
                target->mDamage->mLife = TargetHurt(attack, target);
                REACT(MantisHurtAct);
            }
            fn_7F047B50(self, 16);
            if (!speaks) {
                fn_7F045C2C(self, 0x6D8);
            }
            MantisForgetHit(attack);
            if (target->mDamage->mLife <= 0 && gState->mLife > 0) {
                gState->x16c_++;
            }
            if ((target->mDamage->mLife <= 0 || target->mDamage->x16_ <= 0) && gState->mLife != 0 && gPlayStopWait == 0) {
                fn_7F045A98(self, kMantisReacts);
                fn_7F045AC0(self, MantisDie);
                lbl_805577B4 = 1;
            }
        } else {
            fn_7F047B98(self);
            fn_7F047B50(self, 0);
            fn_7F045AB0(self, kMantisReacts);
            fn_7F045B20(self, MantisDodge);
            self->mHitKind = attack->mKind;
            MantisForgetHit(attack);
        }
    }
    lbl_805577E4 = self->mTarget.mDamage->mLife;
}

static void MantisMakeCamera(Mantis* self) {
    Vec eye[2] = {{-6000.0f, 5500.0f, -2830.0f}, {4600.0f, 5500.0f, 4000.0f}};
    Vec target[2] = {{-6000.0f, 2550.0f, -3000.0f}, {4600.0f, 2550.0f, 3000.0f}};
    Camera* camera = CameraNew(0x81FC7, 0, 1, 0x80);

    self->mCamera = camera;
    if (camera != NULL) {
        CameraSetKind(camera, 1, kCameraEyeStays | kCameraEyeBounds);
        CameraSetEyeBounds(camera, eye);
        CameraSetTargetBounds(camera, target);
        CameraSetDistance(camera, 1000);
        CameraSetZoom(camera, 2.0f);
        if (SnakeStatus(0, 0x8000000000000002ULL)) {
            CameraSetBlend(camera, 0, 0, 0, 0);
        } else {
            CameraSetBlend(camera, 0, 0, 0, 0);
        }
    }
}

static void MantisRunPortScript(Mantis* self, s32 what) {
    ScriptArgs args;
    s32 value;

    args.mCount = 1;
    args.mValues = &value;
    value = what;
    if (self->mScripts[6] > 0) {
        ScriptCall(self->mScripts[6], &args);
    }
}

static void MantisRunTimeScript(Mantis* self, s32 what) {
    ScriptArgs args;
    s32 value;

    args.mCount = 1;
    args.mValues = &value;
    value = what;
    if (self->mScripts[7] > 0) {
        ScriptCall(self->mScripts[7], &args);
    }
}

static void MantisMakeShake(Mantis* self) {
    self->mShake = fn_7F2D2410(&self->mControl, &self->mBody);
}

static void MantisSetActs(void) {
    switch (gState->mDifficulty) {
    case 10:
    case 20:
        gMantisActs[5] = MantisOrbitAct;
        gMantisActs[6] = MantisThrowAct;
        gMantisActs[7] = MantisCircleAct;
        gMantisActs[8] = MantisOrbitAct;
        break;
    case 30:
        gMantisActs[5] = MantisThrowAct;
        gMantisActs[6] = MantisSwarmAct;
        gMantisActs[7] = MantisOrbitAct;
        gMantisActs[8] = MantisCircleAct;
        break;
    case 40:
        gMantisActs[5] = MantisThrowAct;
        gMantisActs[6] = MantisSwarmAct;
        gMantisActs[7] = MantisOrbitAct;
        gMantisActs[8] = MantisStompAct;
        break;
    default:
        gMantisActs[5] = MantisSwapAct;
        gMantisActs[6] = MantisSwarmAct;
        gMantisActs[7] = MantisOrbitAct;
        gMantisActs[8] = MantisStompAct;
        break;
    }
}

s32 fn_7F045A60(Mantis* self, s32 flags) {
    return (self->mFlags & flags) != 0;
}

void fn_7F045A74(Mantis* self, s32 flags) {
    self->mFlags2 &= ~flags;
}

s32 fn_7F045A84(Mantis* self, s32 flags) {
    return (self->mFlags2 & flags) != 0;
}

void fn_7F045A98(Mantis* self, s32 flags) {
    self->mFlags &= ~flags;
}

void fn_7F045AA8(Mantis* self, s32 xe5c) {
    self->xe5c_ = xe5c;
}

void fn_7F045AB0(Mantis* self, s32 flags) {
    self->mFlags |= flags;
}

void fn_7F045AC0(Mantis* self, MantisAct act) {
    self->mAct = act;
    self->mTime = 0;
    self->mCount = 0;
    self->mStep = 0;
    self->mControl.mTurn.z = 0;
    self->mControl.mTurn.x = 0;
}

void fn_7F045AE0(void) {
    lbl_8057F960 = 0;
    lbl_8057F950 = 0;
    lbl_8057F928 = 0;
    lbl_8057FB78 = 0;
    lbl_8057F96C = 0;
}

void fn_7F045B10(Mantis* self, s32 flags) {
    self->mFlags2 |= flags;
}

void fn_7F045B20(Mantis* self, MantisAct reaction) {
    self->mReaction = reaction;
    self->mReactionTime = 0;
    self->mCount = 0;
    self->mStep = 0;
    self->mControl.mTurn.z = 0;
    self->mControl.mTurn.x = 0;
}

s32 MantisMotionDone(Mantis* self) {
    return (self->mBody.mMotion->mLayers->mFlags & 4) != 0;
}

void MantisSetMotion(Mantis* self, s32 motion, s32 r5) {
    if (self->mBody.mMotion->mLayers->mNumber != motion) {
        fn_7F042C94(&self->mBody, 0, motion, 0, 0xFFFFFF, 40);
    }
}

void fn_7F045BA8(Mantis* self, s32 phase) {
    fn_7F045B10(self, kMantisNextPhase);
    self->mNextPhase = phase;
}

void fn_7F045BE0(Mantis* self) {
}

void fn_7F045BE4(Mantis* self) {
    s32 i;

    for (i = 0; i < 21; i++) {
        self->mTurns[i] = lbl_7F493220;
    }
}


/* heard from where Snake looks to: only left or right */
void fn_7F045C2C(Mantis* self, s32 sound) {
    Vec4 way;
    s16 yaw;
    s16 side;
    f32 pan;

    VecSubtract(&self->mControl.mPosition, &gSnakePosition, &way);
    VecLength(&way);
    yaw = VecYaw(&way);
    if (FirstPersonFlag[0]) {
        side = yaw - (FirstPersonPitch[0].y - 0x400);
    } else {
        side = yaw - (FirstPersonPitch[0].y - 0x400);
    }
    pan = AngleCos(side & 0xFFF) * 31 / 4096;
    if (pan < 0.0f) {
        pan = 255.0f + pan;
    }
    SoundPlay(pan, 63, sound);
}

static void MantisPlaceSmooth(Mantis* self) {
    Control* control = &self->mControl;
    Vec4* place;
    Angles* turn;
    Vec4 way, step;
    f32 speed, length, angle;

    if (control->mPosition.y < control->mGround + control->mHeight) {
        control->mPosition.y = control->mGround + control->mHeight;
    }
    if (control->mPosition.y + control->mHeight > control->mAbove) {
        control->mPosition.y = control->mAbove - control->mHeight;
    }
    speed = self->mSpeed;
    place = &self->xeac_;
    if (speed == 0.0f) {
        speed = 48.0f;
    }
    VecSubtract(&control->mPosition, place, &way);
    length = VecLength(&way);
    if (length > speed) {
        VecSetLength(&way, &step, length, speed);
        PSVEC4Add(&step, place, place);
    } else {
        EaseFAllBy8(place, control, 3);
        *place = control->mPosition;
    }
    turn = &self->xebc_;
    angle = AngleWay(turn->y, control->mRotation.y);
    if (ABS((s32)angle) > 128) {
        turn->y += angle > 0.0f ? 128 : -128;
    } else {
        turn->y = control->mRotation.y;
    }
    TransformMake(place, turn);
}

void fn_7F045EC4(Mantis* self) {
    if (fn_7F045A84(self, kMantisNextPhase)) {
        fn_7F045A74(self, kMantisNextPhase);
        if (self->mNextPhase < 0) {
            if ((self->mTarget.mDamage->mLife <= 0 || self->mTarget.mDamage->x16_ <= 0) && self->mPadsSwapped == 1) {
                PadsExchange(0);
            }
            if (self->mEndScript > 0) {
                ScriptCall(self->mEndScript, NULL);
            }
        } else {
            self->mPhase = self->mNextPhase;
            self->mPhaseTime = 0;
        }
    }
}

void fn_7F045F68(s32 on) {
    Message message;
    s32 words[2];

    message.mTo = 0xC4C3;
    message.mWordCount = 2;
    message.mWords = words;
    message.mWords[0] = on ? 0xD182 : 0x6B;
    message.mWords[1] = 0x400;
    MessageSend(&message);
}

void fn_7F045FCC(Mantis* self, s32 on) {
    if (on) {
        if (gState->mItem != 13 && gState->mItem != 12 && self->xe28_ == NULL) {
            self->xe28_ = fn_7F2CF3B4();
        }
    } else {
        if (self->xe28_ != NULL) {
            ActorEndIfAlive(self->xe28_);
        }
        self->xe28_ = NULL;
    }
}

static void MantisCountFade(Mantis* self) {
    if (self->xe5c_ != 0) {
        if (self->xe5c_ > 0) {
            if (--self->xe5c_ == 0) {
                if (!fn_7F045A60(self, 1)) {
                    if (!fn_7F045A84(self, kMantisUnseen)) {
                        SHOW();
                    }
                    fn_7F045FCC(self, 0);
                }
            }
        } else if (++self->xe5c_ == 0) {
            if (fn_7F045A60(self, 1)) {
                HIDE();
                fn_7F045FCC(self, 1);
                fn_7F045F68(1);
            }
        }
    }
}

void fn_7F046114(Mantis* self) {
    Vec4 way;

    VecSubtract(&gSnakePosition, &self->mControl.mPosition, &way);
    self->mControl.mTurn.y = VecYaw(&way);
}

void fn_7F04615C(Mantis* self) {
    Vec4 way;

    VecSubtract(&gAllyPosition, &self->mControl.mPosition, &way);
    self->mControl.mTurn.y = VecYaw(&way);
}

/* The button for the first view, held: after a while Snake sees himself with the eyes of Mantis, until it is let go. */
#define IS_BUSY(stance, item) ((stance) == 7 || (stance) == 5 || (item) == 14 || (item) == 15 || (item) == 21)

void fn_7F0461A4(Mantis* self, s32 time) {
    s32 isHeld = 0;
    s32 isLeft = 0;
    s32 stance = SnakeStance();
    s32 item = SnakeItemInUse();

    if (gState->mFlags & 0x8000) {
        if (gSnakeStatus & 1) {
            isHeld = 1;
        } else {
            isHeld = 0;
        }
    } else if ((self->mPad->mPressed & kPadR1) || (self->mPad->mButtons & kPadR1)) {
        isHeld = 1;
    }
    if (isHeld && !fn_7F045A60(self, kMantisInScene)) {
        self->x10f0_++;
    } else {
        self->x10f0_ = 0;
        lbl_805577E8 = 0;
        if (self->x10f8_ != NULL) {
            ActorEnd(self->x10f8_);
            self->x10f8_ = NULL;
        }
        if (self->x10fc_ != NULL) {
            self->x10fc_ = NULL;
        }
    }
    if (self->x10f0_ == self->x10f4_ - 30 && !IS_BUSY(stance, item)) {
        if (self->x10fc_ == NULL && fn_7F191DD8() == 0) {
            self->x10fc_ = fn_7F1A74DC(60);
        }
        if (self->x10f8_ == NULL) {
            self->x10f8_ = fn_7F1A9A28(120, 4, 100, 128, 10);
        }
    }
    if (self->x10f0_ > self->x10f4_ && !IS_BUSY(stance, item)) {
        lbl_805577E8 = 1;
        if (self->x10f8_ != NULL && self->x10f0_ >= self->x10f4_ + 30) {
            ActorEnd(self->x10f8_);
            self->x10f8_ = NULL;
        }
    } else {
        lbl_805577E8 = 0;
    }
    if ((gSnakeStatus & 0x8000) || (gSnakeStatus & 0x200)) {
        lbl_805577E8 = 0;
    }
    MantisCountFade(self);
    if (!fn_7F045A60(self, 1) && lbl_805577E8) {
        if (isHeld && lbl_7F470F58 == 0 && SnakeItemInUse() != 14 && SnakeItemInUse() != 15 && SnakeItemInUse() != 21) {
            fn_7F045AB0(self, 1);
            lbl_80558EF4 = 1;
            lbl_80580780 = 1;
            fn_7F045AA8(self, -1);
            fn_7F045FCC(self, 1);
            if (gSnakeStatus & 0x40) {
                ButtonsGive(kPadDirections);
            }
            if (self->xe5c_ == 0) {
                if (!fn_7F045A84(self, kMantisUnseen)) {
                    SHOW();
                } else {
                    HIDE();
                }
            }
        }
    } else if (fn_7F045A60(self, 1)) {
        if (gSnakeStatus & 0x40) {
            ButtonsGive(0xF043);
        } else {
            ButtonsTake(0xF043);
        }
        if (gFrames % 120 == 0) {
            SoundPlay(0, 63, 0x6D3);
        }
        SnakeActorPtr->mObject->mFlags &= ~kObjectNowhere;
        SnakeActorPtr->mObject->mFlags &= ~kObjectNotIn;
        ObjectShowInView(SnakeActorPtr->mObject, 0);
        fn_7F046114(self);
        self->mCamera->mTarget = gSnakePosition;
        self->mCamera->mEye.x = self->mBody.mObject->mParts[12].mMatrix.mRow[3].x;
        self->mCamera->mEye.y = self->mBody.mObject->mParts[12].mMatrix.mRow[3].y;
        self->mCamera->mEye.z = self->mBody.mObject->mParts[12].mMatrix.mRow[3].z;
        self->mCamera->mIsOn = 1;
        gSnakeControl->mStep.x = 0.0f;
        gSnakeControl->mStep.z = 0.0f;
        gSnakeControl->mTurn.y = gSnakeControl->mRotation.y;
        gSnakeControl->mRotation.x = 0;
        gSnakeControl->mRotation.z = 0;
        gSnakeControl->mTurn.x = 0;
        gSnakeControl->mTurn.z = 0;
        if (gState->mFlags & 0x8000) {
            if (!(gSnakeStatus & 1)) {
                isLeft = 1;
            }
        } else if (!(self->mPad->mButtons & kPadR1)) {
            isLeft = 1;
        }
        if (isLeft || !lbl_805577E8 || fn_7F045A60(self, kMantisInScene)) {
            fn_7F045A98(self, 1);
            self->mCamera->mIsOn = 0;
            ButtonsGive(~kPadR1);
            fn_7F045FCC(self, 0);
            fn_7F045AA8(self, 1);
            lbl_805577E8 = 0;
        }
        if (self->xe5c_ == 0) {
            HIDE();
        } else {
            SHOW();
        }
    }
}

void fn_7F0467CC(Mantis* self, f32 x, f32 z, f32 speed) {
    Vec4 at;

    self->mGoal.x = x;
    self->mGoal.z = z;
    if (speed > 0.0f) {
        self->mSpeed = speed;
    }
    at.x = x;
    at.z = z;
    at.y = 0.0f;
    at.w = 1.0f;
    fn_7F056E80(&self->mWay, &self->mControl.mMap, &at);
    at = self->mControl.mPosition;
    at.y -= self->mControl.mHeight;
    self->mWay.mHere = fn_7F1025F8(self->mControl.mMap, &at, self->mWay.mHere);
    fn_7F056F80(&self->mWay, &self->mControl);
}

/* while he is in the act where he walks */
#define TURN_ASIDE()                                                             \
    if (self->mAct == MantisGo) {                                           \
        self->mControl.mTurn.y = self->mControl.mTurn.y + ((self->xe64_ - 1) << 10); \
        self->mControl.mTurn.y = self->mControl.mTurn.y & 0xFFF;                 \
    }

void fn_7F046890(Mantis* self) {
    Vec4 at, goal, way;
    f32 distance;
    f32 length;

    at = self->mControl.mPosition;
    at.y = 0.0f;
    self->mWay.mHere = fn_7F1025F8(self->mControl.mMap, &at, self->mWay.mHere);
    fn_7F056F80(&self->mWay, &self->mControl);
    distance = fn_7F056F20(&self->mWay, &self->mControl.mPosition);
    goal = self->mWay.mNextPoint;
    goal.y = 0.0f;
    VecSubtract(&goal, &at, &way);
    length = VecLength(&way);
    self->mIsThere = 0;
    if (distance < self->mSpeed) {
        self->mControl.mStep = way;
        self->mIsThere = 1;
    } else {
        VecSetLength(&way, &self->mControl.mStep, length, self->mSpeed);
    }
    TURN_ASIDE();
}

void fn_7F0469EC(Mantis* self) {
    Vec4 at, goal, way;
    f32 length;

    at = self->mControl.mPosition;
    goal = self->mGoal;
    goal.y = 0.0f;
    at.y = 0.0f;
    VecSubtract(&goal, &at, &way);
    length = VecLength(&way);
    self->mIsThere = 0;
    if ((s8)self->mControl.mWallCount != 0) {
        self->mIsThere = 1;
    }
    if (length < self->mSpeed) {
        self->mControl.mStep = way;
        self->mIsThere = 1;
    } else {
        VecSetLength(&way, &self->mControl.mStep, length, self->mSpeed);
    }
    TURN_ASIDE();
}

/* in the acts where he comes near he doesn't go to one close to Snake */
#define CHECK_POINT()                                       \
    if (self->mIsNear || self->x1124_) {                    \
        VecSubtract(&gSnakePosition, point, &way);          \
        way.y = 0.0f;                                       \
        if (VecLength(&way) <= 4000.0f) {                   \
            isClose = 1;                                    \
        } else {                                            \
            isClose = 0;                                    \
        }                                                   \
    }

void fn_7F046B18(Mantis* self, f32 speed) {
    Vec4 way;
    s32 count = self->mPointCount;
    s32 isClose;
    Vec4* point;

    point = &self->mPoints[RandomUnsigned(32) % count];
    isClose = 0;
    CHECK_POINT();
    while ((point->x == self->mGoal.x && point->z == self->mGoal.z) || isClose) {
        point = &self->mPoints[RandomUnsigned(32) % count];
        CHECK_POINT();
    }
    fn_7F0467CC(self, point->x, point->z, speed);
}

s32 fn_7F046C98(Mantis* self) {
    Vec4 way;
    s32 yaw;
    s32 angle;

    VecSubtract(&self->mWay.mNextPoint, &self->mControl.mPosition, &way);
    yaw = VecYaw(&way);
    angle = (yaw - (self->mControl.mTurn.y & 0xFFF)) & 0xFFF;
    if (angle < 0x800) {
        if (angle < 0x100) {
            return 1;
        }
        return angle > 0x500 ? 3 : 4;
    }
    if (angle > 0xF00) {
        return 1;
    }
    return angle < 0xB00 ? 3 : 2;
}

void fn_7F046D4C(Mantis* self) {
    switch (self->mPhase) {
    case 2:
    case 9: {
        u16 before = self->mActNumber;
        s32 number = before;

        switch (gState->mDifficulty) {
        case 10:
        case 20:
            if ((number == 5 || number == 8) && self->mAttack == NULL) {
                number++;
            }
            break;
        case 30:
        case 40:
            if ((number == 6 || number == 7) && self->mAttack == NULL) {
                number++;
            }
            break;
        default:
            if ((number == 5 || number == 6 || number == 7) && self->mAttack == NULL) {
                number++;
            }
            break;
        }
        if (gMantisActs[number] == MantisCircleAct && gMantisActs[before] == MantisOrbitAct) {
            self->mActNumber = number;
            fn_7F0467CC(self, -1000.0f, -1400.0f, 80.0f);
            fn_7F045AC0(self, MantisGo);
        } else {
            self->mActNumber = number;
            fn_7F045AC0(self, gMantisActs[number]);
        }
        break;
    }
    case 8:
        fn_7F045AC0(self, MantisAppear);
        break;
    case 3:
        fn_7F045AC0(self, MantisSceneMeryl);
        break;
    }
}

/* to the other side of Meryl than Snake's */
void fn_7F046F04(Mantis* self) {
    Matrix matrix;
    Vec4 way;
    Angles angles;

    VecSubtract(&gSnakePosition, &gAllyPosition, &way);
    angles.x = angles.z = 0;
    angles.y = VecYaw(&way);
    TransformMake(&gAllyPosition, &angles);
    TransformMove(&sBehindMeryl);
    TransformGet(&matrix);
    fn_7F0467CC(self, matrix.mRow[3].x, matrix.mRow[3].z, 48.0f);
    fn_7F0469EC(self);
    fn_7F046114(self);
}

void fn_7F046FA8(Mantis* self) {
    self->x1027_ = 0;
    if (self->mRefraction != -1) {
        RefractionRemove(self->mBody.mObject);
        self->mRefraction = -1;
    }
}

void fn_7F046FF4(Mantis* self) {
    GXColor color = {20, 20, 30, 128};

    if (lbl_8059F24C & 1) {
        self->x1027_ = 1;
    } else if (self->mRefraction != 5) {
        RefractionAdd(self->mBody.mObject, color, 1);
        self->mRefraction = 5;
    }
}

void fn_7F047070(Mantis* self) {
    if (!fn_7F045A84(self, kMantisFloats)) {
        self->xe7c_.y = -32.0f;
        self->mControl.mStep.y += self->xe7c_.y;
    }
}

void fn_7F0470C4(Mantis* self, Matrix* to) {
    Vec4 way, flat;
    Vec4 angles;

    ((f32*)&angles)[2] = 0.0f;
    VecSubtract(&self->mControl.mPosition, &gSnakePosition, &way);
    ((f32*)&angles)[1] = VecYaw(&way);
    flat.x = way.y;
    flat.z = sqrt(way.x * way.x + way.z * way.z);
    ((f32*)&angles)[0] = (-VecYaw(&flat) - 0x400) & 0xFFF;
    MatrixTurnZ(to, to, ((f32*)&angles)[2]);
    MatrixTurnY(to, to, ((f32*)&angles)[1]);
    MatrixTurnX(to, to, ((f32*)&angles)[0]);
    to->mRow[3].x = self->mControl.mPosition.x;
    to->mRow[3].y = self->mControl.mPosition.y;
    to->mRow[3].z = self->mControl.mPosition.z;
}

/* He says something about what Snake just did, and "most" frames later it is known: *isKnown is 1 for a frame. */
static void MantisTease(Mantis* self, u8* frames, u8 most, s32* isKnown, s32 now) {
    if (now && *frames == 0) {
        (*frames)++;
        SpeechAddVoice(self->mVoices[kLineTease]);
        SpeechAddText(self->mTexts[kLineTease]);
    }
    if (*isKnown) {
        *isKnown = 0;
    }
    if (*frames) {
        if (++*frames >= most) {
            *isKnown = 1;
            *frames = 0;
            self->xfef_ = 8;
        }
    }
}

void fn_7F0472A0(Mantis* self) {
    s32 i, isOff;

    for (i = 0; i < kPads; i++) {
        isOff = 0;
        if (gPads[i].mFlags & (kPadOff | kPadOffByScript | kPadOffInPause)) {
            isOff = 1;
            break;
        }
    }
    if (gPause || fn_7F045A60(self, kMantisInScene) || isOff) {
        return;
    }
    if (self->mPhase == 0 || self->mPhase == 6 || self->mPhase == 4) {
        fn_7F045AE0();
        return;
    }
    MantisTease(self, &self->x1030_[0], 40, &lbl_8057F928, lbl_80580A24 == 9);
    MantisTease(self, &self->x1030_[1], 40, &lbl_8057F950, lbl_80580A24 == 8);
    MantisTease(self, &self->x1030_[2], 1, &lbl_8057F960, lbl_80580A24 == 17 || lbl_80580A24 == 10 || lbl_80580A24 == 11);
    MantisTease(self, &self->x1030_[3], 20, &lbl_8057F96C, lbl_80580A24 == 6);
    MantisTease(self, &self->x1030_[4], 1, &lbl_8057FB78, lbl_80580A24 == 7);
}

void fn_7F04746C(Mantis* self, s32 what) {
    Message message;
    s32 words[2];

    message.mTo = self->mName;
    message.mWordCount = 2;
    message.mWords = words;
    message.mWords[0] = 0x491D;
    message.mWords[1] = (s16)what;
    MessageSend(&message);
}

void fn_7F0474B8(Mantis* self, s32 time) {
    s32 frames = 345;

    if (self->mBlackouts) {
        frames = 217;
    }
    if (time >= frames / 2) {
        self->mPicture1->mFlags |= 0x8000;
        self->mPicture2->mFlags &= ~0x8000;
    } else {
        self->mPicture1->mFlags &= ~0x8000;
    }
    self->mPictureBack->mFlags &= ~0x8000;
}

void fn_7F047524(Mantis* self) {
}

void fn_7F047528(s32 r3, s32 r4) {
    Message message;
    s32 words[4];

    message.mTo = 0x28DCE6;
    message.mWordCount = 4;
    message.mWords = words;
    message.mWords[0] = 0x3238;
    message.mWords[1] = r3;
    message.mWords[2] = -1;
    message.mWords[3] = r4;
    MessageSend(&message);
}

void fn_7F047588(Mantis* self, Vec4* from, Vec4* to, f32 distance, s16* yaw, s16* yawTo) {
    Vec4 way, step, eye;
    f32 height = to->y;

    to->y = from->y;
    VecSubtract(from, to, &way);
    VecSetLength(&way, &step, VecLength(&way), distance);
    VecSubtract(from, &step, &eye);
    FirstPersonFlag[0] = 1;
    to->y = height;
    eye.y = height;
    if (fn_7F10B744(self->mControl.mMap, from, &eye, 0x4F, 0, 0)) {
        fn_7F10B7C4(&eye);
        if (eye.z <= -1084.0f && eye.z >= -1916.0f && eye.x > 5895.0f) {
            eye.x = 5895.0f;
        }
        VecSubtract(from, &eye, &way);
        if (VecLength(&way) < 500.0f) {
            eye.y += 500.0f;
        }
    }
    self->mCamera->mEye = eye;
    self->mCamera->mTarget = *from;
    self->mCamera->mDistance = distance;
    if (yaw != NULL) {
        *yaw = (self->mCamera->mAngles.y + 0x800) & 0xFFF;
    }
    if (yawTo != NULL) {
        *yawTo = self->mCamera->mAngles.y;
    }
    self->mCamera->mIsOn = 1;
}

void fn_7F047778(Mantis* self) {
    if (self->mAttack != NULL && *self->mAttack <= 0) {
        self->mAttack = NULL;
    }
}

void fn_7F04779C(void) {
    gMantisCircle = -1;
    gMantisSwap = -1;
    gMantisSwarm = -1;
    gMantisStomp = -1;
    gMantisThrow1 = -1;
    gMantisThrow2 = -1;
    gMantisThrow3 = -1;
    lbl_805816D0 = -1;
    gMantisOrbit = -1;
}

void fn_7F0477EC(Mantis* self) {
    s32 time, step;

    if (self->xec4_ != 2) {
        time = gFrames % 128;
        step = AngleSin(time * 32) - AngleSin((time - 1) * 32);
        self->mControl.mStep.y += step * 160 / 4096;
    }
}

void fn_7F047894(Mantis* self, s32 what) {
    ScriptArgs args;
    s32 value;

    args.mCount = 1;
    args.mValues = &value;
    value = what;
    ScriptCall(self->mScripts[5], &args);
}

void fn_7F0478D0(Mantis* self) {
    if (fn_7F045A84(self, kMantisUnseen)) {
        if (SnakeItemInUse() == 13) {
            SHOW();
        } else {
            HIDE();
        }
    }
}

void fn_7F047938(void) {
    if (lbl_80558EC0) {
        lbl_8057F96C = 1;
    }
    if (lbl_805577C0) {
        lbl_8057FB78 = 1;
    }
}

/* Is Meryl between the two? */
void fn_7F047974(Mantis* self) {
    s32 mine = fn_7F17427C(&self->mControl.mPosition, &gAllyPosition);

    if (AngleBetween(fn_7F17427C(&gSnakePosition, &gAllyPosition), mine) <= 0x200) {
        fn_7F045B10(self, 0x4000);
    } else {
        fn_7F045A74(self, 0x4000);
    }
}

void fn_7F0479F4(Mantis* self) {
    f32 way;

    way = gAllyPosition.x - self->mControl.mPosition.x;
    if (way > 750.0f || way < -750.0f) {
        return;
    }
    way = gAllyPosition.z - self->mControl.mPosition.z;
    if (way > 750.0f || way < -750.0f) {
        return;
    }
    fn_7F045B10(self, 0x8000);
}

void fn_7F047A70(Mantis* self, Vec4* from, Vec4* to, f32 distance) {
    Vec4 way, step;

    VecSubtract(from, to, &way);
    VecSetLength(&way, &step, VecLength(&way), distance);
    self->mCamera->mTarget.x = to->x + step.x;
    self->mCamera->mTarget.z = to->z + step.z;
}

static void MantisPushApart(Mantis* self) {
    Target* target = &self->mTarget;

    target->mDamage->x00_ = self->mControl.mStep;
    TargetsPushApart(target, &self->mPushTarget);
}

void fn_7F047B50(Mantis* self, s32 frames) {
    fn_7F045AB0(self, kMantisSafe);
    self->mSafeTime = frames;
    self->mTarget.mFlags &= ~0x91;
}

void fn_7F047B98(Mantis* self) {
    fn_7F045A98(self, kMantisSafe);
    fn_7F045A74(self, 0x200);
    self->mSafeTime = 0;
    self->mTarget.mFlags |= 0x91;
    if (!fn_7F045A84(self, kMantisUnseen)) {
        SHOW();
    }
}

static void MantisCountSafe(Mantis* self) {
    if (self->mSafeTime) {
        if (--self->mSafeTime == 0) {
            if (!fn_7F045A84(self, 0x200)) {
                SHOW();
            }
            fn_7F047B98(self);
        }
    }
    if (self->xfef_) {
        if (--self->xfef_ == 0) {
            if (!fn_7F045A60(self, kMantisSafe)) {
                self->mTarget.mFlags |= 0x95;
            }
        } else {
            self->mTarget.mFlags &= ~0x91;
        }
    }
}

static void MantisForgetHit(Target* attack) {
    attack->mHit &= ~0x81LL;
    attack->mDamage->x10_ = 0;
    attack->mDamage->mForce = 0;
    attack->mDamage->x16_ = 0;
    attack->mDamage->x00_ = lbl_7F493220;
    attack->mKind = 0;
}

/* fn_7F047D3C: which act is next. The steps of mActNumber: 0 black, 1 to 3 he appears, 4 and more the attacks. */
#define NEXT_APPEARANCE()                                       \
    self->mActNumber = number + 1;                              \
    NEXT_APPEARANCE_REST()
#define NEXT_APPEARANCE_REST()                                  \
    if (self->x111c_) {                                         \
        self->mActNumber--;                                     \
    }                                                           \
    if (self->mActNumber == 4) {                                \
        self->mIsNear = 0;                                      \
        fn_7F0467CC(self, -1000.0f, -1400.0f, 80.0f);           \
        self->x1118_ = 1;                                       \
        act = MantisGo;                                    \
        fn_7F046FA8(self);                                      \
        if (!fn_7F045A60(self, 1)) {                            \
            fn_7F045AA8(self, 1);                               \
        }                                                       \
    } else {                                                    \
        fn_7F047B50(self, 0);                                   \
        act = MantisVanish;                                  \
    }
#define WALK_ON()                                               \
    fn_7F046B18(self, 80.0f);                                   \
    act = MantisGo
#define NEXT_ATTACK(skip)                                       \
    if (self->mAct == MantisGo) {                          \
        act = MantisGo;                                    \
    } else if (self->mAttack != NULL) {                         \
        act = gMantisActs[number];                              \
        fn_7F045B10(self, kMantisAttacked);                     \
    } else {                                                    \
        number++;                                               \
        if (number == 10) {                                     \
            if (self->mBlackouts < 2) {                         \
                number = 0;                                     \
            } else {                                            \
                number = 1;                                     \
            }                                                   \
        }                                                       \
        skip                                                    \
        self->mActNumber = number;                              \
        if (number != 1) {                                      \
            act = gMantisActs[number];                          \
        } else {                                                \
            fn_7F047B50(self, 0);                               \
            act = MantisVanish;                              \
        }                                                       \
    }

void fn_7F047D3C(Mantis* self) {
    MantisAct act;
    s32 number;

    fn_7F045A74(self, kMantisAttacked);
    switch (self->mPhase) {
    case 2:
        number = self->mActNumber;
        if (gState->mDifficulty >= 50) {
            switch (number) {
            case 0:
                act = MantisBlackout;
                break;
            case 1:
            case 2:
            case 3:
                NEXT_APPEARANCE();
                break;
            case 5:
            case 6:
            case 7:
                WALK_ON();
                break;
            case 4:
            case 8:
            case 9:
            default:
                NEXT_ATTACK(if (number == 5 && self->x10d8_[0]) { number = 6; })
                break;
            }
        } else if (gState->mDifficulty == 40) {
            switch (number) {
            case 0:
                act = MantisBlackout;
                break;
            case 1:
            case 2:
            case 3:
                NEXT_APPEARANCE();
                break;
            case 6:
            case 7:
                WALK_ON();
                break;
            case 4:
            case 5:
            case 8:
            case 9:
            default:
                NEXT_ATTACK()
                break;
            }
        } else if (gState->mDifficulty == 30) {
            switch (number) {
            case 0:
                act = MantisBlackout;
                break;
            case 1:
            case 2:
            case 3:
                NEXT_APPEARANCE();
                break;
            case 6:
            case 7:
                WALK_ON();
                break;
            case 4:
            case 5:
            case 8:
            case 9:
            default:
                NEXT_ATTACK()
                break;
            }
        } else {
            switch (number) {
            case 0:
                act = MantisBlackout;
                break;
            case 1:
            case 2:
            case 3:
                self->mActNumber++;
                NEXT_APPEARANCE_REST();
                break;
            case 5:
            case 8:
                WALK_ON();
                break;
            case 4:
            case 6:
            case 7:
            case 9:
            default:
                NEXT_ATTACK()
                break;
            }
        }
        break;
    case 1:
        act = MantisSceneLeave;
        break;
    case 0:
    case 4:
    case 6:
        act = MantisWait;
        break;
    case 8:
        fn_7F047B50(self, 0);
        act = MantisVanish;
        break;
    case 3:
    case 5:
    case 7:
    case 9:
    default:
        if (self->mAttack != NULL) {
            act = self->mAct;
            fn_7F045B10(self, kMantisAttacked);
        } else {
            number = self->mActNumber == 10 ? 11 : 10;
            self->mActNumber = number;
            act = gMantisActs[number];
        }
        break;
    }
    fn_7F045AC0(self, act);
    if (act == MantisVanish) {
        fn_7F047B50(self, 32);
        self->x1120_ = 1;
    } else {
        fn_7F047B50(self, 32);
    }
}

/* Now and then he says something after a hit, but not when he is about to go down. */
#define COMPLAIN(least)                                                                                     \
    if (RandomSigned(64) > least) {                                                                         \
        if (self->mPhase == 2 && (self->mTarget.mDamage->mLife <= 43 || self->mTarget.mDamage->x16_ <= 43)) { \
            return;                                                                                         \
        }                                                                                                   \
        if (self->mPhase == 4 && (self->mTarget.mDamage->mLife <= 34 || self->mTarget.mDamage->x16_ <= 34)) { \
            return;                                                                                         \
        }                                                                                                   \
        line = RandomUnsigned(2) ? kLineHurt2 : kLineHurt1;                                                                   \
        SpeechAddVoice(self->mVoices[line]);                                                                   \
        SpeechAddText(self->mTexts[line]);                                                                    \
    }

static void MantisHurtAct(Mantis* self, s32 time) {
    s32 line;

    if (time == 0) {
        s32 motion;

        SHOW();
        if (self->mRefraction == 5) {
            self->mStep = 1;
        }
        fn_7F046FA8(self);
        fn_7F045A74(self, kMantisUnseen);
        motion = gFrames & 1 ? kMotionHurt1 : kMotionHurt2;
        self->mBody.mMotion->mLayers->mNumber = -1;
        MantisSetMotion(self, motion, 4);
        fn_7F047B50(self, 0);
        self->mControl.mStep = lbl_7F493220;
    }
    if (MantisMotionDone(self)) {
        fn_7F047D3C(self);
        fn_7F045A98(self, kMantisReacts);
        if (self->mPort == 3 || (self->mPort == 1 && self->x1104_ == 0) || (self->mPort == 2 && self->x110c_ == 0) ||
            fn_7F045A84(self, 0x400)) {
            COMPLAIN(0)
        }
    }
}

static void MantisHurtLightAct(Mantis* self, s32 time) {
    s32 line;

    if (time == 0) {
        if (self->mRefraction == 5) {
            self->mStep = 1;
        }
        fn_7F046FA8(self);
        SHOW();
        fn_7F045A74(self, kMantisUnseen);
        MantisSetMotion(self, kMotionHurtLight, 4);
        fn_7F047B50(self, 0);
        self->mControl.mStep = lbl_7F493220;
    }
    if (MantisMotionDone(self)) {
        fn_7F047D3C(self);
        fn_7F045A98(self, kMantisReacts);
        if (self->mPort == 3 || (self->mPort == 1 && self->x1104_ == 0) || (self->mPort == 2 && self->x110c_ == 0)) {
            COMPLAIN(-16)
        }
    }
}
