#include "Game/JailGuard.h"
#include "Engine/GameState.h"
#include "Engine/Script.h"
#include "Engine/Vector.h"
#include "Game/AimTarget.h"
#include "Game/Effects.h"
#include "Game/GameTask.h"
#include "Game/FigureTargets.h"
#include "Game/Ground.h"
#include "Game/StreamPlayer.h"
#include "Game/WallPush.h"
#include "Runtime/String.h"

/* The guard who watches Snake, first file: what he wants, who he is; what he does is in JailGuardActs.c. */


static void GuardThink1(JailGuard* self);
static void GuardThink2(JailGuard* self);
static void GuardWatches(JailGuard* self);
static void GuardWaits(JailGuard* self);
static void GuardLooks(JailGuard* self);
static void GuardAims(JailGuard* self);
static void GuardShoots(JailGuard* self);
static void GuardCalls(JailGuard* self);
static void GuardGoes(JailGuard* self);
static s32 GuardFindAim(Matrix* from, s32 yaw, s32* aimYaw, s32* aimPitch, s32 map, s32 range, s32 angle);
static s32 GuardAim(JailGuard* self, s32 astray);
static s32 RandomAround(s32 half);
static s32 RandomBelow(s32 count);
static void GuardTargetsOn(JailGuard* self);
static void GuardTouchOn(JailGuard* self);
static void GuardTargetsOff(JailGuard* self);
static void GuardUpdate(JailGuard* self);
static void GuardEnd(JailGuard* self);

void fn_7F0A8468(JailGuard* self) {
    self->mWalkYaw = -1;
    self->mCommand = 0;
    switch (self->xee8_) {
    case 0:
        GuardThink1(self);
        self->mThinkTime++;
        break;
    }
}

static void GuardThink1(JailGuard* self) {
    switch (self->xeec_) {
    case 0:
        GuardThink2(self);
        break;
    }
}

static void GuardThink2(JailGuard* self) {
    switch (self->mMode) {
    case 0:
        GuardWatches(self);
        break;
    case 1:
        GuardWaits(self);
        break;
    case 2:
        GuardLooks(self);
        break;
    case 3:
        GuardAims(self);
        break;
    case 4:
        GuardShoots(self);
        break;
    case 5:
        GuardCalls(self);
        break;
    case 6:
        GuardGoes(self);
        break;
    case 7:
        break;
    }
}

static void GuardWatches(JailGuard* self) {
    self->mCommand |= kGuardWatches;
    if (lbl_805594C0 == 2 || lbl_805594C0 == 3) {
        self->mYaw = self->mSpotYaw;
    } else {
        self->mYaw = self->mSnakeYaw;
    }
    if (lbl_805594C0 == 0 || lbl_805594C0 == 4) {
        self->mMode = 1;
        self->mModeTime = 0;
    } else {
        self->mModeTime++;
    }
}

static void GuardWaits(JailGuard* self) {
    if (lbl_805594C0 == 2) {
        self->mMode = 0;
        self->mModeTime = 0;
        return;
    }
    if (lbl_805594C0 == 6) {
        GuardAim(self, 2);
        self->mWait = 250;
        self->mMode = 4;
        self->mModeTime = 0;
        return;
    }
    if (self->mPhaseTime < 600) {
        if (GuardAim(self, 2)) {
            self->mCommand |= kGuardAims;
        } else {
            self->mCommand |= kGuardWatches;
        }
    }
    self->mModeTime++;
}

static void GuardLooks(JailGuard* self) {
    if (GuardAim(self, 8) && self->mPhaseTime % 128 == 0) {
        s32 wait = RandomBelow(8) + 28;

        if (lbl_805594C0 > 8) {
            if (lbl_805594C0 <= 10) {
                wait += 6;
            } else if (lbl_805594C0 <= 12) {
                wait += 12;
            }
        }
        self->mWait = wait;
        self->mMode = 3;
        self->mModeTime = 0;
        return;
    }
    self->mCommand |= kGuardAims;
    self->mModeTime++;
}

