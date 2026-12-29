#include "Engine/Actor.h"
#include "Engine/Channel.h"
#include "Engine/GameState.h"
#include "Engine/gcn_dgd.h"
#include "Engine/Light.h"
#include "Engine/Pad.h"
#include "Engine/Resource.h"
#include "Engine/Script.h"
#include "Engine/System.h"
#include "Engine/Vector.h"
#include "Engine/ViewClear.h"
#include "Game/Camera.h"
#include "Game/Effects.h"
#include "Game/GameTask.h"
#include "Game/Gear.h"
#include "Game/LaserGun.h"
#include "Game/MerylAlly.h"
#include "Game/Raven.h"
#include "Game/SnakeActor.h"
#include "Game/Wolf.h"
#include "Sdk/MTX.h"
#include "Sound/Playing.h"
#include "Sound/Voice.h"

/* Sniper Wolf's actor: what the script asks for, her body, her targets, and her frame. What she does is in WolfThink.c. */

enum { kSceneFight = 0, kSceneSnow = 1, kSceneDying = 2 };      /* Wolf.mScene. Guesses from what differs */

typedef struct WolfBox {
    Vec4 mSize;                     /* 0x00  w: the bone it goes with */
    Vec4 mOffset;                   /* 0x10 */
} WolfBox;

void* fn_7F21A3B0(s32 frames, s32 r4);                      /* the actor of something that lasts so long (a guess) */

s32 lbl_7F471690 = -1500;
Angles lbl_7F471694 = {0, 0, 0, 0};
static Vec4 sWolfMouth = {0.0f, -30.0f, 130.0f, 0.0f};
static s32 sWolfBreath = 9;

void* WolfGear(Body* body);
void* WolfParkaGear(Body* body);
static void WolfShowLife(Wolf* self);
static void WolfShowView(Wolf* self);
static void WolfInitWear(Wolf* self);

/* The script's functions she ends with. */
static void WolfCallBeaten(Wolf* self) {
    ScriptArgs args;
    s32 values[3];

    if (self->x1238_ >= 0) {
        values[0] = gSnakePosition.x;
        values[1] = gSnakePosition.y;
        values[2] = gSnakePosition.z;
        args.mCount = 3;
        args.mValues = values;
        ScriptCall(self->x1238_, &args);
    }
}

static void WolfCallLeft(Wolf* self) {
    ScriptArgs args;
    s32 values[5];

    values[0] = self->mControl.mPosition.x;
    values[1] = self->mControl.mPosition.y;
    values[2] = self->mControl.mPosition.z;
    values[3] = self->mControl.mRotation.y;
    values[4] = self->mLife;
    args.mCount = 5;
    args.mValues = values;
    ScriptCall(self->x125c_, &args);
}

static s32 WolfReadVectors(char* at, Vec4* to) {
    s32 count = 0;

    for (;;) {
        at = ScriptMore();
        if (at == NULL) {
            break;
        }
        ScriptFloats3(at, &to->x);
        to++;
        count++;
    }
    return count;
}

static void WolfReadVector(char* at, Vec4* to) {
    at = ScriptMore();
    if (at != NULL) {
        ScriptFloats3(at, &to->x);
    }
}

/* From above between the two, while Snake goes away. */
static void WolfEndCamera(Wolf* self) {
    Vec4 eye;
    Vec4 target;
    Vec4 snake;
    f32 across;
    Camera* view;

    eye.x = gSnakePosition.x / 2.0f;
    eye.y = 4000.0f;
    snake = gSnakePosition;
    snake.y = 2500.0f;
    across = self->mControl.mPosition.x - gSnakePosition.x;
    if (across < 0.0f) {
        across = -across;
    }
    eye.z = across / 4.0f + (2000.0f + gSnakePosition.z);
    target.x = (s32)((15.0f * eye.x + snake.x) / 16.0f);
    target.y = (s32)((15.0f * eye.y + snake.y) / 16.0f);
    target.z = (s32)((15.0f * eye.z + snake.z) / 16.0f);
    SetCameraLookAt(gChannels, &eye, &target, 320.0f);
    view = ViewGet(0);
    CameraSetBlend(view, 0, 0, 0, 0);
    view->mEye = eye;
    view->mTarget = target;
    view->mZoom = 320.0f;
}

