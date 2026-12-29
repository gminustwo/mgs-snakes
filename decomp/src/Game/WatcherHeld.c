#include "Game/WatcherHurt.h"
#include "Sound/Voice.h"
#include "Engine/Actor.h"
#include "Engine/Ease.h"
#include "Engine/GameState.h"
#include "Engine/Transform.h"
#include "Engine/Vector.h"
#include "Game/BloodSplash.h"
#include "Game/Effects.h"
#include "Game/GameTask.h"
#include "Game/Ground.h"
#include "Game/GuardTools.h"
#include "Game/Meryl.h"
#include "Game/ShieldMarks.h"
#include "Game/Situation.h"
#include "Game/SoundPlace.h"
#include "Game/VibrationControl.h"
#include "Game/Walls.h"
#include "Game/Watcher.h"
#include "Sdk/MTX.h"

/* What is done to the usual guard (Game/Watcher.h): he is dragged while he lies there, choked, thrown and shot, and falls. Near to
 * Game/GuardActs.c and GuardHurt.c, and what a guard does who is dragged is nearly the same as in Game/WatcherDown.c. The other half
 * of the same file is Game/WatcherHits.c. What the motions show is mostly unknown: they are numbers here. */

enum {                              /* TargetTouch.xc_, what Snake does with him (as in Game/MerylAlly.h) */
    kHeldEnds = 1,
    kHeldFront = 0x10,
    kHeldPulled = 0x100,            /* whoever holds him walks */
    kHeldChoked = 0x1000,
    kHeldKilled = 0x4000,
    kHeldLaidDown = 0x40000         /* a guess: into a locker or over a rail */
};

enum { kLiesFaceDown = 0, kLiesOnBack = 1, kLiesSits = 2 };         /* WatcherActs.mLies, guesses */

enum {                              /* WatcherActs.mTraits: kinds of guards */
    kTraitA = 0x8,
    kTraitNoHead = 0x4000,          /* a guess: see fn_7F159298 */
    kTraitStays = 0x200000,         /* doesn't go over rails */
    kTraitD = 0x40000000            /* has other voices, and is held for shorter */
};

enum { kMotionRolls = 0x9F, kMotionRollsAgain };

#define ALL_BONES 0xFFFFFF
#define MOTION_ENDED(acts) ((acts)->mBody->mMotion->mLayers->mFlags & 4)
#define HEIGHT(acts) ((acts)->mControl->mPosition.y - (acts)->mControl->mGround)
#define HOLDER(acts) ((Control*)(acts)->mTouch.mOther->x0_)

#define VOICE(acts) ((acts)->mFiles->x18_[3])

/* One of four voices says something, or the one of the other kind. */
#define SAY(acts, sound) SoundPlayAt(VOICE(acts) % 4 + (sound), &(acts)->mControl->mPosition, 1)
#define SAY_AS(acts, sound, other)                                                      \
    if ((acts)->mTraits & kTraitD) {                                                    \
        number = other;                                                                 \
    } else {                                                                            \
        number = VOICE(acts) % 4 + (sound);                                             \
    }                                                                                   \
    SoundPlayAt(number, &(acts)->mControl->mPosition, 1)


static void fn_7F15AEA0(WatcherActs* acts, s32 time);
static void fn_7F15B1A4(WatcherActs* acts, s32 time);
static void fn_7F15B350(WatcherActs* acts, s32 time);
static void fn_7F15B4DC(WatcherActs* acts, s32 time);
static void fn_7F15B86C(WatcherActs* acts, s32 time);
static void fn_7F15BA68(WatcherActs* acts, s32 time);
static void fn_7F15BC40(WatcherActs* acts, s32 time);
static void fn_7F15C190(WatcherActs* acts, s32 time);
static void fn_7F15C314(WatcherActs* acts, s32 time);
static void fn_7F15C4F0(WatcherActs* acts, s32 time);
static void fn_7F15C67C(WatcherActs* acts, s32 time);
static void fn_7F15C7A8(WatcherActs* acts, s32 time);
static void fn_7F15CA3C(WatcherActs* acts, s32 time);
static void fn_7F15D7FC(WatcherActs* acts, s32 time);
static void fn_7F15D8DC(WatcherActs* acts, s32 time);
static void fn_7F15DB24(WatcherActs* acts, s32 time);
static void fn_7F15DC48(WatcherActs* acts, s32 time);
static void fn_7F15DD78(WatcherActs* acts, s32 time);
static void fn_7F15DE88(WatcherActs* acts, s32 time);
static void fn_7F15DF68(WatcherActs* acts, s32 time);
static void fn_7F15E0D0(WatcherActs* acts, s32 time);