static void GuardAims(JailGuard* self) {
    self->mCommand |= kGuardAims;
    if (self->mModeTime > self->mWait) {
        self->mMode = 2;
        self->mModeTime = 0;
        return;
    }
    if (self->mModeTime % 6 == 0) {
        self->mSpread = 15;
        self->mCommand |= kGuardShoots;
    }
    self->mModeTime++;
}

static void GuardShoots(JailGuard* self) {
    self->mCommand |= kGuardAims;
    if ((fn_7F16F8E0(0, 0) > 5 && self->mModeTime > self->mWait) || self->mModeTime > 600) {
        self->mMode = 5;
        self->mModeTime = 0;
        return;
    }
    if (self->mModeTime % 20 == 0 && GuardAim(self, 8)) {
        AngleBetween(self->mYaw, self->mSnakeYaw);
    }
    if (self->mModeTime % 6 == 0) {
        self->mSpread = 100;
        self->mCommand |= kGuardShoots;
    }
    self->mModeTime++;
}

static void GuardCalls(JailGuard* self) {
    if (self->mModeTime < 8) {
        self->mCommand |= kGuardCalls;
    }
    if (lbl_805594C0 == 8) {
        self->mMode = 2;
    }
    GuardAim(self, 64);
    self->mModeTime++;
}

static void GuardGoes(JailGuard* self) {
    Vec4 to;
    s16 way[4];
    s16 here[4];
    s32 length;

    FloatsToShorts(&self->mControl.mPosition.x, here);
    ShortsSubtract(&self->mDoor.x, here, way);
    way[1] = 0;
    length = ShortsLength(way);
    ShortsToFloats(way, &to.x);
    self->mWalkYaw = VecYaw(&to);
    if (length < 500) {
        self->mMode = 7;
        self->mModeTime = 0;
    } else {
        self->mModeTime++;
    }
}

/* The nearest thing to aim at in that direction. The yaw stays -1 if there is none; the result is always 0. map isn't used. */
static s32 GuardFindAim(Matrix* from, s32 yaw, s32* aimYaw, s32* aimPitch, s32 map, s32 range, s32 angle) {
    Vec4 at;
    s16 here[4];
    s16 there[4];
    s16 way[4];
    s32 length;
    s32 best;
    s32 to;
    AimTarget* target;

    at.x = from->mRow[3].x;
    at.y = from->mRow[3].y;
    at.z = from->mRow[3].z;
    FloatsToShorts(&at.x, here);
    *aimYaw = -1;
    *aimPitch = 0;
    best = range + 100;
    for (target = AimTargetFirst(); target != NULL; target = target->mNext) {
        if (!(target->mFlags & 2) || (target->mFlags & 0x10) || (target->mFlags & 1)) {
            continue;
        }
        at.x = target->mMatrix->mRow[3].x;
        at.y = target->mMatrix->mRow[3].y;
        at.z = target->mMatrix->mRow[3].z;
        FloatsToShorts(&at.x, there);
        ShortsSubtract(there, here, way);
        length = ShortsLength(way);
        if (length < best) {
            ShortsToFloats(way, &at.x);
            to = VecYaw(&at);
            if (AngleBetween(yaw, to) < angle) {
                *aimYaw = to;
                best = length;
                *aimPitch = (YawOf(length, there[1] - here[1]) & 0xFFF) - 0x400;
            }
        }
    }
    return 0;
}

/* Aims at what is near the place he watches, 1: there is something. */
static s32 GuardAim(JailGuard* self, s32 astray) {
    s16 here[4];
    s16 spot[4] = {4000, 0, 500, 0};
    s32 yaw;
    Control* control = &self->mControl;

    FloatsToShorts(&control->mPosition.x, here);
    yaw = fn_7F0A94E8(here, spot);
    GuardFindAim(&self->mBody.mObject->mParts[12].mMatrix, yaw, &self->mAimYaw, &self->mAimPitch, control->mMapBit, 6000, 0x300);
    self->mSpotYaw = yaw;
    if (self->mAimYaw < 0) {
        self->mAimYaw = yaw + RandomAround(astray);
        return 0;
    }
    self->mAimYaw += RandomAround(astray);
    return 1;
}