static void WolfUpdate(Wolf* self) {
    Control* control;

    if (self->mHasOther) {
        fn_7F07BB50(&self->mTextWindow, &self->mTextX, 0);
    }
    if (self->mMusic == 1) {
        self->mMusic = 2;
    }
    if (self->mIsScene) {
        self->mControl.mPosition.x = 2000.0f;
        self->mControl.mPosition.y = -16275.0f;
        self->mControl.mPosition.z = -14800.0f;
        self->mControl.mTurn.y = 3548;
    }
    control = &self->mControl;
    if (self->mScene == 0) {
        control->mStep.z = 0.0f;
    }
    fn_7F04291C(&self->mBody);
    self->mControl.mHeight = self->mBody.mHeight;
    self->mControl.mStep.y = -32.0f;
    fn_7F023170(control);
    fn_7F0429C4(&self->mBody);
    WolfShowView(self);
    WolfShowLife(self);
    LightsAt(&control->mPosition, &self->mLighting, &self->mBody.mObject->mLights);
    if (self->mEndCamera == 1 && gState->mLife != 0 && gPlayStopWait == 0) {
        WolfEndCamera(self);
    }
    if (self->mIsDone == 1) {
        Vec4 way;

        if (self->mScene != 0 && gSnakePosition.z < -14000.0f && self->mEndCamera == 0) {
            gState->mWeapon = 0;
            if (gState->mItem != 16 && gState->mItem != 22 && gState->mItem != 23 && gState->mItem != 26 && gState->mItem != 23) {
                gState->mItem = 0;
            }
            self->mEndTask = fn_7F21A3B0(2000000000, 0);
            self->mEndCamera = 1;
            if (self->mControl.mPosition.x > gSnakePosition.x) {
                self->x1250_ = 1;
                self->mEndSide = 1;
            } else {
                self->x1250_ = -1;
                self->mEndSide = -1;
            }
        }
        PSVEC4Subtract(&self->mControl.mPosition, &gSnakePosition, &way);
        if ((s32)PSVECMag(&way) < self->x124c_ || (self->mEndSide == -1 && self->mControl.mPosition.x > gSnakePosition.x)
            || (self->mEndSide == 1 && self->mControl.mPosition.x <= gSnakePosition.x)) {
            self->mEndTask = NULL;
            ActorEnd(self->mGear);
            ActorEnd(self);
        }
    } else {
        WolfAct(self);
    }
    if (gFrames % 128 == 0) {
        fn_7F20C798(&self->mBody.mObject->mParts[12].mMatrix, &sWolfMouth, &sWolfBreath);
        if (self->mScene == 2 && self->mLife <= 0
            && (self->xd98_ == 0 || (self->xd98_ != 0 && !fn_80051BB0(self->xd98_, 0, 0)))) {
            self->xd98_ = fn_800501FC(0x191, 0, &self->mControl.mPosition, 0, 0, 0, 11, 0, 0, 0x20);
        }
        if (self->mScene == 2 && self->xd98_ != 0) {
            Vec4 way;
            s32 distance, volume, level;

            PSVEC4Subtract(ViewGet(0), &self->mControl.mPosition, &way);
            distance = VecLength(&way);
            volume = 10.0f + 100.0f * (1.0f - distance / 40000.0f);
            level = fn_80052050(volume < 10 ? 10 : volume > 100 ? 100 : volume);
            fn_800506B8(self->xd98_, level, 10);
        }
    }
}

static void WolfInitControl(Control* control, s32 name, s32 map) {
    fn_7F022FB4(control, name, 0, 0);
    control->x38_[0] = 750.0f;
    control->mHeight = 1049.0f;
    fn_7F023F7C(control, 1200, 450, 500);
    fn_7F023FEC(control);
    fn_7F024034(control);
    fn_7F0688B0(control, 3);
    fn_7F023FDC(control);
    fn_7F023FCC(control);
    control->x9c_ |= 0x20;
    control->mFlags |= 4;
    control->xb4_ |= 0x2000000;
    fn_7F024060(control, 4);
}

static void WolfInitBody(Body* body, s32 name, Control* control, Lighting* light) {
    fn_7F04272C(body, name, 0x122);
    fn_7F042B20(body, light);
    fn_7F042C2C(body, 2, 0x313AA9, 0x20000);
    fn_7F042B6C(body, &control->mStep);
    fn_7F042C94(body, 0, 0, 0, 0xFFFFF, 0);
    fn_7F023E5C(control, body);
}

