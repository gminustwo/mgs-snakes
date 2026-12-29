#include "Game/Guard.h"

#include "Engine/Actor.h"
#include "Engine/Ease.h"
#include "Engine/Memory.h"
#include "Engine/Transform.h"
#include "Engine/Vector.h"
#include "Game/Effects.h"
#include "Game/FigureTargets.h"
#include "Game/GameTask.h"
#include "Game/Ground.h"
#include "Game/GuardTools.h"
#include "Game/Map.h"
#include "Game/MerylAlly.h"
#include "Game/MotionSounds.h"
#include "Game/SoundPlace.h"
#include "Game/VibrationControl.h"
#include "Game/Walls.h"
#include "Game/Watcher.h"
#include "Sdk/MTX.h"

/* What all guards made of GuardActs and GuardWork (Game/Guard.h) do with their bodies: lie, die, are held, choked, thrown and hit; how
 * motions for hurt arms and legs are put together. Game/GuardHurt.c is the rest of the same file. What the motions show is mostly
 * unknown, so many of them stay numbers. */

/* Motions; the names are guesses from where they are used. An arm or a leg that is hurt has its own, on a layer above the others. */
enum {
    kMotionWalksSlowly = 0x12,
    kMotionLies = 0x74,
    kMotionBrokeFree = 0x75,
    kMotionIsKilled = 0x76,
    kMotionIsHeld = 0x77,
    kMotionGotFree = 0x78,
    kMotionSinks = 0x79,
    kMotionStruggles = 0x7A,
    kMotionIsChoked = 0x7B,
    kMotionIsDragged = 0x7C,
    kMotionIsThrown = 0x7F,
    kMotionLiesOnSomething = 0x82,
    kMotionGetsUp1 = 0x84,
    kMotionGetsUp1Long = 0x85,
    kMotionGetsUp0 = 0x86,
    kMotionGetsUp0Long = 0x87,
    kMotionFalls1 = 0x8D,
    kMotionFalls2 = 0x8E,
    kMotionSneezes = 0x94,
    kMotionArm2 = 0xB3,
    kMotionArm2Runs = 0xB4,
    kMotionArm2Walks = 0xB5,
    kMotionArms = 0xB6,
    kMotionArmsRuns = 0xB7,
    kMotionArmsWalks = 0xB8,
    kMotionLeg2 = 0xB9,
    kMotionLeg2Runs = 0xBA,
    kMotionLeg2Walks = 0xBB,
    kMotionLegs = 0xBC,
    kMotionLegsDies = 0xBE,
    kMotionArm1 = 0xC6,
    kMotionArm1Runs = 0xC7,
    kMotionArm1Walks = 0xC8,
    kMotionLeg1 = 0xC9,
    kMotionLeg1Runs = 0xCA,
    kMotionLeg1Walks = 0xCB,
    kMotionArm2Aims = 0xCC,
    kMotionArm1Aims = 0xCD,
    kMotionArmsAims = 0xCE,
    kMotionLiesOnBack = 0xD4
};

enum {                              /* bones, for a motion's layer */
    kAllBones = 0xFFFFFF,
    kUpperBones = 0x1FFE,
    kArm1Bones = 0x78,
    kArm2Bones = 0x780,
    kArmsBones = 0x7F8,
    kLeg1Bones = 0x1E000,
    kLeg2Bones = 0x1E0000
};

enum {                              /* GuardActs.xf0c_ */
    kHurtArm1 = 1,
    kHurtArm2 = 2,
    kHurtArms = 3,
    kHurtLeg1 = 4,
    kHurtLeg2 = 8,
    kHurtLegs = 12
};

enum { kLastLayer = 2 };

#define MOTION_ENDED(acts) ((acts)->mBody->mMotion->mLayers->mFlags & 4)

/* who holds him: the first word of his TargetTouch is his Control */
#define HOLDER(acts) ((Control*)(acts)->mTouch.mOther->x0_)

extern s32 lbl_80571110;                    /* how long guards sleep (a guess), */
extern s32 lbl_8057110C;                    /* and lie stunned */


static void fn_7F0EACE4(GuardActs* acts, s32 layer, s32 number, s32 r6, u64 bones, s32 frames, s32 file);

static Vec4 sHeldAt = {34.0f, 65.0f, 223.0f, 0.0f};         /* seen from who holds him */
static Vec4 sBehind = {0.0f, 0.0f, 1000.0f, 0.0f};

static s32 fn_7F0E98D4(GuardActs* acts) {
    return 0;
}

void fn_7F0E98DC(GuardHits* hits, s16 life, s16 faint, s16 wake) {
    s32 i;

    hits->mLifeFull = life;
    hits->mLife = life;
    hits->mFaintFull = faint;
    hits->mFaint = faint;
    hits->xefe_ = wake;
    hits->xf06_ = wake;
    hits->mWakeFull = wake >> 1;
    hits->mWake = wake >> 1;
    hits->xf0a_ = 0;
    hits->xf0c_ = 0;
    hits->xf0e_ = 0;
    hits->mSleepTime = 0;
    hits->xf0c_ = 0;
    hits->xf12_[0] = 0;
    hits->xf12_[1] = 0;
    hits->xf12_[2] = 0;
    hits->xf12_[3] = 0;
    hits->xf12_[4] = 0;
    hits->xf12_[5] = 0;
    hits->xf12_[6] = 0;
    hits->xf12_[7] = 0;
    for (i = 0; i < 4; i++) {
        hits->xf1a_[i] = 0;
        hits->xf1e_[i] = 0;
    }
}

void fn_7F0E9960(GuardHits* hits, Control* control) {
    Matrix matrix;
    Angles angles;
    GXColor color = {0x10, 0x18, 0x20, 0x80};

    fn_7F174234(&hits->mHitTarget->mDamage->x00_, &angles);
    TransformMake(&hits->mHitTarget->x80_, &angles);
    TransformGet2(&matrix);
    SoundPlayAt(0x27, &control->mPosition, 0);
    fn_7F1DB83C(&hits->mHitTarget->x80_, hits->mHitTarget->mDamage, color, 100.0f);
}

s32 fn_7F0E99F4(Target* targets, s32 count) {
    s32 i;

    for (i = 0; i < count; i++) {
        if (targets->mHit & 1) {
            return i;
        }
        targets->mKind = 0;
        targets++;
    }
    return -1;
}

void fn_7F0E9A50(GuardActs* acts, Control* control, Body* body) {
    acts->mControl = control;
    acts->mBody = body;
    acts->mWantedYaw = -1;
    acts->xf42_ = 0;
    acts->mNumbers[0] = 0;
    acts->mNumbers[1] = 0;
    acts->mNumbers[2] = 0;
    acts->xf44_ = 0;
    acts->mFlags = 0;
    acts->mTouchFlags = 0;
    acts->xf74_ = 0;
    acts->mTime = 0;
    acts->mHeldTime = 0;
    acts->mJerk = 0;
    acts->xf46_ = 0;
    acts->mLies = 0;
    acts->mCheck = fn_7F0E98D4;
    acts->mObey = fn_7F0E98D4;
    acts->mOrders = 0;
    acts->xfd0_ = 0;
    acts->xfd4_ = 0;
    acts->xfda_ = 0;
    acts->xfe8_ = 0;
    acts->x10e0_ = 0;
    acts->x10e8_ = 0;
    acts->x10f0_ = 0;
    acts->mMotionList = NULL;
    acts->mFunc = NULL;
    acts->mAimTurn = gNoAngles;
    acts->mSlow = 0.0f;
    acts->mStepYaw = -1;
    acts->x1124_ = -1;
    acts->x1128_ = -1;
}

void fn_7F0E9B10(GuardActs* acts, u64 flags) {
    acts->mFlags |= flags;
}

void fn_7F0E9B2C(GuardActs* acts, s32 flags) {
    acts->mTouchFlags |= flags;
}

void GuardSetFunc(GuardActs* acts, GuardFunc func) {
    acts->mFunc = func;
    acts->mTime = 0;
}

void GuardSetFuncStop(GuardActs* acts, GuardFunc func) {
    acts->mFunc = func;
    acts->mTime = 0;
    acts->mControl->mTurn.z = 0;
    acts->mControl->mTurn.x = 0;
}

void fn_7F0E9B6C(GuardActs* acts, s32 r4, s32* motions) {
    acts->mMotionList = motions;
}