/* Of a power of two: 0 or half, less half. */
static s32 RandomAround(s32 half) {
    return (half & rand()) - half;
}

static s32 RandomBelow(s32 count) {
    return (count - 1) & rand();
}

Control* fn_7F0A8C1C(void) {
    if (gJailGuard != NULL) {
        return &gJailGuard->mControl;
    }
    return NULL;
}

s32 fn_7F0A8C40(void) {
    s32 isDead = 0;

    if (gJailGuard != NULL && gJailGuard->mDamage.mLife <= 0) {
        isDead = 1;
    }
    return isDead;
}

s32 fn_7F0A8C6C(void) {
    s32 isWell = 0;

    if (gJailGuard->mDamage.mLife > 0 && gJailGuard->mHurtKind == 0) {
        isWell = 1;
    }
    return isWell;
}

f32 fn_7F0A8C9C(void) {
    f32 shade = 1.0f;

    if (gJailGuard != NULL) {
        if (gJailGuard->mShade >= 0.35f) {
            gJailGuard->mShade -= 0.01f;
        }
        shade = gJailGuard->mShade;
    }
    return shade;
}

static void GuardInitShake(JailGuard* self) {
    self->mShake = fn_7F2D2410(&self->mControl, &self->mBody);
    self->mShakeFlags = 0;
}

static void GuardShake(JailGuard* self) {
    void* shake;
    s32 flags = self->mShakeFlags;
    s32 strength;

    shake = self->mShake;

    if (flags & kGuardShakes1) {
        strength = 0;
    } else if (flags & kGuardShakes2) {
        strength = 1;
    } else if (flags & kGuardShakes3) {
        strength = 2;
    } else {
        strength = -1;
    }
    fn_7F2D2900(shake, strength);
    if (flags & kGuardShakesPart) {
        s32 part = fn_7F0B2170(self->mHitTarget);

        switch (part) {
        case 0:
        case 1:
        case 2:
        case 12:
            fn_7F2D2D64(self->mShake, -1);
            break;
        default:
            fn_7F2D2D64(self->mShake, part);
            break;
        }
    }
    fn_7F2D1DE0(shake);
}

/* His first frame: he and Snake are put where the scene begins. */
static void GuardBegin(JailGuard* self) {
    s16 here[4];
    s16 spot[4] = {4000, 0, 500, 0};

    self->mControl.mPosition = self->mGoal;
    gSnakeControl->mPosition.x = 8500.0f;
    gSnakeControl->mPosition.y = 0.0f;
    gSnakeControl->mPosition.z = 500.0f;
    FloatsToShorts(&gSnakeControl->mPosition.x, here);
    gSnakeControl->mTurn.y = fn_7F0A94E8(here, spot);
    ActorSetFuncs(self, (ActorFunc)GuardUpdate, (ActorFunc)GuardEnd);
    self->mBody.mObject->mFlags &= ~0x3000;
}

static void GuardHit(Target* attack, Target* target, void* data) {
    JailGuard* self = data;

    if ((target->mHit & 1) && (attack->mFlags & 1) && (attack->mSide & 2)) {
        if (!(attack->mKind & 0x80402)) {
            if (self->mShot != attack->mData) {
                TargetHurt(attack, target);
                self->mHitAt = attack->mPosition;
            } else {
                fn_7F0AAFD4(self);
            }
        }
        if (gPlayStopWait && target->mDamage->mLife <= 0) {
            target->mDamage->mLife = 1;
        }
    }
}

void fn_7F0A8FDC(JailGuard* self) {
    GuardTargetsOn(self);
    GuardTouchOn(self);
}

void fn_7F0A9010(JailGuard* self) {
    GuardTargetsOff(self);
    fn_7F0A91B4(self);
}

static void GuardTargetsOn(JailGuard* self) {
    Target* target;
    s32 i;

    for (i = 0; i < kFigureTargets; i++) {
        target = &self->mTargets[i];
        TargetClearFlagsCopy(target, kTargetOff);
        fn_7F0B1F08(target, 0x2000013);
    }
}