static void WolfInitGun(Wolf* self) {
    s32 b;
    Vec4 a;

    self->mGear = NewLaserGun(&self->mBody.mObject->mParts[0].mMatrix, &self->mBody.mObject->mParts[6].mMatrix,
                              &self->mBody.mObject->mParts[10].mMatrix, (s32)&a, (s32)&b, 25, 0x1CEC7);
    LaserGunAttach(self->mGear, &self->mBody);
    LaserGunShow(self->mGear, 0);
}

static s32 WolfPlaceControl(Control* control) {
    fn_7F023FB4(control, 750.0f, 100.0f + control->mPosition.y);
    fn_7F023EA8(control);
    return 0;
}

static void WolfMakeBar(Wolf* self) {
    LifeBar* bar = &self->mLifeBar;
    u16 life = self->mMaxLife * 5;

    fn_7F27E314(bar, "SNIPER WOLF", 16, 180, 3, life, life, 0, 30, 10);
    fn_7F27E4C4(bar, 2);
    fn_7F27E598(bar, life, life, 0, 30);
    fn_7F27E0C8(bar);
    fn_7F27E638(bar);
}

static s32 WolfInitMark(Wolf* self) {
    RadarAdd(&self->mMark, &self->mControl.mPosition, 11, self->mControl.mMapBit);
    fn_7F03C1DC(&self->mMark, 2000.0f, -1600.0f);
    fn_7F041A9C(&self->mMark, self->mControl.mRotation.y, 0x200, 8128.0f, 1);
    return 0;
}

static s32 WolfInit(Wolf* self, s32 name, s32 map) {
    Control* control = &self->mControl;
    Body* body;
    char* at;
    s32 i;

    self->xf3c_ = 0;
    self->xf34_ = 1000;
    WolfInitControl(control, name, map);
    body = &self->mBody;
    if ((at = ScriptFind('k')) != NULL) {
        self->mScene = ScriptValue(at);
    } else {
        self->mScene = 0;
    }
    lbl_7F471690 = self->mScene == 0 ? -1500 : -1650;
    if (self->mScene == 0) {
        WolfInitBody(body, 0x313AA9, control, &self->mLighting);
    } else if (self->mScene == 1) {
        WolfInitBody(body, 0xD38CEA, control, &self->mLighting);
    } else if (!(gState->mFlags & 8)) {
        WolfInitBody(body, 0x5292DF, control, &self->mLighting);
    } else {
        WolfInitBody(body, 0xD38CEA, control, &self->mLighting);
    }
    WolfInitGun(self);
    if ((at = ScriptFind('u')) != NULL) {
        self->mPlaceCount = ScriptValue(at);
    } else {
        self->mPlaceCount = 1;
    }
    if ((at = ScriptFind('p')) != NULL) {
        for (i = 0; i < self->mPlaceCount; i++) {
            WolfReadVector(at, &self->mPlaces[i]);
        }
    } else {
        for (i = 0; i < self->mPlaceCount; i++) {
            self->mPlaces[i] = lbl_7F493220;
        }
    }
    if ((at = ScriptFind('m')) != NULL) {
        for (i = 0; i < self->mPlaceCount; i++) {
            at = ScriptMore();
            if (at != NULL) {
                self->mPlaceKinds[i] = ScriptValue(at);
            }
        }
    } else {
        for (i = 0; i < self->mPlaceCount; i++) {
            self->mPlaceKinds[i] = 0;
        }
    }
    self->xe08_ = 300000;
    self->mClip = 5;
    if ((at = ScriptFind('h')) != NULL) {
        self->mMaxLife = ScriptValue(at);
    } else {
        self->mMaxLife = 5;
    }
    self->mLife = self->mMaxLife;
    if (self->mMaxLife == -1) {
        self->mIsScene = 1;
        self->mSceneHit = 0;
    } else {
        self->mIsScene = 0;
        self->mSceneHit = 0;
    }
    if (self->mScene == 0) {
        ActorLink(self, HairNew(0xD67916, 0x2945F8, 15, &self->mBody, &lbl_7F493220, &gNoAngles, 0, 0, 0x761A1E, 1.0f));
    } else {
        ActorLink(self, HairNew(0xD67916, 0x738E2C, 15, &self->mBody, &lbl_7F493220, &gNoAngles, 0, 0, 0xBABEA1, 1.0f));
    }
    if ((at = ScriptFind('o')) != NULL) {
        self->mLine = ScriptValue(at);
        if (self->mScene == 1 && (gState->mDifficulty == 40 || gState->mDifficulty == 50)) {
            self->mLine = 16000;
        }
    } else {
        self->mLine = 17250;
    }
    if ((at = ScriptFind('c')) != NULL) {
        self->x1238_ = ScriptValue(at);
        self->x123c_ = 1;
    } else {
        self->x1238_ = -1;
        self->x123c_ = 0;
    }
    if ((at = ScriptFind('j')) != NULL) {
        self->x125c_ = ScriptValue(at);
    } else {
        self->x125c_ = -1;
    }
    if ((at = ScriptFind('r')) != NULL) {
        Vec4 place[2];              /* where she lies; her direction, and her life if she isn't beaten yet */

        WolfReadVectors(at, place);
        if (place[1].y == 0.0f) {
            self->mControl.mPosition = place[0];
            self->mControl.mRotation.x = 0;
            self->mControl.mRotation.y = place[1].x;
            self->mControl.mRotation.z = 0;
            self->mControl.mTurn = self->mControl.mRotation;
            self->mIsDone = 1;
        } else {
            self->mLife = place[1].y;
        }
    }
    self->x1240_ = -1;
    if ((at = ScriptFind('d')) != NULL) {
        self->x1240_ = ScriptValue(at);
    } else {
        self->x1240_ = -1;
    }
    if ((at = ScriptFind('i')) != NULL) {
        self->x1258_ = ScriptValue(at);
    } else {
        self->x1258_ = -1;
    }
    if ((at = ScriptFind('e')) != NULL) {
        self->mScript = ScriptValue(at);
    } else {
        self->mScript = -1;
    }
    if ((at = ScriptFind('g')) != NULL) {
        self->x124c_ = ScriptValue(at);
    } else {
        self->x124c_ = 5000;
    }
    if ((at = ScriptFind('q')) != NULL) {
        self->x1260_ = ScriptValue(at);
    } else {
        self->x1260_ = 0;
    }
    fn_7F042B20(body, &self->mLighting);
    if ((at = ScriptFind('b')) != NULL) {
        self->mHasOther = ScriptValue(at);
    } else {
        self->mHasOther = 0;
    }
    if (self->mHasOther) {
        fn_7F07B92C(&self->mTextWindow, &self->mTextX);
        PadWatchOther(1, 0);
    }
    WolfInitThink(self);
    self->x1290_ = lbl_7F471694;
    if (self->mIsScene) {
        self->x1238_ = -1;
        self->x125c_ = -1;
        self->x1240_ = -1;
        self->mScript = -1;
        self->x1258_ = -1;
    }
    WolfPlaceControl(control);
    WolfInitMark(self);
    WolfInitWear(self);
    return 0;
}