void fn_7F0E9B74(GuardActs* acts) {
    Target* target;
    s32 i;

    target = acts->mTargets2;
    for (i = 0; i < 3; i++) {
        target->mHit = 0;
        target->mKind = 0;
        target++;
    }
    target = acts->mTargets3;
    for (i = 0; i < 8; i++) {
        target->mHit = 0;
        target->mKind = 0;
        target++;
    }
    acts->mTargets4[0].mHit = 0;
    acts->mTargets4[0].mKind = 0;
    acts->mTarget.mHit = 0;
    acts->mTarget.mKind = 0;
    acts->mTouchBox.mHit = 0;
}

void fn_7F0E9BF4(GuardActs* acts) {
    acts->mTouch.xc_ &= 0x100000;
}

void fn_7F0E9C04(GuardActs* acts) {
    if (acts->mTouch.mOther != NULL) {
        acts->mTouch.mOther->xc_ |= kHeldEnds;
        acts->mTouch.mOther = NULL;
    }
    fn_7F0E9BF4(acts);
}

void fn_7F0E9C44(GuardActs* acts) {
    fn_7F0E9B74(acts);
    fn_7F0E9CAC(acts);
}

void fn_7F0E9C78(GuardActs* acts) {
    fn_7F0E9B74(acts);
    fn_7F0E9C04(acts);
}

void fn_7F0E9CAC(GuardActs* acts) {
    if (acts->mTouch.mOther != NULL) {
        acts->mTouch.mOther->xc_ |= kHeldEnds;
        acts->mTouch.mOther = NULL;
    }
    acts->mTouch.xc_ = 0;
}

/* 1: a meter further that way it goes down by three meters or more, and nothing is between. */
static s32 fn_7F0E9CD8(GuardActs* acts, s32 yaw) {
    Vec4 to;
    Vec4 from;
    f32 heights[2];
    Control* control = acts->mControl;
    s32 found;

    to.x = 1000.0f * fn_7F174330(yaw) + control->mPosition.x;
    to.y = 500.0f + control->mGround;
    to.z = 1000.0f * fn_7F17438C(yaw) + control->mPosition.z;
    if (fn_7F1081A8(control->mMap, &to, 650, control->xc0_, control->x9c_, 600) > 1) {
        return 0;
    }
    to.y = 1500.0f + control->mGround;
    found = fn_7F106A30(acts->mControl->mMap, &to, acts->mControl->xc0_, control->xb4_);
    if (found) {
        fn_7F106FC0(heights);
        if (!(found & 1)) {
            heights[0] = 0.0f;
        }
    } else {
        return 0;
    }
    if (to.y - heights[0] < 4500.0f) {
        return 0;
    }
    from.x = control->mPosition.x;
    from.y = to.y;
    from.z = control->mPosition.z;
    return !fn_7F10B744(control->mMap, &to, &from, control->xc0_, control->x9c_, control->xb4_);
}

/* The way a wall is, seen from where he looks: 1: behind him, 0: in front, -1: beside him. */
#define WALL_SIDE(side, yaw, control)                       \
    away = AngleBetween(yaw, (control)->mTurn.y);           \
    side = -1;                                              \
    if (away > 0x600) {                                     \
        side = 1;                                           \
    }                                                       \
    if (away < 0x200) {                                     \
        side = 0;                                           \
    }

/* He stands on a slope that ends two meters further down it. */
s32 fn_7F0E9E38(GuardActs* acts) {
    Vec4 way;
    Vec4 to;
    Vec4 from;
    f32 height;
    f32 y;
    Control* control = acts->mControl;
    s32 yaw;
    s32 side;
    s32 away;

    if (control->mFloor == NULL) {
        return 0;
    }
    way.x = control->mFloor->mNormalX;
    way.z = control->mFloor->mNormalZ;
    way.y = 0.0f;
    yaw = fn_7F174188(&way);
    WALL_SIDE(side, yaw, control);
    if (side < 0) {
        return 0;
    }
    to.x = 2000.0f * fn_7F174330(yaw) + control->mPosition.x;
    to.y = control->mGround;
    to.z = 2000.0f * fn_7F17438C(yaw) + control->mPosition.z;
    fn_7F1070C0(&height, &to, control->mFloor);
    y = control->mGround - height;
    if (y < 1000.0f) {
        return 0;
    }
    y = 1500.0f + height;
    to.y = y;
    from.x = control->mPosition.x;
    from.y = 1500.0f + control->mGround;
    from.z = control->mPosition.z;
    if (fn_7F10B744(control->mMap, &to, &from, control->xc0_, control->x9c_, control->xb4_)) {
        return 0;
    }
    if (side == 1) {
        acts->mControl->mTurn.y = (yaw + 0x800) & 0xFFF;
        acts->mLies = 0;
    } else {
        acts->mControl->mTurn.y = yaw;
        acts->mLies = 1;
    }
    return 1;
}

/* He goes to where he is held. */
static void fn_7F0E9FE0(GuardActs* acts) {
    Vec4 way;
    Vec4 to;
    Vec4 place;
    Control* holder;
    f32 length;

    acts->mBody->mFlags |= 1;
    holder = HOLDER(acts);
    place = holder->mPosition;
    TransformMake(&place, &holder->mRotation);
    TransformPoints(&sHeldAt, &to, 1);
    place.y = holder->x38_[1] + holder->x38_[0];
    if (fn_7F10B744(acts->mControl->mMap, &place, &to, 15, 32, 32)) {
        fn_7F10B7A4(&way);
        length = VecLength(&way) - 8.0f;
        if (length <= 0.0f) {
            length = 0.0f;
        }
        VecSetLength(&way, &way, 1.0f, length);
        PSVEC4Add(&place, &way, &to);
    }
    acts->mControl->mTurn.y = HOLDER(acts)->mRotation.y;
    acts->mControl->mStep.x += to.x - acts->mControl->mPosition.x;
    acts->mControl->mPosition.y = EaseFIn(acts->mControl->mPosition.y, to.y, 0);
    acts->mControl->mStep.z += to.z - acts->mControl->mPosition.z;
    TargetSetPlace(&acts->mTarget, &acts->mControl->mPosition, gCurrentMap);
}

/* 1: something ended his being held, or he is choked. */
static s32 fn_7F0EA170(GuardActs* acts) {
    Target* target = &acts->mTarget;

    if (acts->mTouch.xc_ & kHeldThrown) {
        acts->mTouch.mOther->xc_ |= kHeldEnds;
        acts->mTouch.mOther = NULL;
        fn_7F0E9BF4(acts);
        GuardSetFunc(acts, fn_7F0EC930);
        acts->mControl->mStep.y = 0.0f;
        return 1;
    }
    if (target->mHit & 1) {
        acts->mHitKind = target->mKind;
        acts->mHitTarget = target;
        target->mHit = 0;
        target->mKind = 0;
        fn_7F0E9B10(acts, 0x800);
        if (acts->xf1a_[1] > 0) {
            acts->xf1a_[1]--;
            fn_7F0E9960(&acts->mHits, acts->mControl);
            acts->mFlags |= 0x8000000000LL;
            acts->mJerk = 6;
        } else {
            acts->xf12_[3]++;
            acts->mLife -= 1000;
            if (acts->mLife <= 0) {
                acts->mTouch.mOther->xc_ |= kHeldEnds;
                acts->mTouch.mOther = NULL;
                fn_7F0E9BF4(acts);
                GuardSetFunc(acts, fn_7F0ECAC4);
                acts->mControl->mStep.y = 0.0f;
                return 1;
            }
            acts->mFlags |= 0x8000000000LL;
            acts->mJerk = 6;
        }
    }
    if (acts->mTouch.xc_ & 0x1000) {
        acts->mTouch.xc_ &= ~0x1000;
        GuardSetFunc(acts, fn_7F0EC6A0);
        return 1;
    }
    if (acts->mTouch.xc_ & kHeldEnds) {
        acts->mTouch.mOther->xc_ |= kHeldEnds;
        acts->mTouch.mOther = NULL;
        fn_7F0E9BF4(acts);
        fn_7F0E9B10(acts, 0x800);
        if (acts->mFaint <= 0 || acts->mWake < 0 || acts->xf06_ <= 0) {
            GuardSetFunc(acts, fn_7F0ECAC4);
        } else {
            GuardSetFunc(acts, fn_7F0ECC14);
        }
        acts->mControl->mStep.y = 0.0f;
        return 1;
    }
    return 0;
}

void fn_7F0EA3D0(GuardActs* acts) {
    acts->mControl->mTurn.x = fn_7F12A86C(acts->mControl, 1000.0f);
}

void fn_7F0EA410(GuardActs* acts) {
    acts->mControl->mTurn.x = 0;
}

/* how high his head is above the ground */
static s32 fn_7F0EA420(GuardActs* acts) {
    Vec4 at;

    MatrixReadPlace(&acts->mBody->mObject->mParts[12].mMatrix, &at);
    return at.y - acts->mControl->mGround;
}