/* 1: a meter further that way it goes down by three meters or more, and nothing is between. */
static s32 fn_7F1588E0(WatcherActs* acts, s32 yaw) {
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

/* how high his head is above the ground */
static s32 fn_7F158A40(WatcherActs* acts) {
    Vec4 at;

    MatrixReadPlace(&acts->mBody->mObject->mParts[12].mMatrix, &at);
    return at.y - acts->mControl->mGround;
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

/* 1: he goes over a low wall that he touches. */
s32 fn_7F158A98(WatcherActs* acts) {
    Control* control = acts->mControl;
    ControlWall* wall;
    s32 yaw;
    s32 side;
    s32 away;
    f32 top;

    if (acts->mTraits & kTraitStays) {
        return 0;
    }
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
    if (fn_7F158A40(acts) < 1000) {
        return 0;
    }
    yaw = VecYaw(&control->mToWalls[0]);
    WALL_SIDE(side, yaw, control);
    if (side < 0) {
        return 0;
    }
    if (!fn_7F1588E0(acts, (s16)yaw)) {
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

/* The same for walls near him. */
static s32 fn_7F158C28(WatcherActs* acts) {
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
    if (fn_7F158A40(acts) < 1000) {
        return 0;
    }
    yaw = VecYaw(&ways[0]);
    WALL_SIDE(side, yaw, control);
    if (side < 0) {
        return 0;
    }
    if (!fn_7F1588E0(acts, (s16)yaw)) {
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

/* 1: he falls deep. */
s32 fn_7F158D8C(WatcherActs* acts) {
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

/* 1: he stands on a slope that ends two meters further down it. */
static s32 fn_7F158E24(WatcherActs* acts) {
    Vec4 way;
    Vec4 to;
    Vec4 from;
    f32 height;
    f32 y;
    Control* control;
    s32 yaw;
    s32 side;
    s32 away;

    if (acts->mTraits & kTraitStays) {
        return 0;
    }
    control = acts->mControl;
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

/* 1: a wall is behind him; he turns his back to it. */
static s32 fn_7F158FE0(WatcherActs* acts) {
    Control* control = acts->mControl;
    s32 yaw;

    if (acts->mTraits & kTraitStays) {
        return 0;
    }
    if (control->mWallCount > 0) {
        yaw = VecYaw(&control->mToWalls[0]);
        if (AngleBetween(yaw, control->mTurn.y) > 0x600) {
            acts->mControl->mTurn.y = yaw + 0x800;
            return 1;
        }
    }
    return 0;
}

static Vec4 sBehind = {0.0f, 0.0f, 1000.0f, 0.0f};
static Vec4 sHeldAt = {34.0f, 65.0f, 223.0f, 0.0f};         /* seen from who holds him */

/* a mark where he was hit */
static void fn_7F159064(WatcherActs* acts) {
    Vec4 way;
    Angles angles;

    PSVEC4Subtract(&acts->mHitTarget->mPosition, &acts->mHitFrom, &way);
    fn_7F174234(&way, &angles);
    TransformMake(&acts->mHitTarget->mPosition, &angles);
    TransformPoints(&sBehind, &way, 1);
    fn_7F2D8350(acts->mScars, 2, &way, 1000.0f);
}

/* He lies as the ground slopes, */
void fn_7F1590E8(WatcherActs* acts) {
    acts->mControl->mTurn.x = fn_7F12A86C(acts->mControl, 1000.0f);
}

/* and doesn't any more. */
void fn_7F159128(WatcherActs* acts) {
    acts->mControl->mTurn.x = 0;
}

/* A shot that only makes a sound (a guess). */
void fn_7F159138(WatcherActs* acts) {
    Matrix matrix;
    Angles angles;
    GXColor color = {0x10, 0x18, 0x20, 0x80};

    fn_7F174234(&acts->mHitTarget->mDamage->x00_, &angles);
    TransformMake(&acts->mHitTarget->x80_, &angles);
    TransformGet2(&matrix);
    SoundPlayAt(0x27, &acts->mControl->mPosition, 0);
    fn_7F1DB83C(&acts->mHitTarget->x80_, acts->mHitTarget->mDamage, color, 100.0f);
}

/* blood below three parts */
void fn_7F1591C8(WatcherActs* acts) {
    Vec4 at;

    MatrixReadPlace(&acts->mBody->mObject->mParts[0].mMatrix, &at);
    fn_7F1E1F58(&at, 3000, 0, 500.0f, acts->mControl->mMapBit);
    MatrixReadPlace(&acts->mBody->mObject->mParts[2].mMatrix, &at);
    fn_7F1E1F58(&at, 3000, 0, 500.0f, acts->mControl->mMapBit);
    MatrixReadPlace(&acts->mBody->mObject->mParts[11].mMatrix, &at);
    fn_7F1E1F58(&at, 3000, 0, 500.0f, acts->mControl->mMapBit);
}

/* Something at that part (a guess: what a shot goes out by). */
void fn_7F159298(WatcherActs* acts, s32 part, Vec4* way) {
    Vec4 at;
    Vec4 direction;

    if (acts->mTraits & kTraitNoHead) {
        ActorLink(acts->mActor, acts->xff8_ = fn_7F1CEC04(acts->mBody->mObject));
    } else {
        FindNearestVertex(&at, &direction, acts->mBody->mObject, part, way);
        fn_7F1E44B4(&acts->mBody->mObject->mParts[part].mMatrix, &at, &direction);
    }
}

/* He bleeds where he was hit. */
void fn_7F15932C(WatcherActs* acts, s32 r4, s32 r5) {
    ActorLink(acts->mActor, fn_7F1E50F0(&acts->mBody->mObject->mParts[acts->mHitPart].mMatrix, &acts->mHitTarget->mPosition,
                                        &acts->mHitTarget->mDamage->x00_, r4, 0));
}

void fn_7F159390(WatcherActs* acts) {
    fn_7F187128(&acts->mHitTarget->x80_, acts->mHitTarget->mDamage, &acts->mBody->mObject->mParts[acts->mHitPart].mMatrix,
                acts->mHitPart, acts->mFiles->mModel);
    fn_7F15932C(acts, 1, 17);
}

/* Puts the point before the wall that is between it and the one who holds him. */
#define KEEP_OFF_WALLS(acts, at, to)                                                    \
    if (fn_7F10B744((acts)->mControl->mMap, at, to, 0xF, 0x20, 0x20)) {                 \
        f32 length;                                                                     \
                                                                                        \
        fn_7F10B7A4(&way);                                                              \
        length = VecLength(&way) - 8.0f;                                                \
        if (length <= 0.0f) {                                                           \
            length = 0.0f;                                                              \
        }                                                                               \
        VecSetLength(&way, &way, 1.0f, length);                                         \
        PSVEC4Add(at, &way, to);                                                        \
    }

/* He goes to where he is held. */
static void fn_7F1593F8(WatcherActs* acts) {
    Vec4 way;
    Vec4 to;
    Vec4 place;
    Control* holder;

    acts->mBody->mFlags |= 1;
    holder = HOLDER(acts);
    place = holder->mPosition;
    TransformMake(&place, &holder->mRotation);
    TransformPoints(&sHeldAt, &to, 1);
    place.y = holder->x38_[1] + holder->x38_[0];
    KEEP_OFF_WALLS(acts, &place, &to);
    acts->mControl->mTurn.y = HOLDER(acts)->mRotation.y;
    acts->mControl->mStep.x += to.x - acts->mControl->mPosition.x;
    acts->mControl->mPosition.y = EaseFIn(acts->mControl->mPosition.y, to.y, 0);
    acts->mControl->mStep.z += to.z - acts->mControl->mPosition.z;
    TargetSetPlace(&acts->mTarget, &acts->mControl->mPosition, gCurrentMap);
}

/* 1: something ended his being held, or he is choked. */
static s32 fn_7F159588(WatcherActs* acts) {
    Target* target = &acts->mTarget;

    if (acts->mTouch.xc_ & kHeldKilled) {
        acts->mTouch.mOther->xc_ |= kHeldEnds;
        acts->mTouch.mOther = NULL;
        fn_7F15A2C4(acts);
        fn_7F11599C(acts, fn_7F15CA3C);
        acts->mControl->mStep.y = 0.0f;
        return 1;
    }
    if (target->mHit & 1) {
        acts->mHitKind = target->mKind;
        acts->mHitTarget = target;
        target->mHit = 0;
        target->mKind = 0;
        fn_7F115CE4(acts, 0x800);
        if (acts->xf1c_[1] > 0) {
            acts->xf1c_[1]--;
            fn_7F159138(acts);
            acts->mFlags |= 0x8000000000LL;
            acts->mJerk = 6;
        } else {
            acts->xf14_[3]++;
            acts->mLife -= 1000;
            if (acts->mLife <= 0) {
                acts->mTouch.mOther->xc_ |= kHeldEnds;
                acts->mTouch.mOther = NULL;
                fn_7F15A2C4(acts);
                fn_7F11599C(acts, fn_7F15C8D4);
                acts->mControl->mStep.y = 0.0f;
                return 1;
            }
            acts->mFlags |= 0x8000000000LL;
            acts->mJerk = 6;
        }
    }
    if (acts->mTouch.xc_ & kHeldChoked) {
        acts->mTouch.xc_ &= ~kHeldChoked;
        fn_7F11599C(acts, fn_7F15BFDC);
        return 1;
    }
    if (acts->mTouch.xc_ & kHeldEnds) {
        acts->mTouch.mOther->xc_ |= kHeldEnds;
        acts->mTouch.mOther = NULL;
        fn_7F15A2C4(acts);
        fn_7F115CE4(acts, 0x800);
        if (acts->mFaint <= 0 || acts->mWake < 0 || acts->xf08_ <= 0) {
            fn_7F11599C(acts, fn_7F15C8D4);
        } else {
            fn_7F11599C(acts, fn_7F15C7A8);
        }
        acts->mControl->mStep.y = 0.0f;
        return 1;
    }
    return 0;
}

static void fn_7F1597E4(WatcherActs* acts) {
    acts->mControl->mStep = lbl_7F493220;
    if (acts->mTouch.mOther != NULL) {
        acts->mTouch.mOther->xc_ |= kHeldEnds;
        acts->mTouch.mOther = NULL;
        acts->mTouch.xc_ &= ~kHeldEnds;
    }
    fn_7F11599C(acts, fn_7F15B4DC);
}

static s32 fn_7F159CE4(WatcherActs* acts, s32 frames);

/* 1: Snake lets go of him, who lies. */
static s32 fn_7F159864(WatcherActs* acts) {
    if (acts->mTouch.xc_ & kHeldEnds) {
        acts->mTouch.mOther = NULL;
        acts->mTouch.xc_ &= ~kHeldEnds;
        fn_7F11599C(acts, fn_7F15B4DC);
        return 1;
    }
    if (acts->mTouch.xc_ & kHeldLaidDown) {
        fn_7F159CE4(acts, 0);
        acts->mTouch.mOther = NULL;
        acts->mTouch.xc_ &= ~kHeldEnds;
        fn_7F115CE4(acts, 0xC00000);
        fn_7F11599C(acts, fn_7F15B86C);
        return 1;
    }
    return 0;
}

static Vec4 sTakenPlaces[4] = {{0.0f, -421.119f, 1192.692f, 0.0f},
                               {26.483f, -393.755f, 940.002f, 0.0f},
                               {0.0f, -346.867f, 1192.629f, 0.0f},
                               {45.761f, -317.266f, 946.003f, 0.0f}};

static void fn_7F159910(WatcherActs* acts, Vec4* to) {
    Vec4 way;
    Vec4 at;
    Vec4* offset;
    Control* control = HOLDER(acts);

    at = control->mPosition;
    TransformMake(&at, &control->mRotation);
    if (acts->mTouch.xc_ & kHeldFront) {
        if (acts->mLies == kLiesOnBack || acts->mLies == kLiesSits) {
            offset = &sTakenPlaces[1];
        } else {
            offset = &sTakenPlaces[3];
        }
    } else {
        if (acts->mLies == kLiesOnBack || acts->mLies == kLiesSits) {
            offset = &sTakenPlaces[0];
        } else {
            offset = &sTakenPlaces[2];
        }
    }
    TransformPoints(offset, to, 1);
    KEEP_OFF_WALLS(acts, &at, to);
}

static Vec4 sDraggedPlaces[4] = {{0.0f, -382.115f, 422.438f, 0.0f},
                                 {0.0f, -113.487f, 291.057f, 0.0f},
                                 {0.0f, -294.03f, 463.501f, 0.0f},
                                 {-35.0f, 0.0f, 372.0f, 0.0f}};

static void fn_7F159A6C(WatcherActs* acts, Vec4* to) {
    Vec4 way;
    Vec4 at;
    Vec4* offset;
    Control* control = HOLDER(acts);

    at = control->mPosition;
    TransformMake(&at, &control->mRotation);
    if (acts->mTouch.xc_ & kHeldFront) {
        if (acts->mLies == kLiesOnBack || acts->mLies == kLiesSits) {
            offset = &sDraggedPlaces[1];
        } else {
            offset = &sDraggedPlaces[1];
        }
    } else {
        if (acts->mLies == kLiesOnBack || acts->mLies == kLiesSits) {
            offset = &sDraggedPlaces[0];
        } else {
            offset = &sDraggedPlaces[2];
        }
    }
    TransformPoints(offset, to, 1);
    KEEP_OFF_WALLS(acts, &at, to);
}

/* He is moved to where the hands of the one who drags him are, in so many frames. 1: he can't get there */
static s32 fn_7F159BC8(WatcherActs* acts, s32 frames) {
    Vec4 to;
    Vec4 at;

    acts->mBody->mFlags |= 1;
    fn_7F159910(acts, &to);
    at.x = EaseFIn(acts->mControl->mPosition.x, to.x, frames);
    at.z = EaseFIn(acts->mControl->mPosition.z, to.z, frames);
    acts->mControl->mStep.x += at.x - acts->mControl->mPosition.x;
    acts->mControl->mStep.z += at.z - acts->mControl->mPosition.z;
    fn_7F1590E8(acts);
    if (acts->mControl->mFlags & 2) {
        at.y = EaseFIn(acts->mControl->mPosition.y, to.y, frames);
        if (fn_7F10B744(acts->mControl->mMap, &at, &acts->mControl->mPosition, 0xF, 0x20, 0x20)) {
            fn_7F1597E4(acts);
            return 1;
        }
        acts->mControl->mPosition.y = at.y;
    }
    return 0;
}

#define FIND_GROUND(acts)                                                               \
    found = fn_7F106A30((acts)->mControl->mMap, &(acts)->mControl->mPosition, (acts)->mControl->xc0_, (acts)->mControl->xb4_);  \
    if (found) {                                                                        \
        fn_7F106FC0(&(acts)->mControl->mGround);                                        \
    }                                                                                   \
    if (!(found & 1)) {                                                                 \
        (acts)->mControl->mGround = -1000000.0f;                                        \
    }                                                                                   \
    if (!(found & 2)) {                                                                 \
        (acts)->mControl->mAbove = 1000000.0f;                                          \
    }

/* He goes along with them, as steep as the ground is between the two. */
static s32 fn_7F159CE4(WatcherActs* acts, s32 frames) {
    Control* control = acts->mControl;
    Control* holder;
    s32 lies;
    s32 found;
    f32 up;
    Vec4 to;
    Vec4 at;

    acts->mBody->mFlags |= 1;
    fn_7F159A6C(acts, &to);
    lies = 0;
    if (acts->mNumbers[0] == 0xD8 || acts->mNumbers[0] == 0xDA || acts->mNumbers[0] == 0xDC) {
        lies = 1;
    } else if (acts->mNumbers[0] == 0xD7 || acts->mNumbers[0] == 0xDB) {
        lies = 2;
    }
    if (frames >= 0) {
        if (acts->mNumbers[0] == 0xD8 || acts->mNumbers[0] == 0xDC) {
            acts->mControl->mTurn.y = acts->mControl->mRotation.y = HOLDER(acts)->mRotation.y + 0x800;
        } else if (acts->mNumbers[0] == 0xD0 || acts->mNumbers[0] == 0xD7 || acts->mNumbers[0] == 0xD3 || acts->mNumbers[0] == 0xDB) {
            acts->mControl->mTurn.y = acts->mControl->mRotation.y = HOLDER(acts)->mRotation.y;
        }
    }
    if (frames < 0) {
        frames = 0;
    }
    at.x = EaseFIn(acts->mControl->mPosition.x, to.x, frames);
    at.z = EaseFIn(acts->mControl->mPosition.z, to.z, frames);
    acts->mControl->mStep.x += at.x - acts->mControl->mPosition.x;
    acts->mControl->mStep.z += at.z - acts->mControl->mPosition.z;
    if (acts->mControl->mFlags & 2) {
        holder = HOLDER(acts);
        up = fn_7F1736F0(&control->mPosition, control->mMap, control->xc0_, control->xb4_) - holder->mGround;
        if (up > 0.0f) {
            if (up > 450.0f) {
                up = 450.0f;
            }
            switch (lies) {
            case 0:
                to.y += up / 2.0f;
                control->mTurn.x = (s32)(-384.0f * (up / 450.0f));
                break;
            case 1:
                to.y += up / 2.0f;
                control->mTurn.x = (s32)(384.0f * (up / 450.0f));
                break;
            default:
                to.y += up;
                control->mTurn.x = (s32)(2.0f * (-384.0f * (up / 450.0f)));
                break;
            }
        } else {
            control->mRotation.x = (s32)EaseFIn(control->mRotation.x, 0.0f, frames);
        }
        at.y = EaseFIn(acts->mControl->mPosition.y, to.y, frames);
        if (fn_7F10B744(acts->mControl->mMap, &at, &acts->mControl->mPosition, 0xF, 0x20, 0x20)) {
            fn_7F1597E4(acts);
            return 1;
        }
        acts->mControl->mPosition.y = at.y;
        FIND_GROUND(acts);
    }
    return 0;
}

/* 1: he is about to wake up while he is dragged. Who was stunned and sleeps sleeps on. */
static s32 fn_7F15A078(WatcherActs* acts) {
    if (acts->xf08_ < 0) {
        if (acts->mOut != 0) {
            fn_7F12A928(acts, 0, 0x40000000);
        }
    } else if (acts->mSleepTime < 30) {
        if (acts->mOut == 1 && acts->mWake < 0) {
            acts->mSleepTime = acts->mTraits & kTraitD ? 300 : lbl_80571110;
            fn_7F12ED30(acts, 2, 2);
            acts->mFace->mStars = 5;
        } else {
            acts->mTouch.mOther->xc_ |= kHeldEnds;
            acts->mTouch.mOther = NULL;
            acts->mTouch.xc_ &= ~kHeldEnds;
            fn_7F11599C(acts, fn_7F15B4DC);
            return 1;
        }
    }
    return 0;
}

static Vec4 sAhead = {0.0f, 0.0f, 100.0f, 0.0f};

/* 1: his belly points up. */
static s32 fn_7F15A16C(WatcherActs* acts) {
    Matrix matrix;
    Matrix* part = &acts->mBody->mObject->mParts[0].mMatrix;

    TransformSet(part);
    TransformMove(&sAhead);
    TransformGet2(&matrix);
    if (matrix.mRow[3].y > part->mRow[3].y) {
        return 1;
    }
    return 0;
}

/* Tells an actor of his where he was hit. */
void fn_7F15A1CC(WatcherActs* acts) {
    s32 part;

    if (acts->mTraits & kTraitA) {
        part = acts->mHitPart;
        if (part < 0) {
            part = 0;
        }
        if (part > 20) {
            part = 20;
        }
        ShieldStain(acts->x118c_, part);
    }
}

/* He forgets what hit him. */
void fn_7F15A218(WatcherActs* acts) {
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

/* Whoever holds him lets go, */
void fn_7F15A298(WatcherActs* acts) {
    if (acts->mTouch.mOther != NULL) {
        acts->mTouch.mOther->xc_ |= kHeldEnds;
        acts->mTouch.mOther = NULL;
    }
    acts->mTouch.xc_ = 0;
}

void fn_7F15A2C4(WatcherActs* acts) {
    acts->mTouch.xc_ &= 0x100000;
}

/* and one flag stays. */
void fn_7F15A2D4(WatcherActs* acts) {
    if (acts->mTouch.mOther != NULL) {
        acts->mTouch.mOther->xc_ |= kHeldEnds;
        acts->mTouch.mOther = NULL;
    }
    fn_7F15A2C4(acts);
}

void fn_7F15A314(WatcherActs* acts) {
    fn_7F15A218(acts);
    fn_7F15A298(acts);
}

void fn_7F15A348(WatcherActs* acts) {
    fn_7F15A218(acts);
    fn_7F15A2D4(acts);
}

static void fn_7F15A37C(WatcherActs* acts) {
    fn_7F15A218(acts);
    if (acts->mTouch.mOther != NULL) {
        acts->mTouch.mOther->xc_ |= kHeldEnds;
        acts->mTouch.mOther = NULL;
        acts->mTouch.xc_ = 0;
    }
}

/* Which one was hit, -1: none; clears the ones before it. */
s32 fn_7F15A3CC(Target* targets, s32 count) {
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

/* An arrow of the tranquilizer gun: he sleeps longer. */
static void fn_7F15A428(WatcherActs* acts, Target* target) {
    s32 time;

    if (acts->mOut == 1) {
        acts->mSleepTime = 29;
        acts->mWake = -1;
    } else {
        time = acts->mTraits & kTraitD ? 300 : acts->mSleepTime + lbl_80571110 / 2;
        acts->mSleepTime = time > lbl_80571110 ? lbl_80571110 : time;
    }
    fn_7F12BFFC(acts->mBody, acts->mHitPart, &acts->mHitTarget->x80_);
    acts->mFlags |= 0x800;
    acts->mFlags |= 0x4000000;
    lbl_80556CAC |= 0x10;
}

/* What he does after the hit. */
#define FALLS(acts)                                                                     \
    fn_7F115CE4(acts, 0x800);                                                           \
    fn_7F11599C(acts, fn_7F15E7CC);                                                     \
    return 1

/* The part that was hit, and the kinds that all of them take alike. */
#define HIT_IN_PART(list, targets, count)                                               \
    target = targets;                                                                   \
    place = lbl_7F47C448.mLists[list];                                                  \
    n = fn_7F15A3CC(target, count);                                                     \
    if (n >= 0) {                                                                       \
        target += n;                                                                    \
        place += n;                                                                     \
        kind = target->mKind;                                                           \
        acts->mHitKind = kind;                                                          \
        acts->mHitPart = place->mPart;                                                  \
        target->mKind = 0;                                                              \
        acts->mHitTarget = target;                                                      \
        fn_7F15A37C(acts);                                                              \
        KINDS_WITHOUT_FALL(target)

#define KINDS_WITHOUT_FALL(target)                                                      \
        if (kind & 2) {                                                                 \
            fn_7F15A428(acts, target);                                                  \
            SoundPlayAt(0x86, &acts->mControl->mPosition, 1);                           \
            return 0;                                                                   \
        }

#define KIND_THAT_JERKS                                                                 \
        if (kind & 0x80000000000LL) {                                                   \
            acts->mFlags |= 0x8000000800LL;                                             \
            acts->mJerk = 6;                                                            \
            return 0;                                                                   \
        }

#define BULLET_MARK(acts)                                                               \
    fn_7F15932C(acts, 0, 1);                                                            \
    fn_7F2D8350((acts)->mScars, (acts)->mHitPart, &(acts)->mHitTarget->x80_, 90.0f)

/* What the hits do to him while he lies there. 1: he does something else now. */
s32 fn_7F15A4F8(WatcherActs* acts) {
    Target* target;
    HitPlace* place;
    s32 n;
    u64 kind;

    target = acts->mTargets2;
    place = lbl_7F47C448.mLists[1];
    if (fn_7F158D8C(acts)) {
        acts->mLife = 0;
        acts->mMotion = 0x73;
        FALLS(acts);
    }
    n = fn_7F15A3CC(target, 3);
    if (n >= 0) {
        place += n;
        target += n;
        kind = target->mKind;
        acts->mHitKind = kind;
        acts->mHitPart = place->mPart;
        target->mKind = 0;
        acts->mHitTarget = target;
        fn_7F15A37C(acts);
        KINDS_WITHOUT_FALL(target)
        KIND_THAT_JERKS
        if (kind & BULLET_KINDS) {
            acts->xf14_[1]++;
            acts->mLife = 0;
            BULLET_MARK(acts);
        }
        acts->mMotion = place->mMotion;
        FALLS(acts);
    }
    HIT_IN_PART(2, acts->mTargets3, 8)
        KIND_THAT_JERKS
        if (kind & BULLET_KINDS) {
            acts->xf14_[2]++;
            acts->mLife -= 500;
            BULLET_MARK(acts);
            acts->mMotion = place->mMotion;
            if (n == 4 || n == 5) {
                acts->xf0e_ |= kHurtLeg1;
                if (acts->xf0e_ & kHurtLeg2) {
                    acts->mLife = 0;
                }
                acts->mMotion = 0xB1;
            }
            if (n == 6 || n == 7) {
                acts->xf0e_ |= kHurtLeg2;
                if (acts->xf0e_ & kHurtLeg1) {
                    acts->mLife = 0;
                }
                acts->mMotion = 0xB1;
            }
            if (n == 0 || n == 1) {
                acts->xf0e_ |= kHurtArm1;
                if (acts->xf0e_ & kHurtArm2) {
                    acts->mLife = 0;
                }
                acts->mMotion = 0x7D;
            }
            if (n == 2 || n == 3) {
                acts->xf0e_ |= kHurtArm2;
                if (acts->xf0e_ & kHurtArm1) {
                    acts->mLife = 0;
                }
                acts->mMotion = 0x7D;
            }
            FALLS(acts);
        }
        acts->mMotion = 0x7D;
        FALLS(acts);
    }
    HIT_IN_PART(3, acts->mTargets4, 1)
        KIND_THAT_JERKS
        if (kind & BULLET_KINDS) {
            acts->xf14_[3]++;
            acts->mLife -= 1000;
            BULLET_MARK(acts);
        }
        if (acts->mLife <= 0) {
            acts->mMotion = 0x73;
        } else {
            acts->mMotion = fn_7F1262FC(acts);
        }
        FALLS(acts);
    }
    target = &acts->mTarget;
    if (target->mHit & 1) {
        kind = target->mKind;
        acts->mHitKind = kind;
        acts->mHitPart = 2;
        target->mKind = 0;
        acts->mHitTarget = target;
        fn_7F15A37C(acts);
        KINDS_WITHOUT_FALL(target)
        if (kind & 0x42400000000800LL) {
            return 0;
        }
        KIND_THAT_JERKS
        if (kind & 0x4000) {
            fn_7F115CE4(acts, 0x800);
            if (!(*acts->mWorkFlags1 & 0x100) && acts->mSleepTime > 100) {
                acts->mSleepTime -= 100;
            }
            acts->mJerk = 1;
            return 0;
        }
        if (kind & BULLET_KINDS) {
            acts->xf14_[3]++;
            acts->mLife -= 1000;
            acts->mMotion = acts->mLife <= 0 ? 0x73 : 0x7D;
            BULLET_MARK(acts);
        } else if (kind & 0x430210000800LL) {
            acts->mMotion = 0x7D;
        } else if (kind & 0x400000000000000LL) {
            acts->mLife -= 500;
            acts->mMotion = 0x7D;
            if (!(*acts->mWorkFlags1 & 0x100) && acts->mSleepTime > 1300) {
                acts->mSleepTime -= 1200;
            }
        } else if (kind & 0x1000000000000LL) {
            SoundPlayAt(0x25, &acts->mControl->mPosition, 1);
            acts->mMotion = 0x7D;
            if (kind & 0x1000000000000000LL) {
                if (!(*acts->mWorkFlags1 & 0x100) && acts->mSleepTime > 100) {
                    acts->mSleepTime = 100;
                }
            }
        } else if (kind & 0x203E0) {
            acts->mMotion = 0x7D;
            acts->mLife -= 3000;
        } else {
            acts->mMotion = 0x7D;
        }
        FALLS(acts);
    }
    if (acts->mTouch.mOther != NULL) {
        fn_7F15A218(acts);
        acts->mFlags |= 0x800;
        fn_7F11599C(acts, fn_7F15AEA0);
        return 1;
    }
    return 0;
}

#define HELD_FLAGS(acts)                                                                \
    if ((acts)->mTouch.xc_ & kHeldFront) {                                              \
        fn_7F115CE4(acts, 0x20000);                                                     \
    } else {                                                                            \
        fn_7F115CE4(acts, 0x10000);                                                     \
    }

/* Snake takes hold of him who lies there, */
static void fn_7F15AEA0(WatcherActs* acts, s32 time) {
    Vec4 way;
    s32 yaw, frames;

    fn_7F115CE4(acts, 0x87C00);
    if (acts->mTraits & kTraitD) {
        acts->mSleepTime = 0;
    }
    if (acts->mObey(acts) > 0) {
        return;
    }
    HELD_FLAGS(acts);
    if (time == 0) {
        PSVEC4Subtract(&HOLDER(acts)->mPosition, &acts->mControl->mPosition, &way);
        yaw = fn_7F174188(&way);
        if (acts->mLies == kLiesOnBack) {
            if (acts->mTouch.xc_ & kHeldFront) {
                fn_7F115B94(acts, 0, 0xD2, 0, ALL_BONES, 300);
                acts->mControl->mTurn.y = yaw + 0x800;
                acts->mHeldTime = 50;
            } else {
                fn_7F115B94(acts, 0, 0xDA, 0, ALL_BONES, 300);
                acts->mControl->mTurn.y = yaw;
                acts->mHeldTime = 50;
            }
        } else if (acts->mLies == kLiesSits) {
            if (acts->mTouch.xc_ & kHeldFront) {
                fn_7F115B94(acts, 0, 0xD2, 0, ALL_BONES, 300);
                acts->mControl->mTurn.y = yaw + 0x800;
                acts->mHeldTime = 50;
            } else {
                fn_7F115B94(acts, 0, 0xDA, 0, ALL_BONES, 300);
                acts->mControl->mTurn.y = yaw;
                acts->mHeldTime = 50;
            }
        } else {
            if (acts->mTouch.xc_ & kHeldFront) {
                fn_7F115B94(acts, 0, 0xD1, 0, ALL_BONES, 300);
                acts->mControl->mTurn.y = yaw;
                acts->mHeldTime = 90;
            } else {
                fn_7F115B94(acts, 0, 0xD9, 0, ALL_BONES, 300);
                acts->mControl->mTurn.y = yaw + 0x800;
                acts->mHeldTime = 50;
            }
        }
        fn_7F159128(acts);
    }
    if (fn_7F159864(acts)) {
        return;
    }
    if (time < 16) {
        if (fn_7F159BC8(acts, 16 - time)) {
            return;
        }
    } else {
        frames = fn_7F1738EC(acts->mBody->mMotion->mLayers);
        if (fn_7F159CE4(acts, frames)) {
            return;
        }
    }
    if (time > acts->mHeldTime) {
        fn_7F115CE4(acts, 0x400000);
    }
    fn_7F115CE4(acts, 0x100000);
    if (MOTION_ENDED(acts)) {
        fn_7F11599C(acts, fn_7F15B1A4);
    }
}

/* holds him, */
static void fn_7F15B1A4(WatcherActs* acts, s32 time) {
    fn_7F115CE4(acts, 0x87C00);
    fn_7F115D00(acts, 8);
    if (acts->mObey(acts) > 0) {
        return;
    }
    HELD_FLAGS(acts);
    if (time == 0) {
        if (acts->mTouch.xc_ & kHeldFront) {
            fn_7F115B94(acts, 0, 0xD0, 0, ALL_BONES, 40);
        } else if (acts->mLies == kLiesOnBack || acts->mLies == kLiesSits) {
            fn_7F115B94(acts, 0, 0xD8, 0, ALL_BONES, 40);
        } else {
            fn_7F115B94(acts, 0, 0xD7, 0, ALL_BONES, 40);
        }
    }
    if (fn_7F15A078(acts)) {
        return;
    }
    if (fn_7F159864(acts)) {
        return;
    }
    if (time == 0) {
        if (fn_7F159CE4(acts, -1)) {
            return;
        }
    } else {
        if (fn_7F159CE4(acts, 0)) {
            return;
        }
    }
    fn_7F115CE4(acts, 0x400000);
    if (acts->mTouch.xc_ & kHeldPulled) {
        fn_7F11599C(acts, fn_7F15B350);
    }
}

/* and drags him. */
static void fn_7F15B350(WatcherActs* acts, s32 time) {
    fn_7F115CE4(acts, 0x87C00);
    fn_7F115D00(acts, 8);
    HELD_FLAGS(acts);
    if (acts->mObey(acts) > 0) {
        return;
    }
    if (time == 0) {
        if (acts->mTouch.xc_ & kHeldFront) {
            fn_7F115B94(acts, 0, 0xD3, 0, ALL_BONES, 40);
        } else if (acts->mLies == kLiesOnBack || acts->mLies == kLiesSits) {
            fn_7F115B94(acts, 0, 0xDC, 0, ALL_BONES, 40);
        } else {
            fn_7F115B94(acts, 0, 0xDB, 0, ALL_BONES, 40);
        }
    }
    if (fn_7F15A078(acts)) {
        return;
    }
    if (fn_7F159864(acts)) {
        return;
    }
    if (fn_7F159CE4(acts, 0)) {
        return;
    }
    if (!(acts->mTouch.xc_ & kHeldPulled)) {
        fn_7F11599C(acts, fn_7F15B1A4);
    }
    fn_7F115CE4(acts, 0x400000);
}

/* How he lies from now on. */
#define NOTE_HOW_HE_LIES(acts)                                                          \
    if (fn_7F15A16C(acts)) {                                                            \
        (acts)->mTouch.xc_ = 4;                                                         \
        (acts)->mLies = kLiesOnBack;                                                    \
    } else {                                                                            \
        (acts)->mTouch.xc_ = 2;                                                         \
        (acts)->mLies = kLiesFaceDown;                                                  \
    }

/* He dies when he is hurt too much to wake up, or sleeps on; the last case: he wakes up. */
#define WHEN_HE_WAKES(acts)                                                             \
    if ((acts)->xf08_ < 0) {                                                            \
        (acts)->mLife = 0;                                                              \
        (acts)->xf4c_ = 1;                                                              \
        fn_7F11599C(acts, fn_7F15EF6C);                                                 \
    } else if ((acts)->mOut == 1 && (acts)->mWake < 0) {                                \
        (acts)->mSleepTime = (acts)->mTraits & kTraitD ? 300 : lbl_80571110;            \
        fn_7F12ED30(acts, 2, 2);                                                        \
        fn_7F11599C(acts, fn_7F15EA74);                                                 \
        (acts)->mFace->mStars = 5;                                                      \
    } else if (((acts)->xf0e_ & kHurtLegs) == kHurtLegs) {                              \
        (acts)->mLife = 0;                                                              \
        (acts)->xf4c_ = 1;                                                              \
        fn_7F11599C(acts, fn_7F15EF6C);                                                 \
    } else

/* He is dropped, */
static void fn_7F15B4DC(WatcherActs* acts, s32 time) {
    fn_7F115CE4(acts, 0x85C00);
    fn_7F115CE4(acts, 0x8000);
    fn_7F115D00(acts, 0x400);
    if (time < 4) {
        fn_7F115CE4(acts, 0x2000);
    }
    if (acts->mObey(acts) > 0) {
        return;
    }
    if (time == 0) {
        if (acts->mTouch.xc_ & kHeldFront) {
            fn_7F115B94(acts, 0, 0xCF, 0, ALL_BONES, 40);
        } else if (acts->mLies == kLiesOnBack || acts->mLies == kLiesSits) {
            fn_7F115B94(acts, 0, 0xD6, 0, ALL_BONES, 40);
        } else {
            fn_7F115B94(acts, 0, 0xD5, 0, ALL_BONES, 40);
        }
        fn_7F110BF4(acts->mBody->mMotion, 10.0f);
    }
    if (HEIGHT(acts) < 500.0f) {
        fn_7F1590E8(acts);
    }
    if (time == 15) {
        fn_7F14B18C(&acts->mPocket, &acts->mControl->mPosition, *acts->mWorkFlags1, acts->mTouch.xc_ & kHeldFront ? 1.0f : 2.0f);
    }
    if (fn_7F158D8C(acts)) {
        acts->mLife = 0;
        fn_7F11599C(acts, fn_7F15E1C4);
        return;
    }
    if (MOTION_ENDED(acts)) {
        if (!(*acts->mWorkFlags1 & 0x100) && acts->mSleepTime > 1300) {
            acts->mSleepTime -= 1200;
        }
        NOTE_HOW_HE_LIES(acts);
        if (acts->mSleepTime < 30) {
            WHEN_HE_WAKES(acts) {
                fn_7F115CE4(acts, 0x800);
                acts->mSleepTime = 30;
                fn_7F11599C(acts, fn_7F15F3E8);
                if ((acts->mTraits & kTraitD) && acts->mTag >= 0 && !acts->mTagPocket.mCount) {
                    fn_7F14B02C(&acts->mTagPocket, &acts->mControl->mPosition, 0, acts->mTag, 1.0f);
                }
            }
        } else {
            fn_7F11599C(acts, fn_7F15EA74);
        }
    }
}

/* or laid down somewhere: */
static void fn_7F15B86C(WatcherActs* acts, s32 time) {
    s32 isDead, frames;

    fn_7F115CE4(acts, 0x8000000087C00LL);
    fn_7F115CE4(acts, 0xC00000);
    if (time == 0) {
        if (acts->mTouch.xc_ & kHeldFront) {
            fn_7F115B94(acts, 0, 0xDD, 0, ALL_BONES, 40);
        } else if (acts->mLies == kLiesOnBack || acts->mLies == kLiesSits) {
            fn_7F115B94(acts, 0, 0xE3, 0, ALL_BONES, 40);
        } else {
            fn_7F115B94(acts, 0, 0xE4, 0, ALL_BONES, 40);
        }
        fn_7F159128(acts);
    }
    if (!(acts->mTouch.xc_ & kHeldLaidDown)) {
        fn_7F11599C(acts, fn_7F15BC40);
        return;
    }
    isDead = *acts->mWorkFlags2 & 0x1000;
    if (isDead) {
        if (acts->mNumbers[0] == 0xDD) {
            if (time > 74) {
                fn_7F11599C(acts, fn_7F15BA68);
            }
        } else if (acts->mNumbers[0] == 0xE3) {
            if (time > 130) {
                fn_7F11599C(acts, fn_7F15BA68);
            }
        } else if (acts->mNumbers[0] == 0xE4) {
            if (time > 138) {
                fn_7F11599C(acts, fn_7F15BA68);
            }
        }
        return;
    }
    if (acts->mTouch.xc_ & kHeldFront) {
        frames = 120;
    } else {
        frames = acts->mLies == kLiesOnBack ? 170 : 185;
    }
    if (time > frames && !isDead) {
        fn_7F115CE4(acts, 0x10000000);
    }
    if (MOTION_ENDED(acts)) {
        fn_7F11599C(acts, fn_7F15BB28);
    }
}

/* he slides in, */
static void fn_7F15BA68(WatcherActs* acts, s32 time) {
    fn_7F115CE4(acts, 0x8000000087C00LL);
    fn_7F115CE4(acts, 0xC00000);
    if (time == 0) {
        fn_7F115B94(acts, 0, 0xDE, 0, ALL_BONES, 40);
    }
    if (!(acts->mTouch.xc_ & kHeldLaidDown)) {
        fn_7F11599C(acts, fn_7F15BC40);
    } else if (MOTION_ENDED(acts)) {
        fn_7F11599C(acts, fn_7F15BB28);
    }
}

/* stays there, */
void fn_7F15BB28(WatcherActs* acts, s32 time) {
    fn_7F115CE4(acts, 0x8000000085C00LL);
    fn_7F115CE4(acts, 0xC00000);
    if (!(*acts->mWorkFlags2 & 0x1000)) {
        fn_7F115CE4(acts, 0x10000000);
    }
    acts->mControl->mStep = lbl_7F493220;
    if (time == 0) {
        if (*acts->mWorkFlags2 & 0x1000) {
            fn_7F115B94(acts, 0, 0xDF, 0, ALL_BONES, 0);
        } else {
            fn_7F115B94(acts, 0, 0xE1, 0, ALL_BONES, 0);
        }
    }
    if (!(acts->mTouch.xc_ & kHeldLaidDown)) {
        fn_7F11599C(acts, fn_7F15BC40);
    }
}

/* and falls out again. */
static void fn_7F15BC40(WatcherActs* acts, s32 time) {
    fn_7F115CE4(acts, 0x8000000085C00LL);
    if (time > 140) {
        fn_7F115CE4(acts, 0x8000);
        fn_7F115CE4(acts, 0xC00000);
    } else {
        fn_7F115CE4(acts, 0xC00000);
    }
    if (time == 0) {
        if (*acts->mWorkFlags2 & 0x1000) {
            fn_7F115B94(acts, 0, 0xE0, 0, ALL_BONES, 40);
        } else {
            fn_7F115B94(acts, 0, 0xE2, 0, ALL_BONES, 40);
        }
    }
    if (HEIGHT(acts) < 500.0f) {
        fn_7F1590E8(acts);
    }
    if (time == 130) {
        fn_7F14B18C(&acts->mPocket, &acts->mControl->mPosition, *acts->mWorkFlags1, acts->mTouch.xc_ & kHeldFront ? 1.0f : 2.0f);
    }
    if (MOTION_ENDED(acts)) {
        NOTE_HOW_HE_LIES(acts);
        if (acts->mSleepTime < 30) {
            WHEN_HE_WAKES(acts) {
                fn_7F115CE4(acts, 0x800);
                acts->mSleepTime = 30;
                fn_7F11599C(acts, fn_7F15F3E8);
            }
        } else {
            fn_7F11599C(acts, fn_7F15EA74);
        }
    }
}

/* He frees himself at once. */
void fn_7F15BEE4(WatcherActs* acts, s32 time) {
    fn_7F115CE4(acts, 0x200000000408LL);
    fn_7F115D00(acts, 0x800);
    if (time == 0) {
        fn_7F125F38(acts, 0, 0x98, 0, ALL_BONES, 40, 3);
        acts->mTouch.mOther->xc_ |= 0x20001;
        acts->mTouch.mOther = NULL;
        fn_7F15A2C4(acts);
    }
    if (acts->mCheck(acts)) {
        return;
    }
    if (acts->mObey(acts)) {
        return;
    }
    if (MOTION_ENDED(acts)) {
        acts->xf4c_ = 1;
        fn_7F11599C(acts, fn_7F1263C4);
    }
}

#define HELD(acts)                                                                      \
    fn_7F115CE4(acts, 0x280000083408LL);                                                \
    fn_7F115CE4(acts, 0x400000);                                                        \
    fn_7F115D00(acts, 4);                                                               \
    fn_7F115D00(acts, 0x800)

/* He is choked, */
void fn_7F15BFDC(WatcherActs* acts, s32 time) {
    s32 sound;

    HELD(acts);
    if (time == 0) {
        fn_7F125F38(acts, 0, 0x7B, 0, ALL_BONES, 40, 3);
        if (acts->mFaint == 1) {
            acts->mFace->mStars = 7;
        }
        acts->mFaint--;
        acts->mHeldTime = 0;
        if (acts->mTraits & kTraitD) {
            sound = 0x74D;
        } else {
            sound = (VOICE(acts) & 3) + 0x114;
        }
        fn_800516D4(0x114, 0x117, 2, 30, 0, 2);
        fn_800516D4(0x74D, 0x74D, 2, 24, 0, 3);
        SoundPlayAt(sound, &acts->mControl->mPosition, 1);
    }
    if (time == 15) {
        if (acts->mFaint > 0) {
            acts->mFace->mStars = 3;
        } else {
            acts->mFace->mStars = 4;
        }
    }
    if (fn_7F159588(acts)) {
        return;
    }
    if (acts->mObey(acts)) {
        return;
    }
    fn_7F1593F8(acts);
    if (MOTION_ENDED(acts)) {
        fn_7F11599C(acts, fn_7F15C190);
    }
}

/* What ends that he is held: he struggles, or after five seconds Snake has to let go. */
#define HELD_FOR_LONG(acts)                                                             \
    if (acts->mHeldTime > 180 && acts->mFaint > 0 && acts->mWake >= 0 && acts->xf08_ >= 0) {        \
        fn_7F11599C(acts, fn_7F15C4F0);                                                 \
        return;                                                                         \
    }                                                                                   \
    if ((acts->mTraits & kTraitD) && (gState->x15d4_ & 0x40)) {                         \
        fn_7F11599C(acts, fn_7F15C4F0);                                                 \
        return;                                                                         \
    }                                                                                   \
    if (acts->mHeldTime == 300) {                                                       \
        acts->mTouch.mOther->xc_ |= kHeldEnds;                                          \
    }

/* held, */
static void fn_7F15C190(WatcherActs* acts, s32 time) {
    HELD(acts);
    if (time == 0) {
        fn_7F125F38(acts, 0, 0x77, 0, ALL_BONES, 40, 3);
    }
    if (fn_7F159588(acts)) {
        return;
    }
    if (acts->mObey(acts)) {
        return;
    }
    fn_7F1593F8(acts);
    HELD_FOR_LONG(acts);
    if (acts->mTouch.xc_ & kHeldPulled) {
        fn_7F11599C(acts, fn_7F15C314);
        return;
    }
    acts->mHeldTime++;
}

/* and pulled along. */
static void fn_7F15C314(WatcherActs* acts, s32 time) {
    s32 found;

    HELD(acts);
    if (time == 0) {
        fn_7F125F38(acts, 0, 0x7C, 0, ALL_BONES, 40, 3);
    }
    if (fn_7F159588(acts)) {
        return;
    }
    if (acts->mObey(acts)) {
        return;
    }
    fn_7F1593F8(acts);
    HELD_FOR_LONG(acts);
    if (!(acts->mTouch.xc_ & kHeldPulled)) {
        fn_7F11599C(acts, fn_7F15C190);
        return;
    }
    FIND_GROUND(acts);
    acts->mHeldTime++;
}

/* He struggles, and gets free after two seconds. */
static void fn_7F15C4F0(WatcherActs* acts, s32 time) {
    HELD(acts);
    if (time == 0) {
        fn_7F125F38(acts, 0, 0x7A, 0, ALL_BONES, 40, 3);
        if (acts->mFiles->mMotions) {
            VibrationStart(NULL, acts->mFiles->mMotions, 0, &acts->mFace->mShakes);
        }
        acts->mFace->mShakes |= 0x100;
    }
    if (fn_7F159588(acts)) {
        acts->mFace->mShakes |= 0x1000;
        return;
    }
    if (acts->mObey(acts)) {
        acts->mFace->mShakes |= 0x1000;
        return;
    }
    fn_7F1593F8(acts);
    if (time == 120 || ((acts->mTraits & kTraitD) && time == 60)) {
        acts->mFace->mShakes |= 0x1000;
        acts->mTouch.mOther->xc_ |= 0x20001;
        acts->mTouch.mOther = NULL;
        fn_7F15A2C4(acts);
        fn_7F115CE4(acts, 0x200000000000LL);
        fn_7F11599C(acts, fn_7F15C67C);
    }
}

#define GETS_FREE(acts, motion)                                                         \
    fn_7F115CE4(acts, 0x83408);                                                         \
    if (time == 0) {                                                                    \
        fn_7F125F38(acts, 0, motion, 0, ALL_BONES, 40, 3);                              \
    }                                                                                   \
    if (time < 30) {                                                                    \
        fn_7F115CE4(acts, 0x200000000000LL);                                            \
    }                                                                                   \
    if (acts->mCheck(acts)) {                                                           \
        acts->mFace->mStars = 1;                                                        \
        return;                                                                         \
    }                                                                                   \
    if (acts->mObey(acts)) {                                                            \
        return;                                                                         \
    }                                                                                   \
    if (fn_7F158D8C(acts)) {                                                            \
        acts->mLife = 0;                                                                \
        fn_7F11599C(acts, fn_7F15E1C4);                                                 \
    } else if (MOTION_ENDED(acts)) {                                                    \
        acts->xf4c_ = 1;                                                                \
        fn_7F11599C(acts, fn_7F1263C4);                                                 \
        acts->mFace->mStars = 1;                                                        \
    }

/* He broke free, */
static void fn_7F15C67C(WatcherActs* acts, s32 time) {
    GETS_FREE(acts, 0x75);
}

/* or was let go while he was well. */
static void fn_7F15C7A8(WatcherActs* acts, s32 time) {
    GETS_FREE(acts, 0x78);
}

/* He sinks down when he is let go stunned, asleep or dead, */
void fn_7F15C8D4(WatcherActs* acts, s32 time) {
    fn_7F115CE4(acts, 0x83C08);
    fn_7F115D00(acts, 0x400);
    fn_7F115D00(acts, 0x800);
    if (time == 0) {
        fn_7F125F38(acts, 0, 0x79, 0, ALL_BONES, 40, 3);
    }
    if (HEIGHT(acts) < 500.0f) {
        fn_7F1590E8(acts);
    }
    if (time > 40) {
        fn_7F115CE4(acts, 0x8000);
        fn_7F115CE4(acts, 4);
    }
    if (time > 127) {
        fn_7F115D00(acts, 0x1000);
        fn_7F15A298(acts);
    }
    if (acts->mObey(acts)) {
        return;
    }
    if (fn_7F158D8C(acts)) {
        acts->mLife = 0;
        fn_7F11599C(acts, fn_7F15E1C4);
    } else if (MOTION_ENDED(acts)) {
        acts->mLies = 1;
        fn_7F11599C(acts, fn_7F15E3E8);
    }
}

/* and falls when his neck is broken. */
static void fn_7F15CA3C(WatcherActs* acts, s32 time) {
    fn_7F115CE4(acts, 0x83C08);
    fn_7F115D00(acts, 0x400);
    fn_7F115D00(acts, 0x800);
    if (time == 0) {
        fn_7F125F38(acts, 0, 0x76, 0, ALL_BONES, 40, 3);
        acts->mLife = 0;
        acts->mFace->mStars = 4;
        SAY(acts, 0x118);
        acts->mHitKind = 0x800800000LL;
    }
    if (time > 110) {
        fn_7F115D00(acts, 0x1000);
        fn_7F15A298(acts);
    }
    if (HEIGHT(acts) < 500.0f) {
        fn_7F1590E8(acts);
    }
    if (time > 80) {
        fn_7F115CE4(acts, 0x8000);
    }
    if (MOTION_ENDED(acts)) {
        if (fn_7F158D8C(acts)) {
            acts->mLife = 0;
            fn_7F11599C(acts, fn_7F15E1C4);
        } else {
            acts->mLies = 1;
            acts->xf4c_ = 1;
            fn_7F11599C(acts, fn_7F15EF6C);
        }
    }
}

/* Snake throws him. */
void fn_7F15CBD0(WatcherActs* acts, s32 time) {
    s32 number;

    fn_7F115CE4(acts, 0x81C0C);
    fn_7F115D00(acts, 0x400);
    fn_7F115D00(acts, 0x800);
    if (HEIGHT(acts) < 500.0f) {
        fn_7F1590E8(acts);
    }
    if (time > 50) {
        fn_7F115CE4(acts, 0x8000);
    }
    if (time == 0) {
        fn_7F115B94(acts, 0, 0x7F, 0, ALL_BONES, 40);
        acts->mControl->mTurn.y = HOLDER(acts)->mRotation.y;
        acts->mFaint -= 5;
        acts->mFace->mStars = 3;
    }
    if (time > 40 && time < 50) {
        fn_7F12AD6C(&acts->mPunch, &acts->mPunchDamage, acts->mBody, acts->mControl, 1);
    }
    if (time == 50) {
        SAY_AS(acts, 0x104, 0x74C);
    }
    if (fn_7F158D8C(acts)) {
        acts->mLife = 0;
        fn_7F11599C(acts, fn_7F15E1C4);
        return;
    }
    if (time > 50) {
        fn_7F115D00(acts, 0x1000);
        fn_7F15A298(acts);
    }
    if (MOTION_ENDED(acts)) {
        acts->mTouch.mOther = NULL;
        fn_7F15A2C4(acts);
        acts->mLies = 1;
        fn_7F11599C(acts, fn_7F15E3E8);
        if (acts->mFaint <= 0) {
            SAY_AS(acts, 0x120, 0x74E);
        }
    }
}

/* He falls down asleep: mMotion is one of two. */
void fn_7F15CE04(WatcherActs* acts, s32 time) {
    s32 number;

    fn_7F115CE4(acts, 0x3000000001C00LL);
    fn_7F115D00(acts, 0x400);
    if (time > 60) {
        if (HEIGHT(acts) < 500.0f) {
            fn_7F1590E8(acts);
        }
        if (HEIGHT(acts) < 500.0f) {
            fn_7F115CE4(acts, 0x8000);
        }
    }
    switch (acts->mMotion) {
    case 0x8E:
        if (time > 90) {
            fn_7F115CE4(acts, 0x80000);
        }
        if (time > 115) {
            fn_7F115D00(acts, 0x1000);
            fn_7F15A298(acts);
        }
        break;
    case 0x8D:
        if (time > 190) {
            fn_7F115CE4(acts, 0x80000);
        }
        if (time > 98) {
            fn_7F115D00(acts, 0x1000);
            fn_7F15A298(acts);
        }
        break;
    }
    if (time == 0) {
        if (acts->mMotion == 0x8E) {
            fn_7F115B94(acts, 0, acts->mMotion, 0, ALL_BONES, 40);
        } else {
            fn_7F125F38(acts, 0, acts->mMotion, 0, ALL_BONES, 40, 3);
        }
        acts->mFace->mStars = 3;
        SAY_AS(acts, 0x120, 0x74E);
    }
    switch (acts->mMotion) {
    case 0x8E:
        if (time > 100) {
            fn_7F173BCC(acts->mControl, acts->mControl->mTurn.y);
        }
        break;
    }
    if (fn_7F158D8C(acts)) {
        acts->mLife = 0;
        fn_7F11599C(acts, fn_7F15E1C4);
    } else if (MOTION_ENDED(acts)) {
        acts->mFaint = 0;
        fn_7F11599C(acts, fn_7F15E3E8);
    }
}

/* When he has fallen: some of his wounds are gone, and he groans (a guess). */
#define HAS_FALLEN(acts)                                                                \
    if (acts->mTraits & kTraitA) {                                                      \
        fn_7F12C108(acts, kHurtLegs);                                                   \
    }                                                                                   \
    if (acts->mTraits & 0x40000) {                                                      \
        fn_7F12C0EC(acts);                                                              \
    }                                                                                   \
    fn_7F11599C(acts, fn_7F15E3E8);                                                     \
    if (acts->mFaint <= 0) {                                                            \
        SAY_AS(acts, 0x120, 0x74E);                                                     \
    }

/* Falls. */
void fn_7F15D05C(WatcherActs* acts, s32 time) {
    s32 yaw;
    s32 number;
    f32 height;

    fn_7F115CE4(acts, 0x8140C);
    fn_7F115D00(acts, 0x400);
    fn_7F115CE4(acts, 0x800);
    if (time < 30) {
        fn_7F115D00(acts, 0x800);
    }
    height = HEIGHT(acts);
    if (height < 500.0f) {
        fn_7F1590E8(acts);
        fn_7F115D00(acts, 0x1000);
        fn_7F15A298(acts);
    } else if (acts->mMotion == 0xAA && height > 800.0f && acts->mLife <= 0 && fn_7F158E24(acts)) {
        fn_7F11599C(acts, fn_7F15DE88);
        if (acts->mLife <= 0) {
            if (acts->mTraits & kTraitD) {
                number = 0x753;
            } else {
                number = (VOICE(acts) & 3) + 0x10C;
            }
            SoundPlayAt(number, &acts->mControl->mPosition, 1);
        }
        return;
    }
    if (fn_7F158A98(acts)) {
        fn_7F11599C(acts, fn_7F15DA00);
        return;
    }
    if (fn_7F158C28(acts)) {
        fn_7F11599C(acts, fn_7F15DB24);
        return;
    }
    if (fn_7F158D8C(acts)) {
        acts->mLife = 0;
        fn_7F11599C(acts, fn_7F15E1C4);
        return;
    }
    if (time == 0) {
        if (acts->mMotion == 0x7D || acts->mMotion == 0xB1) {
            fn_7F115B94(acts, 0, acts->mMotion, 0, ALL_BONES, 40);
        } else {
            fn_7F125F38(acts, 0, acts->mMotion, 0, ALL_BONES, 40, 3);
        }
        acts->mFace->mStars = 3;
        switch (acts->mMotion) {
        case 0x73:
            acts->mHeldTime = 30;
            break;
        case 0x72:
            acts->mHeldTime = 160;
            break;
        }
        if (acts->mLife > 0) {
            SAY_AS(acts, 0x114, 0x74D);
        } else {
            SAY_AS(acts, 0x10C, 0x753);
        }
    }
    if (HEIGHT(acts) < 500.0f) {
        fn_7F115CE4(acts, 0x8000);
    }
    switch (acts->mMotion) {
    case 0x73:
        if (time > 10) {
            yaw = fn_7F173BCC(acts->mControl, acts->mControl->mTurn.y);
            if (yaw > 0) {
                acts->mControl->mTurn.y = yaw;
            }
        }
        break;
    case 0x72:
        if (time > 100) {
            yaw = fn_7F173BCC(acts->mControl, acts->mControl->mTurn.y);
            if (yaw > 0) {
                acts->mControl->mTurn.y = yaw;
            }
        }
        break;
    }
    if (MOTION_ENDED(acts)) {
        HAS_FALLEN(acts);
    }
}

/* Is thrown down by a blow or a blast. */
void fn_7F15D470(WatcherActs* acts, s32 time) {
    s32 number;

    fn_7F115CE4(acts, 0x81C0C);
    fn_7F115D00(acts, 0x400);
    if (time < 30) {
        fn_7F115D00(acts, 0x800);
    }
    if (HEIGHT(acts) < 500.0f) {
        fn_7F1590E8(acts);
    }
    if (HEIGHT(acts) < 500.0f) {
        fn_7F115CE4(acts, 0x8000);
        fn_7F115D00(acts, 0x1000);
        fn_7F15A298(acts);
    }
    if (time == 0) {
        fn_7F115C24(acts, 0, acts->mMotion, 0, ALL_BONES, 40);
        acts->mControl->mTurn.y = VecYaw(&acts->mHitTarget->mDamage->x00_);
        if (acts->mMotion == 0x7E || acts->mMotion == 0x8F || acts->mMotion == 0x80) {
            acts->mControl->mTurn.y += 0x800;
            acts->mControl->mRotation.y = acts->mControl->mTurn.y;
        }
        if (time < 30) {
            fn_7F115CE4(acts, 0x40000000000000LL);
        }
        acts->mFace->mStars = 3;
        if (acts->mMotion == 0x8F || acts->mMotion == 0x90) {
            fn_7F159064(acts);
        }
        if (acts->mLife > 0) {
            SAY_AS(acts, 0x104, 0x752);
        } else {
            SAY_AS(acts, 0x10C, 0x74C);
        }
        NoiseMake(8, &acts->mControl->mPosition, acts->mControl->mMapBit);
    }
    switch (acts->mMotion) {
    case 0x80:
        if (time < 14) {
            fn_7F115CE4(acts, 0x1000000000LL);
        }
        if (time > 10 && time < 30) {
            fn_7F12AD6C(&acts->mPunch, &acts->mPunchDamage, acts->mBody, acts->mControl, 1);
        }
        break;
    }
    if (fn_7F158A98(acts)) {
        fn_7F11599C(acts, fn_7F15DA00);
        return;
    }
    if (time < 15 && fn_7F158FE0(acts)) {
        fn_7F11599C(acts, fn_7F15D7FC);
        return;
    }
    if (fn_7F158D8C(acts)) {
        acts->mLife = 0;
        fn_7F11599C(acts, fn_7F15E1C4);
    }
    if (MOTION_ENDED(acts)) {
        HAS_FALLEN(acts);
    }
}

/* His back hits a wall, */
static void fn_7F15D7FC(WatcherActs* acts, s32 time) {
    fn_7F115CE4(acts, 0x81C0C);
    fn_7F115D00(acts, 0x800);
    if (time > 2) {
        fn_7F115D00(acts, 0x1000);
        fn_7F15A298(acts);
    }
    if (time == 0) {
        fn_7F115C24(acts, 0, 0x83, 0, ALL_BONES, 40);
        acts->mBody->mMotion->x5c_ = 0;
    }
    if (fn_7F158D8C(acts)) {
        acts->mLife = 0;
    }
    if (MOTION_ENDED(acts)) {
        fn_7F11599C(acts, fn_7F15D8DC);
    }
}

/* and he sinks down on it. */
static void fn_7F15D8DC(WatcherActs* acts, s32 time) {
    s32 number;

    fn_7F115CE4(acts, 0x81C0C);
    if (time < 30) {
        fn_7F115D00(acts, 0x800);
    }
    if (time == 0) {
        fn_7F115B94(acts, 0, 0x81, 0, ALL_BONES, 40);
    }
    if (fn_7F158D8C(acts)) {
        acts->mLife = 0;
        fn_7F11599C(acts, fn_7F15E1C4);
        return;
    }
    if (MOTION_ENDED(acts)) {
        acts->mLies = 2;
        fn_7F11599C(acts, fn_7F15E3E8);
        if (acts->mFaint <= 0) {
            SAY_AS(acts, 0x120, 0x74E);
        }
    }
}

#define GOES_OVER(acts, back, front)                                                    \
    fn_7F115CE4(acts, 0x881C0C);                                                        \
    fn_7F115CE4(acts, 0xC00000);                                                        \
    fn_7F115D00(acts, 0x40);                                                            \
    if (time < 30) {                                                                    \
        fn_7F115D00(acts, 0x800);                                                       \
    }                                                                                   \
    if (time == 0) {                                                                    \
        if (acts->mLies == 1) {                                                         \
            fn_7F115C24(acts, 0, back, 0, ALL_BONES, 40);                               \
        } else {                                                                        \
            fn_7F115C24(acts, 0, front, 0, ALL_BONES, 40);                              \
        }                                                                               \
        acts->mControl->mStep.y = 0.0f;                                                 \
        acts->mControl->mOnGround &= ~1;                                                \
        acts->mBody->mMotion->x5c_ = 0;                                                 \
    }                                                                                   \
    if (MOTION_ENDED(acts)) {                                                           \
        fn_7F11599C(acts, fn_7F15DC48);                                                 \
    }

/* He goes over a low wall that he touches, */
void fn_7F15DA00(WatcherActs* acts, s32 time) {
    GOES_OVER(acts, 0x9D, 0x8C);
}

/* or over one near him, */
static void fn_7F15DB24(WatcherActs* acts, s32 time) {
    GOES_OVER(acts, 0xA7, 0xA6);
}

/* falls through the air until he is on the ground, */
static void fn_7F15DC48(WatcherActs* acts, s32 time) {
    fn_7F115CE4(acts, 0x81C0C);
    fn_7F115D00(acts, 0x40);
    fn_7F115D00(acts, 0x400);
    if (time == 0) {
        if (acts->mLies == 1) {
            fn_7F115C24(acts, 0, 0x9B, 0, ALL_BONES, 0);
        } else {
            fn_7F115C24(acts, 0, 0x8B, 0, ALL_BONES, 0);
        }
        acts->mControl->mFlags |= 0x80;
        SAY(acts, 0x108);
    }
    if (time > 4) {
        fn_7F12AD6C(&acts->mPunch, &acts->mPunchDamage, acts->mBody, acts->mControl, 2);
    }
    if (acts->mControl->mOnGround & 1) {
        fn_7F11599C(acts, fn_7F15DD78);
    }
}

/* and is dead there. */
static void fn_7F15DD78(WatcherActs* acts, s32 time) {
    fn_7F115CE4(acts, 0x81C0C);
    fn_7F115D00(acts, 0x40);
    fn_7F115D00(acts, 0x1000);
    if (time == 0) {
        fn_7F15A298(acts);
        if (acts->mLies == 1) {
            fn_7F115C24(acts, 0, 0x9C, 0, ALL_BONES, 40);
        } else {
            fn_7F115C24(acts, 0, 0x8A, 0, ALL_BONES, 40);
        }
    }
    if (MOTION_ENDED(acts)) {
        if (acts->mLife > 0) {
            acts->mHitKind = 0x1000000000000000LL;
        }
        acts->mLife = 0;
        acts->xf4c_ = 1;
        fn_7F11599C(acts, fn_7F15EF6C);
    }
}

/* Tumbles down a slope or stairs (a guess): begins, */
static void fn_7F15DE88(WatcherActs* acts, s32 time) {
    fn_7F115CE4(acts, 0x881C0C);
    if (time < 30) {
        fn_7F115D00(acts, 0x800);
    }
    if (time == 0) {
        if (acts->mLies == 1) {
            fn_7F115C24(acts, 0, 0x9E, 0, ALL_BONES, 40);
        } else {
            fn_7F115C24(acts, 0, 0x9A, 0, ALL_BONES, 40);
            acts->mLies = 1;
        }
    }
    if (MOTION_ENDED(acts)) {
        fn_7F11599C(acts, fn_7F15DF68);
    }
}

/* rolls on, */
static void fn_7F15DF68(WatcherActs* acts, s32 time) {
    fn_7F115CE4(acts, 0x81C0C);
    if (time == 0) {
        acts->mMotion = kMotionRolls;
        fn_7F115C24(acts, 0, acts->mMotion, 0, ALL_BONES, 0);
        acts->mLies = 1;
    }
    if (time > 6) {
        fn_7F115D00(acts, 0x1000);
        fn_7F15A298(acts);
    }
    if (MOTION_ENDED(acts)) {
        if (!fn_7F158E24(acts)) {
            fn_7F11599C(acts, fn_7F15E0D0);
            return;
        }
        if (acts->mLies == 1) {
            acts->mMotion = acts->mMotion == kMotionRolls ? kMotionRollsAgain : kMotionRolls;
        }
        fn_7F115C24(acts, 0, acts->mMotion, 0, ALL_BONES, 0);
    }
    acts->mBody->mFlags |= 1;
    acts->mControl->mStep.x = 64.0f * fn_7F174330(acts->mControl->mTurn.y);
    acts->mControl->mStep.z = 64.0f * fn_7F17438C(acts->mControl->mTurn.y);
}

/* and lies dead at their end. */
static void fn_7F15E0D0(WatcherActs* acts, s32 time) {
    fn_7F115CE4(acts, 0x81C0C);
    if (time == 0) {
        if (acts->mLies == 1) {
            fn_7F115C24(acts, 0, 0xA1, 0, ALL_BONES, 40);
        } else {
            fn_7F115C24(acts, 0, 0x9C, 0, ALL_BONES, 40);
        }
    }
    fn_7F1590E8(acts);
    if (MOTION_ENDED(acts)) {
        if (acts->mLife > 0) {
            acts->mHitKind = 0;
        }
        acts->mLife = 0;
        acts->xf4c_ = 1;
        fn_7F11599C(acts, fn_7F15EF6C);
    }
}

/* Falls deep. */
void fn_7F15E1C4(WatcherActs* acts, s32 time) {
    fn_7F115CE4(acts, 0x81C0C);
    fn_7F115D00(acts, 0x140);
    if (time == 0) {
        if (acts->mLies == 1) {
            fn_7F115B94(acts, 0, 0xD4, 0, ALL_BONES, 300);
        } else if (acts->mLies == 2) {
            fn_7F115B94(acts, 0, 0x82, 0, ALL_BONES, 300);
        } else if ((acts->xf0e_ & kHurtLegs) == kHurtLegs) {
            fn_7F115B94(acts, 0, 0xBC, 0, ALL_BONES, 300);
        } else if (acts->mMotion == 0x80) {
            fn_7F115B94(acts, 0, 0x74, 0, ALL_BONES, 1);
        } else {
            fn_7F115B94(acts, 0, 0x74, 0, ALL_BONES, 300);
        }
        if (acts->mWake >= 0 && acts->mFaint > 0 && !(*acts->mWorkFlags2 & 0x200000)) {
            SAY(acts, 0x108);
        }
        if (!(*acts->mWorkFlags2 & 0x200000)) {
            SoundPlayAt(0x1DF, &acts->mControl->mPosition, 1);
        }
    }
    if ((*acts->mWorkFlags2 & 0x2000) && acts->mControl->mPosition.y < -10000.0f) {
        acts->mLife = 0;
        acts->xf4c_ = 1;
        fn_7F11599C(acts, fn_7F15EF6C);
        return;
    }
    if (acts->mControl->mOnGround & 1) {
        fn_7F11599C(acts, fn_7F15DD78);
    }
}