static void WolfEnd(Wolf* self) {
    fn_7F023E10(&self->mControl);
    fn_7F042AAC(&self->mBody);
    TargetEnd(&self->mTouch);
    RadarRemove(&self->mMark);
    if (!self->mIsScene) {
        fn_7F27E1C0(&self->mLifeBar);
    }
    if (self->mIsDone == 1 && self->x123c_ == 1) {
        WolfCallBeaten(self);
    } else if (self->x125c_ != -1) {
        WolfCallLeft(self);
    }
    if (self->mWear != NULL) {
        ActorEndIfAlive(self->mWear);
    }
    if (lbl_80580B64 != NULL) {
        fn_7F28FF84(NULL);
        fn_7F28FFA0(NULL);
    }
    if (self->xd98_ != 0 && fn_80051BB0(self->xd98_, 0, 0)) {
        fn_80050B54(self->xd98_, 3);
        self->xd98_ = 0;
    }
    if (self->xd9c_ != 0 && fn_80051BB0(self->xd9c_, 0, 0)) {
        fn_80050B54(self->xd9c_, 3);
        self->xd9c_ = 0;
    }
}

static void WolfShowLife(Wolf* self) {
    if (!self->mIsScene) {
        self->mLifeBar.mLife = self->mTouch.mDamage->mLife >= 0 ? self->mTouch.mDamage->mLife : 0;
        self->mLifeBar.mStamina = self->mTouch.mDamage->x16_ >= 0 ? self->mTouch.mDamage->x16_ : 0;
    }
}