s32 fn_7F0EA478(GuardActs* acts) {
    Control* control = acts->mControl;
    ControlWall* wall;
    s32 yaw;
    s32 side;
    s32 away;
    f32 top;

    if (control->mWallCount <= 0) {
        return 0;
    }
    wall = control->mWalls;
    top = wall->y0 + wall->mNormalX;
    if (top - control->mGround > 1010.0f) {
        return 0;
    }
    if (AbsF(top - wall->y1 - wall->mNormalZ) > 100.0f) {
        return 0;
    }
    if (fn_7F0EA420(acts) < 1000) {
        return 0;
    }
    yaw = VecYaw(&control->mToWalls[0]);
    WALL_SIDE(side, yaw, control);
    if (side < 0) {
        return 0;
    }
    if (!fn_7F0E9CD8(acts, (s16)yaw)) {
        return 0;
    }
    switch (side) {
    case 0:
        control->mTurn.y = yaw;
        acts->mLies = 1;
        break;
    case 1:
        control->mTurn.y = (yaw + 0x800) & 0xFFF;
        acts->mLies = 0;
        break;
    }
    return 1;
}

s32 fn_7F0EA5CC(GuardActs* acts) {
    Control* control = acts->mControl;
    s32 yaw;

    if (control->mWallCount > 0) {
        yaw = VecYaw(&control->mToWalls[0]);
        if (AngleBetween(yaw, control->mTurn.y) > 0x600) {
            acts->mControl->mTurn.y = yaw + 0x800;
            return 1;
        }
    }
    return 0;
}

s32 fn_7F0EA63C(GuardActs* acts) {
    Control* control = acts->mControl;
    Vec4 ways[2];
    Vec4 at;
    ControlWall walls[2];
    s32 away;
    s32 kinds[2];
    s32 yaw;
    s32 side;

    at.x = control->mPosition.x;
    at.y = 500.0f + control->mGround;
    at.z = control->mPosition.z;
    if (fn_7F1081A8(control->mMap, &at, 650, 0x204, 0, 600) <= 0) {
        return 0;
    }
    fn_7F108634(walls, kinds);
    fn_7F1086D8(ways);
    if (!(kinds[0] & 0x80000)) {
        return 0;
    }
    if (fn_7F0EA420(acts) < 1000) {
        return 0;
    }
    yaw = VecYaw(&ways[0]);
    WALL_SIDE(side, yaw, control);
    if (side < 0) {
        return 0;
    }
    if (!fn_7F0E9CD8(acts, (s16)yaw)) {
        return 0;
    }
    switch (side) {
    case 0:
        acts->mControl->mTurn.y = yaw;
        acts->mLies = 1;
        break;
    case 1:
        acts->mControl->mTurn.y = (yaw + 0x800) & 0xFFF;
        acts->mLies = 0;
        break;
    }
    return 1;
}

s32 fn_7F0EA7A0(GuardActs* acts) {
    if (acts->mControl->mStep.y < -10000.0f) {
        if (acts->mLife > 0) {
            acts->mHitKind = 0x1000000000000000LL;
        }
        return 1;
    }
    if (acts->mControl->mFloor == NULL) {
        return 0;
    }
    if (acts->mControl->mPosition.y - acts->mControl->mGround > 5000.0f) {
        if (acts->mLife > 0) {
            acts->mHitKind = 0x1000000000000000LL;
        }
        return 1;
    }
    return 0;
}

void fn_7F0EA838(GuardActs* acts) {
    if (acts->mSlow != 0.0f) {
        acts->mControl->mStep.x *= acts->mSlow;
        acts->mControl->mStep.z *= acts->mSlow;
    }
    if (acts->mStepYaw >= 0) {
        Vec4 way;
        f32 length;

        way.x = acts->mControl->mStep.x;
        way.y = 0.0f;
        way.z = acts->mControl->mStep.z;
        length = VecLength(&way);
        acts->mControl->mStep.x = length * fn_7F174330(acts->mStepYaw);
        acts->mControl->mStep.z = length * fn_7F17438C(acts->mStepYaw);
    }
    acts->mSlow = 0.0f;
    acts->mStepYaw = -1;
}

void fn_7F0EA920(GuardActs* acts, s32 r4) {
    ActorLink(acts->mActor, fn_7F1E50F0(&acts->mBody->mObject->mParts[acts->mHitPart].mMatrix, &acts->mHitTarget->mPosition,
                                        &acts->mHitTarget->mDamage->x00_, r4, 0));
}

void fn_7F0EA984(GuardActs* acts, s32 part, Vec4* way) {
    Vec4 at;
    Vec4 direction;
    Body* body = acts->mBody;

    FindNearestVertex(&at, &direction, body->mObject, part, way);
    fn_7F1E44B4(&body->mObject->mParts[part].mMatrix, &at, &direction);
}

/* blood below three parts, as fn_7F0DCF70 (Game/FigureHelpers.c) */
static void fn_7F0EA9E4(GuardActs* acts) {
    Vec4 at;

    MatrixReadPlace(&acts->mBody->mObject->mParts[0].mMatrix, &at);
    fn_7F1E1F58(&at, 3000, 0, 500.0f, acts->mControl->mMapBit);
    MatrixReadPlace(&acts->mBody->mObject->mParts[2].mMatrix, &at);
    fn_7F1E1F58(&at, 3000, 0, 500.0f, acts->mControl->mMapBit);
    MatrixReadPlace(&acts->mBody->mObject->mParts[11].mMatrix, &at);
    fn_7F1E1F58(&at, 3000, 0, 500.0f, acts->mControl->mMapBit);
}

void fn_7F0EAAB4(GuardActs* acts) {
    Vec4 way;
    Angles angles;

    PSVEC4Subtract(&acts->mHitTarget->mPosition, &acts->mHitFrom, &way);
    fn_7F174234(&way, &angles);
    TransformMake(&acts->mHitTarget->mPosition, &angles);
    TransformPoints(&sBehind, &way, 1);
    fn_7F2D8350(acts->mScars, 2, &way, 1000.0f);
}

static void fn_7F0EAB38(GuardActs* acts) {
    fn_7F2F6FA4(4, acts->mBody, 0, 180, 16);
    acts->xf12_[4] = 0;
    acts->xf12_[5] = 0;
    acts->xf12_[6] = 0;
    acts->xf12_[7] = 0;
    acts->mWake = acts->mWakeFull;
}

void GuardActsRun(GuardActs* acts) {
    s32 time;

    acts->xf44_ = 0;
    acts->mFlagsBefore = acts->mFlags;
    acts->mFlags = 0;
    acts->mTouchFlags = 0;
    time = acts->mTime++;
    if (acts->mFunc != NULL) {
        acts->mFunc(acts, time);
        if (acts->x1128_ >= 0) {
            acts->x1128_--;
        }
    }
}

s32 fn_7F0EAC14(GuardActs* acts) {
    return acts->xf0c_ & kHurtArm1 ? 0x94 : 0x5E;
}

s32 fn_7F0EAC2C(GuardActs* acts) {
    return 1;
}

s32 fn_7F0EAC34(GuardActs* acts) {
    return 2;
}

void fn_7F0EAC3C(GuardActs* acts, s32 layer, s32 number, s32 r6, u64 bones, s32 frames) {
    fn_7F0EACE4(acts, layer, number, r6, bones, frames, acts->mFiles->mMotions);
}

void fn_7F0EAC64(GuardActs* acts, s32 layer, s32 number, s32 r6, u64 bones, s32 frames) {
    acts->mNumbers[layer] = -1;
    fn_7F0EACE4(acts, layer, number, r6, bones, frames, acts->mFiles->mMotions);
    for (layer++; layer <= kLastLayer; layer++) {
        fn_7F110AA0(acts->mBody->mMotion, layer);
        acts->mNumbers[layer] = -1;
    }
}

/* number: a place in mMotionList; 0x40000000, 0x80000000: with motions swapped left and right (kMotionMirrorLow and High) */
static void fn_7F0EACE4(GuardActs* acts, s32 layer, s32 number, s32 r6, u64 bones, s32 frames, s32 file) {
    s32 index;

    if (acts->mMotionFiles[layer] != file) {
        acts->mMotionFiles[layer] = file;
        acts->mBody->mMotion->mFile = MotionFileGet(file);
        fn_7F10E25C(acts->mBody->mMotion->mSounds);
        acts->mBody->mMotion->mSounds = fn_7F10E19C(acts->mBody->mMotion->mLayerCount, file, 0);
        acts->mNumbers[layer] = -1;
    }
    index = number & 0x3FFFFFFF;
    if (acts->mNumbers[layer] != index) {
        acts->mNumbers[layer] = number;
        fn_7F042C94(acts->mBody, layer, acts->mMotionList[index], r6, bones, frames);
        if (layer == 0) {
            acts->mBody->mMotion->mFlags &= ~(kMotionMirrorLow | kMotionMirrorHigh);
        }
        if (number & 0x40000000) {
            acts->mBody->mMotion->mFlags |= kMotionMirrorLow;
        }
        if (number & 0x80000000) {
            acts->mBody->mMotion->mFlags |= kMotionMirrorHigh;
        }
        fn_7F110BF4(acts->mBody->mMotion, 5.0f);
    }
}