void fn_7F0A90A8(JailGuard* self) {
    Target* target;
    s32 i;

    for (i = 0; i < kFigureTargets; i++) {
        target = &self->mTargets[i];
        TargetClearFlagsCopy(target, 0x2000013 | kTargetOff);
        fn_7F0B1F08(target, 2);
    }
}

static void GuardTouchOn(JailGuard* self) {
    TargetClearFlagsCopy(&self->mTouch, kTargetOff);
    fn_7F0B1F08(&self->mTouch, 0x2000080);
}

static void GuardTargetsOff(JailGuard* self) {
    Target* target;
    s32 i;

    for (i = 0; i < kFigureTargets; i++) {
        target = &self->mTargets[i];
        TargetClearFlagsCopy(target, 0x2000013);
        fn_7F0B1F08(target, kTargetOff);
    }
}

void fn_7F0A91B4(JailGuard* self) {
    TargetClearFlagsCopy(&self->mTouch, 0x2000080);
    fn_7F0B1F08(&self->mTouch, kTargetOff);
}

static void GuardUpdate(JailGuard* self) {
    gJailGuard = self;
    fn_7F023170(&self->mControl);
    fn_7F0427FC(&self->mBody);
    GuardShake(self);
    self->mShakeFlags = 0;
    self->mHitTarget = 0;
    LightsAt(&self->mControl.mPosition, &self->mLighting, &self->mBody.mObject->mLights);
    self->mGun.mObject->mLights = self->mBody.mObject->mLights;
    fn_7F0A9A68(self);
    fn_7F0B1F28(self->mTargets, &self->mTouch, &self->mBody, &self->mControl);
    if (lbl_805594C0 >= 7) {
        self->mPhaseTime++;
    }
}

static void GuardEnd(JailGuard* self) {
    if (self->xf64_ != NULL) {
        ActorEnd(self->xf64_);
    }
    if (self->xf68_ != NULL) {
        ActorEnd(self->xf68_);
    }
    fn_7F023E10(&self->mControl);
    fn_7F042AAC(&self->mBody);
    fn_7F042AAC(&self->mGun);
    RadarRemove(&self->mMark);
    TargetEnd(&self->mTouch);
    fn_7F0B20E4(self->mTargets);
    gJailGuard = NULL;
    fn_7F2D23E8(self->mShake);
}

static void GuardInitTargets(JailGuard* self) {
    FigureTargetsSetup setup;
    Vec4 size = {450.0f, 800.0f, 400.0f, 0.0f};

    self->mWake = 100;
    self->mStamina = 100;
    setup.mData = self;
    setup.mDamage = &self->mDamage;
    setup.mFunc = GuardHit;
    setup.mTargets = self->mTargets;
    setup.mSize = &size;
    setup.mLife = 100;
    setup.mStamina = 100;
    setup.x20_ = (Vec4*)self->xe60_;
    setup.mControl = &self->mControl;
    setup.mBody = &self->mBody;
    setup.mSide = 3;
    setup.mTouch = &self->mTouch;
    setup.mTouchSide = 2;
    setup.mTouchFunc = fn_7F0B2200;
    self->mHitTarget = 0;
    self->mFallsNot = 0;
    self->mBleeds = 0;
    fn_7F0B1A5C(&setup, 1);
    self->mTouch.xbc_ = 0x45791;
}

static void GuardInitMark(JailGuard* self) {
    RadarAdd(&self->mMark, &self->mControl.mPosition, 11, self->mControl.mMapBit);
    fn_7F03C1DC(&self->mMark, 2000.0f, -1600.0f);
    fn_7F041A9C(&self->mMark, self->mControl.mRotation.y, 0x200, 8128.0f, 0);
}

static void GuardInitSounds(JailGuard* self) {
    self->mVoice = 0;
    self->mLastWords[0] = 0x177E;
    self->mLastWord = 0;
    self->mCries[0] = 0x722;
    self->mCries[1] = 0x723;
}

s32 fn_7F0A94E8(const s16* from, const s16* to) {
    Vec4 v;
    s16 way[4];

    ShortsSubtract(to, from, way);
    way[1] = 0;
    ShortsToFloats(way, &v.x);
    return VecYaw(&v);
}