static void WolfShowView(Wolf* self) {
    fn_7F041A9C(&self->mMark, self->mControl.mRotation.y, 0x200, 8128.0f, 2);
}

static void WolfTouchFunc(Target* attack, Target* target, void* data) {
    if ((target->mHit & 1) && (attack->mFlags & 1) && ((attack->mKind & 0x40) || (attack->mKind & 0x80))) {
        WolfHit(attack, target, data);
    }
}

static WolfBox sWolfBoxes[kWolfTargets] = {
    {{86.0f, 110.0f, 96.0f, 12.0f}, {0.0f, 30.0f, 0.0f, 0.0f}},
    {{50.0f, 65.0f, 100.0f, 2.0f}, {50.0f, 100.0f, 0.0f, 0.0f}},
    {{45.0f, 110.0f, 50.0f, 4.0f}, {0.0f, -130.0f, 0.0f, 0.0f}},
    {{45.0f, 200.0f, 65.0f, 5.0f}, {0.0f, -160.0f, 25.0f, 0.0f}},
    {{45.0f, 110.0f, 50.0f, 8.0f}, {0.0f, -130.0f, 0.0f, 0.0f}},
    {{45.0f, 200.0f, 65.0f, 9.0f}, {0.0f, -160.0f, 25.0f, 0.0f}},
    {{70.0f, 220.0f, 100.0f, 13.0f}, {0.0f, -200.0f, 0.0f, 0.0f}},
    {{60.0f, 275.0f, 120.0f, 14.0f}, {0.0f, -215.0f, -20.0f, 0.0f}},
    {{70.0f, 220.0f, 100.0f, 17.0f}, {0.0f, -200.0f, 0.0f, 0.0f}},
    {{60.0f, 275.0f, 120.0f, 18.0f}, {0.0f, -215.0f, -20.0f, 0.0f}},
    {{150.0f, 260.0f, 100.0f, 1.0f}, {0.0f, 130.0f, 0.0f, 0.0f}}
};
static Vec4 sWolfTouchSize = {400.0f, 900.0f, 400.0f, 0.0f};
static Vec4 sWolfTouchOffset = {0.0f, 0.0f, 0.0f, 0.0f};

static s32 WolfInitTargets(Wolf* self, s32 map) {
    WolfPart* part;
    Target* touch;
    Target* target;
    WolfBox* box;
    s32 i;
    u16 life;

    life = self->mMaxLife * 5;
    box = sWolfBoxes;
    target = self->mTargets;
    part = self->mParts;
    touch = &self->mTouch;
    if (self->mScene == 2) {
        TargetInit(touch, 0x2050015, map, 2, &sWolfTouchSize, &sWolfTouchOffset);
    } else {
        TargetInit(touch, 0x2250215, map, 2, &sWolfTouchSize, &sWolfTouchOffset);
    }
    TargetSetDamage(touch, &self->mDamage, 1, life, life, 0, &lbl_7F493220);
    if (self->mScene != 2) {
        TargetSetFunc(touch, WolfTouchFunc, self);
    }
    TargetAdd(touch);
    TargetAddParts(touch, target, kWolfTargets, 0);
    for (i = 0; i < kWolfTargets; i++) {
        part->mMatrix = &self->mBody.mObject->mParts[(s32)box->mSize.w].mMatrix;
        part->mOwner = self;
        part->mBone = box->mSize.w;
        TargetInit(target, 0x2014011, map, 2, &box->mSize, &box->mOffset);
        TargetSetKind(target, 0);
        TargetSetDamage(target, &self->mDamage, 1, life, life, 0, &lbl_7F493220);
        if (self->mScene != 2) {
            TargetSetFunc(target, WolfHitFunc, part);
        }
        target++;
        box++;
        part++;
    }
    return 0;
}

static s32 WolfStart(Wolf* self, s32 name, s32 map) {
    s32 i;
    s32 count = gVBlankTotal % 256;

    for (i = 0; i < count; i++) {
        RandomUnsigned(4096);
    }
    self->x1224_[0] = 0;
    self->x1224_[1] = 0;
    self->x1224_[2] = 0;
    self->x1268_ = 0;
    self->xd98_ = 0;
    self->xd9c_ = 0;
    self->x135c_ = 0;
    self->mStays = 0;
    return WolfInit(self, name, map) < 0 ? -1 : 0;
}