static void fn_7F0EAE40(GuardActs* acts, s32 layer, s32 number, s32 r6, u64 bones, s32 frames, s32 file) {
    acts->mNumbers[layer] = -1;
    fn_7F0EACE4(acts, layer, number, r6, bones, frames, file);
}

/* Six ways to begin a motion for somebody with hurt limbs. 1: he stands, */
static void fn_7F0EAE70(GuardActs* acts, s32 layer, s32 number, s32 r6, u64 bones, s32 frames, s32 file) {
    s32 hurt;
    s32 mask;
    s32 motion;
    s32 next;

    next = 0;
    motion = 0;
    mask = kAllBones;
    hurt = acts->xf0c_ & kHurtLegs;
    if (hurt) {
        switch (hurt) {
        case kHurtLeg1:
            motion = kMotionLeg1;
            break;
        case kHurtLeg2:
            motion = kMotionLeg2;
            break;
        case kHurtLegs:
            motion = kMotionLegs;
            break;
        }
        fn_7F0EACE4(acts, 0, motion, 0, kAllBones, frames, file);
        mask = kUpperBones;
        next = 1;
    }
    hurt = acts->xf0c_ & kHurtArms;
    if (hurt) {
        switch (hurt) {
        case kHurtArm1:
            motion = kMotionArm1;
            break;
        case kHurtArm2:
            motion = kMotionArm2;
            break;
        case kHurtArms:
            motion = kMotionArms;
            break;
        }
        fn_7F0EACE4(acts, next, motion, 0, mask, frames, file);
        next++;
    }
    if (next == 0) {
        fn_7F0EACE4(acts, 0, number, 0, bones, frames, file);
        next++;
    }
    for (; next <= kLastLayer; next++) {
        fn_7F110AA0(acts->mBody->mMotion, next);
    }
}

/* 2: walks or runs, */
static void fn_7F0EAFE8(GuardActs* acts, s32 layer, s32 number, s32 r6, u64 bones, s32 frames, s32 file) {
    s32 hurt;
    s32 mask;
    s32 motion;
    s32 next;

    next = 0;
    motion = 0;
    mask = kAllBones;
    hurt = acts->xf0c_ & kHurtLegs;
    if (hurt) {
        switch (hurt) {
        case kHurtLeg1:
            motion = acts->xf46_ < 7 ? kMotionLeg1Walks : kMotionLeg1Runs;
            break;
        case kHurtLeg2:
            motion = acts->xf46_ < 7 ? kMotionLeg2Walks : kMotionLeg2Runs;
            break;
        case kHurtLegs:
            motion = kMotionLegs;
            break;
        }
        fn_7F0EACE4(acts, 0, motion, 0, kAllBones, frames, file);
        mask = kUpperBones;
        next = 1;
    }
    hurt = acts->xf0c_ & kHurtArms;
    if (hurt) {
        switch (hurt) {
        case kHurtArm1:
            motion = acts->xf46_ < 7 ? kMotionArm1Walks : kMotionArm1Runs;
            break;
        case kHurtArm2:
            motion = acts->xf46_ < 7 ? kMotionArm2Walks : kMotionArm2Runs;
            break;
        case kHurtArms:
            motion = acts->xf46_ < 7 ? kMotionArmsWalks : kMotionArmsRuns;
            break;
        }
        fn_7F0EACE4(acts, next, motion, 0, mask, frames, file);
        next++;
    }
    if (next == 0) {
        fn_7F0EACE4(acts, 0, number, 0, bones, frames, file);
        next++;
    }
    for (; next <= kLastLayer; next++) {
        fn_7F110AA0(acts->mBody->mMotion, next);
    }
}

/* 3: the motion itself, and only the hurt limbs have another, */
static void fn_7F0EB1C4(GuardActs* acts, s32 layer, s32 number, s32 r6, u64 bones, s32 frames, s32 file) {
    s32 mask;
    s32 motion;
    s32 next;
    s32 hurt;

    motion = 0;
    fn_7F0EAE40(acts, 0, number, r6, bones, frames, file);
    mask = kAllBones;
    next = 1;
    hurt = acts->xf0c_ & kHurtLegs;
    if (hurt) {
        switch (hurt) {
        case kHurtLeg1:
            motion = kMotionLeg1;
            mask = kLeg1Bones;
            break;
        case kHurtLeg2:
            motion = kMotionLeg2;
            mask = kLeg2Bones;
            break;
        case kHurtLegs:
            motion = number;
            mask = kUpperBones;
            fn_7F0EAE40(acts, 0, kMotionLegs, r6, bones, frames, file);
            break;
        }
        fn_7F0EAE40(acts, 1, motion, r6, mask, frames, file);
        next = 2;
    }
    hurt = acts->xf0c_ & kHurtArms;
    if (hurt) {
        switch (hurt) {
        case kHurtArm1:
            motion = kMotionArm1;
            mask = kArm1Bones;
            break;
        case kHurtArm2:
            motion = kMotionArm2;
            mask = kArm2Bones;
            break;
        case kHurtArms:
            motion = kMotionArms;
            mask = kArmsBones;
            break;
        }
        fn_7F0EAE40(acts, next, motion, r6, mask, frames, file);
        next++;
    }
    for (; next <= kLastLayer; next++) {
        fn_7F110AA0(acts->mBody->mMotion, next);
    }
}

/* 4: like 1, for somebody who aims (a guess), */
static void fn_7F0EB354(GuardActs* acts, s32 layer, s32 number, s32 r6, u64 bones, s32 frames, s32 file) {
    s32 hurt;
    s32 mask;
    s32 motion;
    s32 next;

    next = 0;
    motion = 0;
    mask = kAllBones;
    hurt = acts->xf0c_ & kHurtLegs;
    if (hurt) {
        switch (hurt) {
        case kHurtLeg1:
            motion = kMotionLeg1;
            break;
        case kHurtLeg2:
            motion = kMotionLeg2;
            break;
        case kHurtLegs:
            motion = kMotionLegs;
            break;
        }
        fn_7F0EACE4(acts, 0, motion, 0, kAllBones, frames, file);
        mask = kUpperBones;
        next = 1;
    }
    hurt = acts->xf0c_ & kHurtArms;
    if (hurt) {
        switch (hurt) {
        case kHurtArm1:
            motion = kMotionArm1Aims;
            break;
        case kHurtArm2:
            motion = kMotionArm2Aims;
            break;
        case kHurtArms:
            motion = kMotionArmsAims;
            break;
        }
        fn_7F0EACE4(acts, next, motion, 0, mask, frames, file);
        next++;
    } else {
        fn_7F0EACE4(acts, next, number, 0, mask, frames, file);
        next++;
    }
    for (; next <= kLastLayer; next++) {
        fn_7F110AA0(acts->mBody->mMotion, next);
    }
}

/* 5: like 3, for the same, */
static void fn_7F0EB4BC(GuardActs* acts, s32 layer, s32 number, s32 r6, u64 bones, s32 frames, s32 file) {
    s32 mask;
    s32 motion;
    s32 next;
    s32 hurt;

    motion = 0;
    fn_7F0EAE40(acts, 0, number, r6, bones, frames, file);
    mask = kAllBones;
    next = 1;
    hurt = acts->xf0c_ & kHurtLegs;
    if (hurt) {
        switch (hurt) {
        case kHurtLeg1:
            motion = kMotionLeg1;
            mask = kLeg1Bones;
            break;
        case kHurtLeg2:
            motion = kMotionLeg2;
            mask = kLeg2Bones;
            break;
        case kHurtLegs:
            motion = number;
            mask = kUpperBones;
            fn_7F0EAE40(acts, 0, kMotionLegs, r6, bones, frames, file);
            break;
        }
        fn_7F0EAE40(acts, 1, motion, r6, mask, frames, file);
        next = 2;
    }
    hurt = acts->xf0c_ & kHurtArms;
    if (hurt) {
        switch (hurt) {
        case kHurtArm1:
            motion = kMotionArm1Aims;
            mask = kArm1Bones;
            break;
        case kHurtArm2:
            motion = kMotionArm2Aims;
            mask = kArm2Bones;
            break;
        case kHurtArms:
            motion = kMotionArmsAims;
            mask = kArmsBones;
            break;
        }
        fn_7F0EAE40(acts, next, motion, r6, mask, frames, file);
        next++;
    }
    for (; next <= kLastLayer; next++) {
        fn_7F110AA0(acts->mBody->mMotion, next);
    }
}