static s32 GuardInitParts(JailGuard* self, s32 name, s32 map) {
    Body* body = &self->mBody;
    Control* control = &self->mControl;
    Body* gun = &self->mGun;
    s32 level, i;

    if (fn_7F022FB4(control, name, map, 0) < 0) {
        return -1;
    }
    control->x38_[0] = 750.0f;
    fn_7F023F7C(control, 1024, 450, 500);
    control->mFlags |= 4;
    fn_7F0688B0(control, 4);
    fn_7F023FC0(control, 0x20, 0);
    fn_7F023FDC(control);
    fn_7F023FCC(control);
    fn_7F023FEC(control);
    fn_7F04272C(body, 0x1030A2, 0x1000122);
    fn_7F042C2C(body, 2, 0xAB63A, 0x20000);
    fn_7F042B6C(body, &control->mStep);
    fn_7F042B20(body, &self->mLighting);
    fn_7F042C94(body, 0, 0, 0, 0xFFFFF, 0);
    fn_7F023E5C(control, body);
    fn_7F04272C(gun, 0x6174AD, 0x12);
    fn_7F042B20(gun, &self->mLighting);
    fn_7F042B74(gun, body, 6);
    ObjectAttach(body->mObject, gun->mObject);
    memset(&self->mTurn, 0, sizeof(Angles));
    self->mAimYaw = 0;
    self->mSpotYaw = 0;
    self->mGoalYaw = 0;
    self->mGoalDistance = 0;
    self->xea0_ = 0;
    ActorLink(self, self->mMarks = fn_7F22DD68(&body->mObject->mParts[12], self->mTargets, control));
    self->mScars = fn_7F2D8CF0(body->mObject, 0x1030A2);
    self->mBody.mObject->mFlags |= 0x3000;
    if (ScriptFind('n') != NULL) {
        self->mControl.mName = ScriptNextNumber();
    }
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
        default:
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
            ActorLink(self, fn_7F17D79C(body, &self->mTag.mIsShown));
            ActorLink(self, fn_7F2136D0(body, 0x938048, &lbl_7F493220, &self->mTag.mIsShown));
        }
    } else {
        self->mTag.mNumber = -1;
        self->mTag.mPocket.mMost = 0;
        self->mTag.mPocket.mCount = 0;
    }
    return 0;
}

static s32 GuardInit(JailGuard* self, s32 name, s32 map) {
    if (GuardInitParts(self, name, map) < 0) {
        return -1;
    }
    GuardInitMark(self);
    GuardInitTargets(self);
    GuardInitSounds(self);
    GuardInitShake(self);
    self->mAct = NULL;
    self->mControl.mPosition.x = self->mControl.mPosition.y = self->mControl.mPosition.z = 30000.0f;
    self->mPhaseTime = 0;
    self->mShade = 1.0f;
    self->mHurtKind = 0;
    self->mDoor.x = 5000;
    self->mDoor.y = 0;
    self->mDoor.z = 500;
    self->mGoal.x = 9500.0f;
    self->mGoal.y = 0.0f;
    self->mGoal.z = -1000.0f;
    self->mShot = NULL;
    self->mStartMap = gCurrentMap;
    self->mStart = fn_7F1025F8(self->mControl.mMap, &self->mControl.mPosition, -1);
    self->mGoalBefore = self->mNext = self->mStart;
    self->mNextPoint = self->xfa8_;
    gJailGuard = self;
    return 0;
}

void* NewJailGuard(s32 name) {
    JailGuard* self = ActorNew(6, 0x2000, sizeof(JailGuard), 0);

    if (self != NULL) {
        ActorSetFuncs(self, (ActorFunc)GuardBegin, (ActorFunc)GuardEnd);
        self->mActor.mFlags |= 0x80;
        self->mActor.mSibling = NULL;
        self->mActor.mOwner = NULL;
        self->mActor.mChild = NULL;
        self->mActor.mMessage = ActorDefaultMessage;
        if (GuardInit(self, name, 0) < 0) {
            ActorEnd(self);
            return NULL;
        }
    }
    return self;
}