static const Angles kWolfGearAngles1 = {0xF8E, 0xEAB, 0, 0};
static const Vec4 kWolfGearPlace1 = {-83.401f, 100.992f, 106.681f, 0.0f};
static const Angles kWolfGearAngles2 = {0x71C, 0xE6B, 0x800, 0};
static const Vec4 kWolfGearPlace2 = {-87.748f, 74.854f, -40.25f, 0.0f};
static const Angles kWolfGearAngles3 = {0x6E4, 0x18E, 0x800, 0};
static const Vec4 kWolfGearPlace3 = {85.437f, 75.189f, -42.307f, 0.0f};
static const GearMore kWolfGear[3] = {
    {0xA9B906, &kWolfGearAngles1, 0, &kWolfGearPlace1, 1},
    {0xA9B907, &kWolfGearAngles2, 0, &kWolfGearPlace2, 1},
    {0xA9B907, &kWolfGearAngles3, 0, &kWolfGearPlace3, 1}
};

static const Angles kParkaAngles1 = {0, 0x18E, 0, 0};
static const Vec4 kParkaPlace1 = {82.312f, 55.826f, 129.547f, 0.0f};
static const Vec4 kParkaFrom1 = {-4.732f, 48.117f, 129.724f, 0.0f};
static const Angles kParkaAngles2 = {0, 0xEAB, 0, 0};
static const Vec4 kParkaPlace2 = {-87.268f, 55.059f, 125.551f, 0.0f};
static const Vec4 kParkaFrom2 = {-35.154f, 112.559f, 112.534f, 0.0f};
static const Angles kParkaAngles3 = {0x800, 0x11C, 0x800, 0};
static const Vec4 kParkaPlace3 = {88.516f, 82.045f, -78.08f, 0.0f};
static const Vec4 kParkaFrom3 = {-35.154f, 112.559f, 112.534f, 0.0f};
static const Angles kParkaAngles4 = {0x800, 0xEE4, 0x800, 0};
static const Vec4 kParkaPlace4 = {-87.268f, 82.045f, -78.152f, 0.0f};
static const Vec4 kParkaFrom4 = {-35.154f, 112.559f, 112.534f, 0.0f};
static const GearFixed kWolfParkaGear[4] = {
    {0xB12CDD, 0, &kParkaAngles1, 0, &kParkaPlace1, 17, &kParkaFrom1},
    {0xB130DD, 0, &kParkaAngles2, 0, &kParkaPlace2, 13, &kParkaFrom2},
    {0xB130DD, 0, &kParkaAngles3, 0, &kParkaPlace3, 17, &kParkaFrom3},
    {0xB130DD, 0, &kParkaAngles4, 0, &kParkaPlace4, 13, &kParkaFrom4}
};

void* WolfGear(Body* body) {
    void* gear = NULL;

    if (ResourceGet(ResourceId(0xA9B906, 'k')) != NULL && ResourceGet(ResourceId(0xA9B907, 'k')) != NULL) {
        gear = fn_7F2F8060(body, 0, 0, NULL, 0, kWolfGear, 3);
    }
    return gear;
}

void* WolfParkaGear(Body* body) {
    void* gear = NULL;

    if (ResourceGet(ResourceId(0xB12CDD, 'k')) != NULL && ResourceGet(ResourceId(0xB130DD, 'k')) != NULL) {
        gear = fn_7F2F8060(body, 0, 0, kWolfParkaGear, 4, NULL, 0);
    }
    return gear;
}

static void WolfInitWear(Wolf* self) {
    if (self->mScene == 0) {
        self->mWear = WolfGear(&self->mBody);
    } else {
        self->mWear = WolfParkaGear(&self->mBody);
    }
}

Wolf* NewWolf(s32 name, s32 map) {
    Wolf* self = ActorNew(5, 0x2000, sizeof(Wolf), 0);

    if (self != NULL) {
        ActorSetFuncs(self, (ActorFunc)WolfUpdate, (ActorFunc)WolfEnd);
        self->mActor.mFlags |= 0x80;
        self->mActor.mSibling = NULL;
        self->mActor.mOwner = NULL;
        self->mActor.mChild = NULL;
        self->mActor.mMessage = ActorDefaultMessage;
        if (WolfStart(self, name, map) < 0) {
            ActorEnd(self);
            return NULL;
        }
        if (WolfInitTargets(self, map) < 0) {
            return NULL;
        }
        if (!self->mIsScene) {
            WolfMakeBar(self);
        }
    }
    return self;
}