/* 6: like 3 with the arms only. */
static void fn_7F0EB64C(GuardActs* acts, s32 layer, s32 number, s32 r6, u64 bones, s32 frames, s32 file) {
    s32 motion = 0;
    s32 next;
    s32 mask;
    s32 hurt;

    fn_7F0EAE40(acts, 0, number, r6, bones, frames, file);
    mask = kAllBones;
    next = 1;
    hurt = acts->xf0c_ & kHurtArms;
    if (hurt) {
        switch (hurt) {
        case kHurtArm1:
            motion = kMotionArm1;
            mask = kArm1Bones;
            break;
        case kHurtArm2:
            motion = kMotionArm2;
            mask = kArm2Bones;
            break;
        case kHurtArms:
            motion = kMotionArms;
            mask = kArmsBones;
            break;
        }
        fn_7F0EAE40(acts, 1, motion, r6, mask, frames, file);
        next = 2;
    }
    for (; next <= kLastLayer; next++) {
        fn_7F110AA0(acts->mBody->mMotion, next);
    }
}

static void fn_7F0EB72C(GuardActs* acts, s32 layer, s32 number, s32 r6, u64 bones, s32 frames, s32 hurt, s32 file) {
    switch (hurt) {
    case 0:
        fn_7F0EACE4(acts, layer, number, r6, bones, frames, file);
        break;
    case 1:
        fn_7F0EAE70(acts, layer, number, r6, bones, frames, file);
        break;
    case 2:
        fn_7F0EAFE8(acts, layer, number, r6, bones, frames, file);
        break;
    case 3:
        fn_7F0EB1C4(acts, layer, number, r6, bones, frames, file);
        break;
    case 4:
        fn_7F0EB354(acts, layer, number, r6, bones, frames, file);
        break;
    case 5:
        fn_7F0EB4BC(acts, layer, number, r6, bones, frames, file);
        break;
    case 6:
        fn_7F0EB64C(acts, layer, number, r6, bones, frames, file);
        break;
    }
}

void fn_7F0EB7BC(GuardActs* acts, s32 layer, s32 number, s32 r6, u64 bones, s32 frames, s32 hurt) {
    fn_7F0EB72C(acts, layer, number, r6, bones, frames, hurt, acts->mFiles->mMotions);
}

void fn_7F0EB7E8(GuardActs* acts, s32 time) {
    if (acts->xf46_ == 0 || acts->xf46_ == 1) {
        acts->mControl->x30_ = 30;
        acts->mControl->mTurn.y = acts->mWantedYaw;
        GuardSetFunc(acts, fn_7F0EDAC0);
    } else if (acts->xf46_ == 10 || acts->xf46_ == 5 || acts->xf46_ == 6 || acts->xf46_ == 8 || acts->xf46_ == 2 || acts->xf46_ == 3
               || acts->xf46_ == 4) {
        acts->mControl->x30_ = 15;
        acts->mControl->mTurn.y = acts->mWantedYaw;
        GuardSetFunc(acts, fn_7F0EDCA4);
    } else {
        acts->mControl->mTurn.y = acts->mWantedYaw;
        GuardSetFunc(acts, fn_7F0EDCA4);
    }
}

/* 1: he looks where he goes */
static s32 fn_7F0EB8B8(GuardActs* acts) {
    return AngleBetween(acts->mControl->mRotation.y, acts->mControl->mTurn.y) < 0xC0;
}

void fn_7F0EB8FC(GuardActs* acts, s32 r4, s32 what) {
    acts->mFace->mMarks = what;
    acts->mFace->mMarks |= 0x20000000;
    fn_7F22DA88(acts->mMarks, acts->mFace->mMarks);
}

void fn_7F0EB940(GuardActs* acts, s32 what, s32 kind) {
    acts->mFace->mMarks = what;
    acts->xfda_ = kind;
    if (kind == 1) {
        acts->xfdc_ = 3;
    }
    if (kind == 2) {
        acts->xfdc_ = 4;
    }
    fn_7F22DA88(acts->mMarks, kind);
}

static s32 fn_7F0EB994(GuardActs* acts) {
    return 1;
}

static s16 sJerks[6] = {0x10, 0x40, 0x80, 0xC0, 0x100, 0x80};

void fn_7F0EB99C(GuardActs* acts) {
    Angles turn;

    acts->mJerk--;
    turn.x = -sJerks[acts->mJerk];
    turn.y = 0;
    turn.z = 0;
    BodyTurnBone(acts->mBody, &turn, 1);
    turn.x = sJerks[acts->mJerk];
    BodyTurnBone(acts->mBody, &turn, 11);
    BodyTurnBone(acts->mBody, &turn, 3);
    BodyTurnBone(acts->mBody, &turn, 7);
}

void fn_7F0EBA50(GuardActs* acts) {
    MotionLayer* layer = acts->mBody->mMotion->mLayers;
    s32 second = layer->mData->mSteps / 2 + 9;
    s32 frame = layer->mFrame;

    if (frame == 7 || frame == 11) {
        SoundPlayAt(fn_7F173B30(4) + 0x6B, &acts->mControl->mPosition, 2);
    }
    if (frame == second) {
        SoundPlayAt(fn_7F173B30(4) + 0x6B, &acts->mControl->mPosition, 2);
    }
}

static void fn_7F0EBE8C(GuardActs* acts, s32 time);
static void fn_7F0EC1E4(GuardActs* acts, s32 time);
static void fn_7F0EC38C(GuardActs* acts, s32 time);
static void fn_7F0EC41C(GuardActs* acts, s32 time);
static void fn_7F0ED558(GuardActs* acts, s32 time);

/* He lies until he wakes up, or dies. */
void fn_7F0EBAE4(GuardActs* acts, s32 time) {
    fn_7F0E9B10(acts, 0x81C04);
    fn_7F0E9B2C(acts, 0x1000);
    if (acts->mWake < 0 || acts->mFaint <= 0) {
        fn_7F0E9B10(acts, 0x4000);
    }
    if (acts->mLies != 2) {
        fn_7F0E9B10(acts, 0x8000);
    }
    if (time == 0) {
        fn_7F0E9CAC(acts);
        if (acts->mLies == 1) {
            fn_7F0EAC3C(acts, 0, kMotionLiesOnBack, 0, kAllBones, 300);
        } else if (acts->mLies == 2) {
            fn_7F0EAC3C(acts, 0, kMotionLiesOnSomething, 0, kAllBones, 300);
        } else if ((acts->xf0c_ & kHurtLegs) == kHurtLegs) {
            fn_7F0EAC3C(acts, 0, kMotionLegs, 0, kAllBones, 300);
        } else if (acts->mMotion == 0x80) {
            fn_7F0EAC3C(acts, 0, kMotionLies, 0, kAllBones, 1);
        } else {
            fn_7F0EAC3C(acts, 0, kMotionLies, 0, kAllBones, 300);
        }
        acts->mFace->mStars = 5;
    }
    fn_7F0EA3D0(acts);
    if (fn_7F0EA7A0(acts)) {
        acts->mLife = 0;
        GuardSetFunc(acts, fn_7F0EC524);
        return;
    }
    if (time <= 30) {
        return;
    }
    if (acts->mLife <= 0) {
        acts->xf44_ = 1;
        GuardSetFunc(acts, fn_7F0EBFC8);
    } else if (acts->xf06_ < 0) {
        acts->mLife = 0;
        acts->xf44_ = 1;
        GuardSetFunc(acts, fn_7F0EBFC8);
    } else if (acts->mWake < 0 || acts->xf12_[4] || acts->xf12_[5] || acts->xf12_[6] || acts->xf12_[7]) {
        acts->mWake = -1;
        acts->mFace->mStars = 5;
        acts->mSleepTime = lbl_80571110;
        fn_7F0EB940(acts, 0x80000000, 0x80000000);
        acts->mFaint = acts->mFaintFull;
        if (fn_7F0EB994(acts)) {
            GuardSetFunc(acts, fn_7F0EC1E4);
        }
        lbl_80556CAC |= 0x10;
    } else if (acts->mFaint <= 0) {
        acts->mSleepTime = lbl_8057110C + fn_7F173B30(64);
        fn_7F0EB940(acts, 0x80000001, 0x80000001);
        acts->mFaint = acts->mFaintFull;
        if (fn_7F0EB994(acts)) {
            GuardSetFunc(acts, fn_7F0EC1E4);
        }
        lbl_80556CAC |= 8;
    } else if ((acts->xf0c_ & kHurtLegs) == kHurtLegs) {
        acts->xf44_ = 1;
        GuardSetFunc(acts, fn_7F0EBE8C);
        acts->mFace->mStars = 1;
    } else if (time > acts->mSleepTime) {
        GuardSetFunc(acts, fn_7F0ED558);
    }
}

/* With both legs hurt he dies after a while. */
static void fn_7F0EBE8C(GuardActs* acts, s32 time) {
    fn_7F0E9B10(acts, 0x80404);
    fn_7F0E9B10(acts, 0x800);
    acts->mControl->mStep = lbl_7F493220;
    if (time == 0) {
        fn_7F0EAC3C(acts, 0, kMotionLegs, 0, kAllBones, 300);
        acts->mFace->mStars = 1;
    }
    if (time >= 120) {
        if (time == 120) {
            fn_7F0EAC3C(acts, 0, kMotionLegsDies, 0, kAllBones, 300);
            acts->mLies = 1;
        }
        if (time > 200) {
            fn_7F0E9B10(acts, 0x8000);
        }
        if (MOTION_ENDED(acts)) {
            acts->mLife = 0;
            acts->xf44_ = 1;
            GuardSetFunc(acts, fn_7F0EBFC8);
        }
    }
}

void fn_7F0EBFC8(GuardActs* acts, s32 time) {
    fn_7F0E9B10(acts, 0x80081C00ULL);
    if (acts->mLies != 2) {
        fn_7F0E9B10(acts, 0x8000);
    }
    acts->mControl->mStep = lbl_7F493220;
    if (time == 0) {
        fn_7F0E9CAC(acts);
        if (acts->mLies == 1) {
            fn_7F0EAC3C(acts, 0, kMotionLiesOnBack, 0, kAllBones, 40);
        } else if (acts->mLies == 2) {
            fn_7F0EAC3C(acts, 0, kMotionLiesOnSomething, 0, kAllBones, 40);
        } else {
            fn_7F0EAC3C(acts, 0, kMotionLies, 0, kAllBones, 40);
        }
        acts->mFace->mStars = 4;
        fn_7F0EB8FC(acts, 0, 0xC0000000);
        fn_7F0EAB38(acts);
        if (!(acts->mHitKind & 0x1000000000000000LL)) {
            fn_7F173570();
        }
    }
    if (time > 15) {
        acts->xf44_ = 1;
        if (fn_7F0EB994(acts)) {
            if (HeapLargest(2) > 0x100000) {
                fn_7F133180(acts->mFiles->mModel, acts->mControl, acts->mBody, acts->mLighting, acts->mFiles->mGunModel);
            }
            fn_7F0E9B2C(acts, 0x80);
        }
        if (!(acts->mHitKind & 0x0400000800000000LL)) {
            fn_7F0EA9E4(acts);
        }
        fn_7F0E9B2C(acts, 0x80);
        GuardSetFunc(acts, fn_7F0EC41C);
    }
}

/* The same for one who sleeps or is stunned: he is gone after two seconds. */
static void fn_7F0EC1E4(GuardActs* acts, s32 time) {
    fn_7F0E9B10(acts, 0x80081C00ULL);
    if (acts->mLies != 2) {
        fn_7F0E9B10(acts, 0x8000);
    }
    acts->mControl->mStep = lbl_7F493220;
    if (time == 0) {
        fn_7F0E9CAC(acts);
        if (acts->mLies == 1) {
            fn_7F0EAC3C(acts, 0, kMotionLiesOnBack, 0, kAllBones, 40);
        } else if (acts->mLies == 2) {
            fn_7F0EAC3C(acts, 0, kMotionLiesOnSomething, 0, kAllBones, 40);
        } else {
            fn_7F0EAC3C(acts, 0, kMotionLies, 0, kAllBones, 40);
        }
        acts->mFace->mStars = 4;
        fn_7F0EAB38(acts);
    }
    if (time > 120) {
        acts->mLife = 0;
        acts->xf44_ = 1;
        fn_7F0EB8FC(acts, 0, 0xC0000000);
        if (HeapLargest(2) > 0x100000) {
            fn_7F133180(acts->mFiles->mModel, acts->mControl, acts->mBody, acts->mLighting, acts->mFiles->mGunModel);
        }
        fn_7F0E9B2C(acts, 0x80);
        GuardSetFunc(acts, fn_7F0EC38C);
    }
}

static void fn_7F0EC38C(GuardActs* acts, s32 time) {
    fn_7F0E9B10(acts, 0x80081C00ULL);
    fn_7F0E9B10(acts, 0x40000000);
    acts->mControl->mStep = lbl_7F493220;
    if (time > 2) {
        GuardSetFunc(acts, fn_7F0EC41C);
    }
}

static Vec4 sFarAway = {1000000.0f, 1000000.0f, 1000000.0f, 0.0f};

/* He is out of the world until his squad wants him again: mObey says when. */
static void fn_7F0EC41C(GuardActs* acts, s32 time) {
    fn_7F0E9B10(acts, 0x80081C00ULL);
    fn_7F0E9B10(acts, 0x40000000);
    acts->mControl->mStep = lbl_7F493220;
    if (time == 0) {
        fn_7F0E9C44(acts);
        ControlSetPosition(acts->mControl, &sFarAway);
        fn_7F0EA410(acts);
        fn_7F0EF780(&acts->mTarget, 0);
    }
    if (acts->mObey(acts) < 0) {
        TargetClearFlagsCopy(&acts->mTarget, kTargetOff);
        acts->mBody->mObject->mFlags &= ~0x3000;
        fn_7F0E9B10(acts, 0x20000000);
        fn_7F0EA410(acts);
        acts->mFace->mStars = 1;
    }
}

void fn_7F0EC524(GuardActs* acts, s32 time) {
    Control* control;

    fn_7F0E9B10(acts, 0x81C0C);
    fn_7F0E9B2C(acts, 0x140);
    if (time == 0) {
        if (acts->mLies == 1) {
            fn_7F0EAC3C(acts, 0, kMotionLiesOnBack, 0, kAllBones, 300);
        } else if (acts->mLies == 2) {
            fn_7F0EAC3C(acts, 0, kMotionLiesOnSomething, 0, kAllBones, 300);
        } else if ((acts->xf0c_ & kHurtLegs) == kHurtLegs) {
            fn_7F0EAC3C(acts, 0, kMotionLegs, 0, kAllBones, 300);
        } else if (acts->mMotion == 0x80) {
            fn_7F0EAC3C(acts, 0, kMotionLies, 0, kAllBones, 1);
        } else {
            fn_7F0EAC3C(acts, 0, kMotionLies, 0, kAllBones, 300);
        }
    }
    control = acts->mControl;
    ControlSetGround(control, MapBit(0));
    if (acts->mControl->mOnGround & 1) {
        GuardSetFunc(acts, fn_7F0EED54);
    }
}

void fn_7F0EC6A0(GuardActs* acts, s32 time) {
    fn_7F0E9B10(acts, 0x280000083408LL);
    fn_7F0E9B10(acts, 0x400000);
    fn_7F0E9B2C(acts, 4);
    fn_7F0E9B2C(acts, 0x800);
    if (time == 0) {
        fn_7F0EB7BC(acts, 0, kMotionIsChoked, 0, kAllBones, 40, 3);
        if (acts->mFaint == 1) {
            acts->mFace->mStars = 7;
        }
        acts->mFaint--;
        acts->mHeldTime = 0;
        SoundPlayAt(acts->mFiles->mVoice % 4 + 0x114, &acts->mControl->mPosition, 1);
    }
    if (time == 15) {
        if (acts->mFaint > 0) {
            acts->mFace->mStars = 3;
        } else {
            acts->mFace->mStars = 4;
        }
    }
    if (!fn_7F0EA170(acts)) {
        fn_7F0E9FE0(acts);
        if (MOTION_ENDED(acts)) {
            GuardSetFunc(acts, fn_7F0EC7FC);
        }
    }
}

/* He is held, */
void fn_7F0EC7FC(GuardActs* acts, s32 time) {
    fn_7F0E9B10(acts, 0x280000083408LL);
    fn_7F0E9B10(acts, 0x400000);
    fn_7F0E9B2C(acts, 4);
    fn_7F0E9B2C(acts, 0x800);
    if (time == 0) {
        fn_7F0EB7BC(acts, 0, kMotionIsHeld, 0, kAllBones, 40, 3);
    }
    if (fn_7F0EA170(acts)) {
        return;
    }
    fn_7F0E9FE0(acts);
    if (acts->mHeldTime > 180 && acts->mFaint > 0 && acts->mWake >= 0 && acts->xf06_ >= 0) {
        GuardSetFunc(acts, fn_7F0ECEB4);
        return;
    }
    if (acts->mHeldTime == 300) {
        acts->mTouch.mOther->xc_ |= kHeldEnds;
    }
    if (acts->mTouch.xc_ & kHeldPulled) {
        GuardSetFunc(acts, fn_7F0ECD28);
        return;
    }
    acts->mHeldTime++;
}

/* falls when he was choked to death, */
void fn_7F0EC930(GuardActs* acts, s32 time) {
    fn_7F0E9B10(acts, 0x83C08);
    fn_7F0E9B2C(acts, 0x400);
    fn_7F0E9B2C(acts, 0x800);
    if (time == 0) {
        fn_7F0EB7BC(acts, 0, kMotionIsKilled, 0, kAllBones, 40, 3);
        acts->mLife = 0;
        acts->mFace->mStars = 4;
        SoundPlayAt(acts->mFiles->mVoice % 4 + 0x118, &acts->mControl->mPosition, 1);
        acts->mHitKind = 0x800800000LL;
    }
    if (time > 110) {
        fn_7F0E9B2C(acts, 0x1000);
        fn_7F0E9CAC(acts);
    }
    if (acts->mControl->mPosition.y - acts->mControl->mGround < 500.0f) {
        fn_7F0EA3D0(acts);
    }
    if (time > 80) {
        fn_7F0E9B10(acts, 0x8000);
    }
    if (MOTION_ENDED(acts)) {
        if (fn_7F0EA7A0(acts)) {
            acts->mLife = 0;
            GuardSetFunc(acts, fn_7F0EC524);
        } else {
            acts->mLies = 1;
            acts->xf44_ = 1;
            GuardSetFunc(acts, fn_7F0EBFC8);
        }
    }
}

/* sinks down when he is let go stunned, asleep or dead, */
void fn_7F0ECAC4(GuardActs* acts, s32 time) {
    fn_7F0E9B10(acts, 0x83C08);
    fn_7F0E9B2C(acts, 0x400);
    fn_7F0E9B2C(acts, 0x800);
    if (time == 0) {
        fn_7F0EB7BC(acts, 0, kMotionSinks, 0, kAllBones, 40, 3);
    }
    if (acts->mControl->mPosition.y - acts->mControl->mGround < 500.0f) {
        fn_7F0EA3D0(acts);
    }
    if (time > 40) {
        fn_7F0E9B10(acts, 0x8000);
        fn_7F0E9B10(acts, 4);
    }
    if (time > 127) {
        fn_7F0E9B2C(acts, 0x1000);
        fn_7F0E9CAC(acts);
    }
    if (fn_7F0EA7A0(acts)) {
        acts->mLife = 0;
        GuardSetFunc(acts, fn_7F0EC524);
    } else if (MOTION_ENDED(acts)) {
        acts->mLies = 1;
        GuardSetFunc(acts, fn_7F0EBAE4);
    }
}

/* and stands again when he is let go well. */
void fn_7F0ECC14(GuardActs* acts, s32 time) {
    fn_7F0E9B10(acts, 0x83408);
    if (time == 0) {
        fn_7F0EB7BC(acts, 0, kMotionGotFree, 0, kAllBones, 40, 3);
    }
    if (time < 30) {
        fn_7F0E9B10(acts, 0x200000000000LL);
    }
    if (acts->mCheck(acts)) {
        acts->mFace->mStars = 1;
    } else if (fn_7F0EA7A0(acts)) {
        acts->mLife = 0;
        GuardSetFunc(acts, fn_7F0EC524);
    } else if (MOTION_ENDED(acts)) {
        acts->xf44_ = 1;
        GuardSetFunc(acts, fn_7F0EE09C);
        acts->mFace->mStars = 1;
    }
}

/* Whoever holds him walks. */
void fn_7F0ECD28(GuardActs* acts, s32 time) {
    s32 found;

    fn_7F0E9B10(acts, 0x280000083408LL);
    fn_7F0E9B10(acts, 0x400000);
    fn_7F0E9B2C(acts, 4);
    fn_7F0E9B2C(acts, 0x800);
    if (time == 0) {
        fn_7F0EB7BC(acts, 0, kMotionIsDragged, 0, kAllBones, 40, 3);
    }
    if (fn_7F0EA170(acts)) {
        return;
    }
    fn_7F0E9FE0(acts);
    if (acts->mHeldTime > 180 && acts->mFaint > 0 && acts->mWake >= 0 && acts->xf06_ >= 0) {
        GuardSetFunc(acts, fn_7F0ECEB4);
        return;
    }
    if (acts->mHeldTime == 300) {
        acts->mTouch.mOther->xc_ |= kHeldEnds;
    }
    if (!(acts->mTouch.xc_ & kHeldPulled)) {
        GuardSetFunc(acts, fn_7F0EC7FC);
        return;
    }
    found = fn_7F106A30(acts->mControl->mMap, &acts->mControl->mPosition, acts->mControl->xc0_, acts->mControl->xb4_);
    if (found) {
        fn_7F106FC0(&acts->mControl->mGround);
    }
    if (!(found & 1)) {
        acts->mControl->mGround = -1000000.0f;
    }
    if (!(found & 2)) {
        acts->mControl->mAbove = 1000000.0f;
    }
    acts->mHeldTime++;
}

/* He struggles, and gets free after two seconds. */
void fn_7F0ECEB4(GuardActs* acts, s32 time) {
    fn_7F0E9B10(acts, 0x280000083408LL);
    fn_7F0E9B10(acts, 0x400000);
    fn_7F0E9B2C(acts, 4);
    fn_7F0E9B2C(acts, 0x800);
    if (time == 0) {
        fn_7F0EB7BC(acts, 0, kMotionStruggles, 0, kAllBones, 40, 3);
        if (acts->mFiles->mMotions) {
            VibrationStart(NULL, acts->mFiles->mMotions, 0, &acts->mFace->mShakes);
        }
        acts->mFace->mShakes |= 0x100;
    }
    if (fn_7F0EA170(acts)) {
        acts->mFace->mShakes |= 0x1000;
        return;
    }
    fn_7F0E9FE0(acts);
    if (time == 120) {
        acts->mFace->mShakes |= 0x1000;
        acts->mTouch.mOther->xc_ |= 0x20001;
        acts->mTouch.mOther = NULL;
        fn_7F0E9BF4(acts);
        fn_7F0E9B10(acts, 0x200000000000LL);
        GuardSetFunc(acts, fn_7F0ED000);
    }
}

void fn_7F0ED000(GuardActs* acts, s32 time) {
    fn_7F0E9B10(acts, 0x83408);
    if (time == 0) {
        fn_7F0EB7BC(acts, 0, kMotionBrokeFree, 0, kAllBones, 40, 3);
    }
    if (time < 30) {
        fn_7F0E9B10(acts, 0x200000000000LL);
    }
    if (acts->mCheck(acts)) {
        acts->mFace->mStars = 1;
    } else if (fn_7F0EA7A0(acts)) {
        acts->mLife = 0;
        GuardSetFunc(acts, fn_7F0EC524);
    } else if (MOTION_ENDED(acts)) {
        acts->xf44_ = 1;
        GuardSetFunc(acts, fn_7F0EE09C);
        acts->mFace->mStars = 1;
    }
}

void fn_7F0ED114(GuardActs* acts, s32 time) {
    fn_7F0E9B10(acts, 0x81C0C);
    fn_7F0E9B2C(acts, 0x400);
    fn_7F0E9B2C(acts, 0x800);
    if (acts->mControl->mPosition.y - acts->mControl->mGround < 500.0f) {
        fn_7F0EA3D0(acts);
    }
    if (time > 50) {
        fn_7F0E9B10(acts, 0x8000);
    }
    if (time == 0) {
        fn_7F0EAC3C(acts, 0, kMotionIsThrown, 0, kAllBones, 40);
        acts->mControl->mTurn.y = HOLDER(acts)->mRotation.y;
        acts->mFaint -= 5;
        acts->mFace->mStars = 3;
    }
    if (time > 40 && time < 50) {
        fn_7F0EF7B0(acts, 1);
    }
    if (time == 50) {
        SoundPlayAt(acts->mFiles->mVoice % 4 + 0x104, &acts->mControl->mPosition, 1);
    }
    if (fn_7F0EA7A0(acts)) {
        acts->mLife = 0;
        GuardSetFunc(acts, fn_7F0EC524);
        return;
    }
    if (time > 50) {
        fn_7F0E9B2C(acts, 0x1000);
        fn_7F0E9CAC(acts);
    }
    if (MOTION_ENDED(acts)) {
        acts->mTouch.mOther = NULL;
        fn_7F0E9BF4(acts);
        acts->mLies = 1;
        GuardSetFunc(acts, fn_7F0EBAE4);
        if (acts->mFaint <= 0) {
            SoundPlayAt(acts->mFiles->mVoice % 4 + 0x120, &acts->mControl->mPosition, 1);
        }
    }
}

void fn_7F0ED314(GuardActs* acts, s32 time) {
    fn_7F0E9B10(acts, 0x3000000001C00LL);
    fn_7F0E9B2C(acts, 0x400);
    if (time > 60) {
        if (acts->mControl->mPosition.y - acts->mControl->mGround < 500.0f) {
            fn_7F0EA3D0(acts);
        }
        if (acts->mControl->mPosition.y - acts->mControl->mGround < 500.0f) {
            fn_7F0E9B10(acts, 0x8000);
        }
    }
    switch (acts->mMotion) {
    case kMotionFalls2:
        if (time > 90) {
            fn_7F0E9B10(acts, 0x80000);
        }
        if (time > 115) {
            fn_7F0E9B2C(acts, 0x1000);
            fn_7F0E9CAC(acts);
        }
        break;
    case kMotionFalls1:
        if (time > 190) {
            fn_7F0E9B10(acts, 0x80000);
        }
        if (time > 98) {
            fn_7F0E9B2C(acts, 0x1000);
            fn_7F0E9CAC(acts);
        }
        break;
    }
    if (time == 0) {
        if (acts->mMotion == kMotionFalls2) {
            fn_7F0EAC3C(acts, 0, acts->mMotion, 0, kAllBones, 40);
        } else {
            fn_7F0EB7BC(acts, 0, acts->mMotion, 0, kAllBones, 40, 3);
        }
        acts->mFace->mStars = 3;
        SoundPlayAt(acts->mFiles->mVoice % 4 + 0x120, &acts->mControl->mPosition, 1);
    }
    switch (acts->mMotion) {
    case kMotionFalls2:
        if (time > 100) {
            fn_7F173BCC(acts->mControl, acts->mControl->mTurn.y);
        }
        break;
    }
    if (fn_7F0EA7A0(acts)) {
        acts->mLife = 0;
        GuardSetFunc(acts, fn_7F0EC524);
    } else if (MOTION_ENDED(acts)) {
        acts->mFaint = 0;
        GuardSetFunc(acts, fn_7F0EBAE4);
    }
}

/* He gets up. */
static void fn_7F0ED558(GuardActs* acts, s32 time) {
    fn_7F0E9B10(acts, 0x1C00);
    acts->mControl->mStep = lbl_7F493220;
    if (time == 0) {
        if (acts->mLies == 1) {
            if (acts->mSleepTime > 0) {
                acts->mMotion = kMotionGetsUp1Long;
            } else {
                acts->mMotion = kMotionGetsUp1;
            }
        } else {
            if (acts->mSleepTime > 0) {
                acts->mMotion = kMotionGetsUp0Long;
            } else {
                acts->mMotion = kMotionGetsUp0;
            }
        }
        fn_7F0EB7BC(acts, 0, acts->mMotion, 0, kAllBones, 60, 6);
        fn_7F0EF780(&acts->mTarget, 0);
        acts->mFace->mStars = 3;
        fn_7F0EA410(acts);
        fn_7F0EB8FC(acts, 0, 0xC0000000);
    }
    switch (acts->mMotion) {
    case kMotionGetsUp1Long:
    case 0x177:
        if (time < 224) {
            fn_7F0E9B10(acts, 0x80000);
        }
        break;
    case kMotionGetsUp1:
        if (time < 98) {
            fn_7F0E9B10(acts, 0x80000);
        }
        break;
    case kMotionGetsUp0Long:
        if (time < 127) {
            fn_7F0E9B10(acts, 0x80000);
        }
        break;
    case kMotionGetsUp0:
        if (time < 80) {
            fn_7F0E9B10(acts, 0x80000);
        }
        break;
    }
    if (fn_7F0EA7A0(acts)) {
        acts->mLife = 0;
        GuardSetFunc(acts, fn_7F0EC524);
    } else if (MOTION_ENDED(acts)) {
        acts->xf44_ = 1;
        if (acts->mWake <= 0) {
            acts->xf44_ = 2;
        }
        fn_7F0EAB38(acts);
        GuardSetFunc(acts, fn_7F0EE09C);
        acts->mFace->mStars = 1;
    } else {
        fn_7F0E9B10(acts, 0x100000);
    }
}

void fn_7F0ED7A4(GuardActs* acts, s32 time) {
    fn_7F0E9B10(acts, 0x1009);
    if (time < 30) {
        fn_7F0E9B2C(acts, 0x800);
    }
    if (time == 0) {
        if (acts->mNumbers[0] != acts->mMotion || fn_7F1738C8(acts->mBody->mMotion->mLayers) > 60) {
            fn_7F0EB7BC(acts, 0, acts->mMotion, 0, kAllBones, 40, 3);
        }
        acts->mFace->mStars = 3;
    }
    if (acts->mCheck(acts)) {
        acts->mFace->mStars = 1;
    } else if (time > 90 && MOTION_ENDED(acts)) {
        acts->xf44_ = 1;
        acts->mFace->mStars = 1;
        GuardSetFunc(acts, fn_7F0EE09C);
    }
}

void fn_7F0ED8BC(GuardActs* acts, s32 time) {
    fn_7F0E9B10(acts, 0x1009);
    if (time == 0) {
        fn_7F0EB7BC(acts, 0, acts->mMotion, 0, kAllBones, 40, 3);
        acts->mFace->mStars = 3;
    }
    if (acts->mCheck(acts)) {
        acts->mFace->mStars = 1;
    } else if (time > 180) {
        acts->xf44_ = 1;
        acts->mFace->mStars = 1;
        GuardSetFunc(acts, fn_7F0EE09C);
    }
}

void fn_7F0ED980(GuardActs* acts, s32 time) {
    fn_7F0E9B10(acts, 0x1001);
    if (time == 0) {
        fn_7F0EB7BC(acts, 0, kMotionSneezes, 0, kAllBones, 40, 3);
        acts->mFace->mStars = 6;
        fn_7F0EB8FC(acts, 0, 0x8000800D);
    }
    if (time == 12) {
        fn_7F0EB940(acts, 0x80000003, 3);
    }
    if (acts->mCheck(acts)) {
        acts->mFace->mStars = 1;
        fn_7F0EB8FC(acts, 0, 0xC0000000);
    } else if (fn_7F0EA7A0(acts)) {
        acts->mLife = 0;
        GuardSetFunc(acts, fn_7F0EC524);
    } else if (time > 600) {
        acts->xf44_ = 1;
        acts->mFace->mStars = 1;
        GuardSetFunc(acts, fn_7F0EE09C);
        fn_7F0EB8FC(acts, 0, 0xC0000000);
    }
}

/* He sets out: faster with every frame, until he looks where he goes. */
void fn_7F0EDAC0(GuardActs* acts, s32 time) {
    f32 speed;

    fn_7F0E9B10(acts, 0x100000003LL);
    if (acts->mCheck(acts)) {
        return;
    }
    if (acts->mObey(acts)) {
        return;
    }
    if (acts->mWantedYaw < 0) {
        GuardSetFunc(acts, fn_7F0EE09C);
        acts->mControl->mTurn.z = 0;
        return;
    }
    if (time == 0) {
        fn_7F0EB7BC(acts, 0, acts->xf46_ == 1 ? kMotionWalksSlowly : fn_7F0EAC2C(acts), 0, kAllBones, 60, 2);
    }
    speed = 2.0f * time;
    if (speed > 50.0f) {
        speed = 50.0f;
    }
    if (acts->mControl->x30_ == 90) {
        speed /= 3.0f;
    }
    acts->mControl->mTurn.y = acts->mWantedYaw;
    acts->mBody->mFlags |= 1;
    acts->mControl->mStep.x = speed * fn_7F174330(acts->mControl->mTurn.y);
    acts->mControl->mStep.z = speed * fn_7F17438C(acts->mControl->mTurn.y);
    if (fn_7F0EB8B8(acts)) {
        GuardSetFunc(acts, fn_7F0EDCA4);
        acts->mControl->mTurn.z = 0;
    } else {
        fn_7F12A96C(acts->mControl);
        acts->mControl->mTurn.z /= 2;
    }
}
