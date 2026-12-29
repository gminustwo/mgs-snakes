#include "Game/Watcher.h"
#include "Engine/Actor.h"
#include "Engine/Ease.h"
#include "Engine/GameState.h"
#include "Engine/Memory.h"
#include "Engine/System.h"
#include "Engine/Transform.h"
#include "Engine/Vector.h"
#include "Game/Effects.h"
#include "Game/GameTask.h"
#include "Game/Ground.h"
#include "Game/GuardTools.h"
#include "Game/MapBoxes.h"
#include "Game/SoundPlace.h"
#include "Game/Walls.h"
#include "Game/WatcherList.h"
#include "Runtime/String.h"
#include "Sdk/MTX.h"

/* A guard who won't get up any more: the actor that takes the place of the one who fell. Snake can drag him around, and after a while he
 * fades away. What his motions show is taken from what they are used for. */

/* What a hit in one place of the body does. */
typedef struct HitPlace {
    s32 mMotion;                    /* 0x0 */
    u8 mPart;                       /* 0x4  of the body */
    u8 x5_;
    u8 x6_[2];
} HitPlace;
CHECK_SIZEOF(HitPlace, 8);

typedef struct HitPlaces {
    s32 mCounts[5];                 /* 0x00 */
    HitPlace* mLists[5];            /* 0x14  for the boxes of GuardHits */
} HitPlaces;

extern HitPlaces lbl_7F47C448;

typedef struct WatcherDown {
    Actor mActor;                   /* 0x0000 */
    Control mControl;               /* 0x0030 */
    u8 x110_[0xB0];                 /* 0x0110  what of the map notices it (a guess) */
    Body mBody;                     /* 0x01C0 */
    Body mGun;                      /* 0x01EC */
    Lighting mLighting;             /* 0x0218 */
    WatcherLies mLies;              /* 0x0298 */
    u8 x2bc_[0x224];
    WatcherActs mActs;              /* 0x04E0 */
    WatcherWork mWork;              /* 0x1820 */
    u8 x1c00_[0x4];
    s32 mShakes;                    /* 0x1C04  0: his body lies still */
    s32 mModel;                     /* 0x1C08 */
    u32 mNumber;                    /* 0x1C0C  see WatcherNumberTake */
} WatcherDown;
CHECK_SIZEOF(WatcherDown, 0x1C10);

enum {                              /* WatcherWork.x304_ here; x314_ counts its frames */
    kDownLies = 0,
    kDownIsHit = 1,
    kDownIsHeld = 3,
    kDownFades = 4,
    kDownIsGone = 5
};

enum {                              /* TargetTouch.xc_, what Snake does with him (as in Game/MerylAlly.h) */
    kHeldEnds = 1,
    kHeldFront = 0x10,
    kHeldDragged = 0x100,
    kHeldLaidDown = 0x40000         /* a guess: into a locker or over a rail */
};

enum { kMotionIsHiddenDead = 0xDF, kMotionIsHidden = 0xE1 };       /* the names are guesses */

enum { kLiesFaceDown = 0, kLiesOnBack = 1, kLiesSits = 2 };         /* WatcherActs.mLies, guesses */

#define ALL_BONES 0xFFFFFF
#define MOTION_ENDED(acts) ((acts)->mBody->mMotion->mLayers->mFlags & 4)

void fn_7F2D86D0(void* scars, Object* object);                  /* they go over to another object */
WatcherRecord* fn_7F14AF44(s32 stage, s32 name);                /* NULL: there is none */

static void DownLies(WatcherActs* acts, s32 time);
static void DownIsHit(WatcherActs* acts, s32 time);
static void DownIsTaken(WatcherActs* acts, s32 time);
static void DownIsHeld(WatcherActs* acts, s32 time);
static void DownIsDragged(WatcherActs* acts, s32 time);
static void DownIsDropped(WatcherActs* acts, s32 time);
static void DownIsLaidDown(WatcherActs* acts, s32 time);
static void DownSlides(WatcherActs* acts, s32 time);
static void DownStaysThere(WatcherActs* acts, s32 time);
static void DownFallsOut(WatcherActs* acts, s32 time);

/* 1: there is nothing below him. */
static s32 DownIsInAir(WatcherActs* acts) {
    Control* control = acts->mControl;

    return control->mPosition.y - fn_7F1736F0(&control->mPosition, control->mMap, 0xF, control->xb4_) > 300.0f;
}

static void ControlLieLevel(Control* control) {
    control->mTurn.x = 0;
}

static void DownMoveTargets(WatcherActs* acts) {
    WatcherHits* hits = &acts->mHits;
    Body* body = acts->mBody;

    gCurrentMap = acts->mControl->mMapBit;
    TargetSetPlace(&hits->mTarget, &acts->mControl->mPosition, gCurrentMap);
    TargetSetMatrix(&hits->mTargets2[0], &body->mObject->mParts[12].mMatrix, gCurrentMap);
    TargetSetMatrix(&hits->mTargets3[0], &body->mObject->mParts[4].mMatrix, gCurrentMap);
    TargetSetMatrix(&hits->mTargets3[1], &body->mObject->mParts[5].mMatrix, gCurrentMap);
    TargetSetMatrix(&hits->mTargets3[2], &body->mObject->mParts[8].mMatrix, gCurrentMap);
    TargetSetMatrix(&hits->mTargets3[3], &body->mObject->mParts[9].mMatrix, gCurrentMap);
    TargetSetMatrix(&hits->mTargets3[4], &body->mObject->mParts[13].mMatrix, gCurrentMap);
    TargetSetMatrix(&hits->mTargets3[5], &body->mObject->mParts[14].mMatrix, gCurrentMap);
    TargetSetMatrix(&hits->mTargets3[6], &body->mObject->mParts[17].mMatrix, gCurrentMap);
    TargetSetMatrix(&hits->mTargets3[7], &body->mObject->mParts[18].mMatrix, gCurrentMap);
    TargetSetMatrix(&hits->mTargets4[0], &body->mObject->mParts[2].mMatrix, gCurrentMap);
}

static void DownSlipsAway(WatcherActs* acts) {
    acts->mControl->mStep = lbl_7F493220;
    if (acts->mTouch.mOther != NULL) {
        acts->mTouch.mOther->xc_ |= 1;
        acts->mTouch.mOther = NULL;
        acts->mTouch.xc_ &= ~kHeldEnds;
    }
    fn_7F11599C(acts, DownIsDropped);
}

/* Puts the point before the wall that is between it and the one who holds him. */
#define KEEP_OFF_WALLS(acts, at, to)                                                    \
    if (fn_7F10B744((acts)->mControl->mMap, at, to, 0xF, 0x10, 0x20)) {                 \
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

#define HOLDER(acts) ((Control*)(acts)->mTouch.mOther->x0_)

static Vec4 sDraggedPlaces[4] = {{0.0f, -382.115f, 422.438f, 0.0f},
                                 {0.0f, -113.487f, 291.057f, 0.0f},
                                 {0.0f, -294.03f, 463.501f, 0.0f},
                                 {-35.0f, 0.0f, 372.0f, 0.0f}};

static void DownDraggedPlace(WatcherActs* acts, Vec4* to) {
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

static Vec4 sTakenPlaces[4] = {{0.0f, -421.119f, 1192.692f, 0.0f},
                               {26.483f, -393.755f, 940.002f, 0.0f},
                               {0.0f, -346.867f, 1192.629f, 0.0f},
                               {45.761f, -317.266f, 946.003f, 0.0f}};

static void DownTakenPlace(WatcherActs* acts, Vec4* to) {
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

/* He is moved to where the hands of the one who drags him are, in so many frames. 1: he can't get there */
static s32 DownMoveToHands(WatcherActs* acts, s32 frames) {
    Control* control = acts->mControl;
    Vec4 to;
    Vec4 at;

    acts->mBody->mFlags |= 1;
    DownTakenPlace(acts, &to);
    at.x = EaseFIn(acts->mControl->mPosition.x, to.x, frames);
    at.z = EaseFIn(acts->mControl->mPosition.z, to.z, frames);
    acts->mControl->mStep.x += at.x - acts->mControl->mPosition.x;
    acts->mControl->mStep.z += at.z - acts->mControl->mPosition.z;
    control->mTurn.x = fn_7F173600(&control->mPosition, &control->mRotation, control->mMap, 0xF, control->xb4_, 1000.0f);
    if (acts->mControl->mFlags & 2) {
        at.y = EaseFIn(acts->mControl->mPosition.y, to.y, frames);
        if (fn_7F10B744(acts->mControl->mMap, &at, &acts->mControl->mPosition, 0xF, 0x20, 0x20)) {
            DownSlipsAway(acts);
            return 1;
        }
        acts->mControl->mPosition.y = at.y;
    }
    DownMoveTargets(acts);
    return 0;
}

/* He goes along with them, as steep as the ground is between the two. */
static s32 DownStayInHands(WatcherActs* acts, s32 frames) {
    Control* control = acts->mControl;
    Control* holder;
    s32 lies;
    f32 up;
    Vec4 to;
    Vec4 at;

    acts->mBody->mFlags |= 1;
    DownDraggedPlace(acts, &to);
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
            DownSlipsAway(acts);
            return 1;
        }
        acts->mControl->mPosition.y = at.y;
    }
    DownMoveTargets(acts);
    return 0;
}

/* 1: Snake lets go of him. */
static s32 DownIsLetGo(WatcherActs* acts) {
    if (acts->mTouch.xc_ & kHeldEnds) {
        acts->mTouch.mOther = NULL;
        acts->mTouch.xc_ &= ~kHeldEnds;
        fn_7F11599C(acts, DownIsDropped);
        return 1;
    }
    if (acts->mTouch.xc_ & kHeldLaidDown) {
        DownStayInHands(acts, 0);
        acts->mTouch.mOther = NULL;
        acts->mTouch.xc_ &= ~kHeldEnds;
        acts->mControl->mFlags |= 0x403;
        fn_7F11599C(acts, DownIsLaidDown);
        return 1;
    }
    return 0;
}

/* A motion that has just begun turns him. */
#define TURN_AT_ONCE(acts)                                                              \
    (acts)->mControl->mTurn.y += (acts)->mBody->mMotion->x5c_;                          \
    (acts)->mControl->mRotation.y = (acts)->mControl->mTurn.y;                          \
    (acts)->mBody->mMotion->x5c_ = 0

static void DownLies(WatcherActs* acts, s32 time) {
    fn_7F115CE4(acts, 0x80008000LL);
    if (time == 0) {
        if (acts->mLies == kLiesOnBack) {
            fn_7F115B94(acts, 0, 0xD4, 0, ALL_BONES, 0);
        } else if (acts->mLies == kLiesSits) {
            fn_7F115B94(acts, 0, 0x82, 0, ALL_BONES, 40);
        } else {
            fn_7F115B94(acts, 0, 0x74, 0, ALL_BONES, 0);
        }
        TURN_AT_ONCE(acts);
        acts->mControl->mFlags |= 0x403;
    }
    if (DownIsInAir(acts)) {
        acts->mControl->mFlags &= ~0x403;
        DownMoveTargets(acts);
        fn_7F11599C(acts, DownIsHit);
        fn_7F115CE4(acts, 0x808);
    } else {
        acts->mControl->mStep = lbl_7F493220;
        acts->mControl->mFlags |= 0x403;
    }
    if (acts->mCheck(acts)) {
        return;
    }
}

/* A shot made him jerk. */
static void DownIsHit(WatcherActs* acts, s32 time) {
    fn_7F115CE4(acts, 0x80008008LL);
    acts->mControl->mStep = lbl_7F493220;
    if (time == 0) {
        fn_7F115CE4(acts, 0x4000000);
        acts->mControl->mFlags &= ~0x403;
    }
    DownMoveTargets(acts);
    if (acts->mCheck(acts)) {
        return;
    }
    if (time > 12) {
        fn_7F11599C(acts, DownLies);
    }
}

#define HELD_FLAGS(acts)                                                                \
    if ((acts)->mTouch.xc_ & kHeldFront) {                                              \
        fn_7F115CE4(acts, 0x20000);                                                     \
    } else {                                                                            \
        fn_7F115CE4(acts, 0x10000);                                                     \
    }

/* Snake takes hold of him, */
static void DownIsTaken(WatcherActs* acts, s32 time) {
    Vec4 way;
    s32 yaw, frames;

    fn_7F115CE4(acts, 0x102800);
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
        acts->mControl->mFlags &= ~0x403;
        ControlLieLevel(acts->mControl);
    }
    if (DownIsLetGo(acts)) {
        return;
    }
    if (time > acts->mHeldTime) {
        acts->mControl->mFlags |= 2;
    }
    if (time < 16) {
        if (DownMoveToHands(acts, 16 - time)) {
            return;
        }
    } else {
        frames = fn_7F1738EC(acts->mBody->mMotion->mLayers);
        if (DownStayInHands(acts, frames)) {
            return;
        }
    }
    if (MOTION_ENDED(acts)) {
        acts->xf4c_ = 1;
        fn_7F11599C(acts, DownIsHeld);
    }
}

/* holds him, */
static void DownIsHeld(WatcherActs* acts, s32 time) {
    fn_7F115CE4(acts, 0x2800);
    HELD_FLAGS(acts);
    if (time == 0) {
        if (acts->mTouch.xc_ & kHeldFront) {
            fn_7F115B94(acts, 0, 0xD0, 0, ALL_BONES, 40);
            TURN_AT_ONCE(acts);
        } else if (acts->mLies == kLiesOnBack || acts->mLies == kLiesSits) {
            fn_7F115B94(acts, 0, 0xD8, 0, ALL_BONES, 40);
        } else {
            fn_7F115B94(acts, 0, 0xD7, 0, ALL_BONES, 40);
        }
        acts->mControl->mFlags |= 2;
    }
    if (DownIsLetGo(acts)) {
        return;
    }
    if (time == 0) {
        if (DownStayInHands(acts, -1)) {
            return;
        }
    } else {
        if (DownStayInHands(acts, 0)) {
            return;
        }
    }
    if (acts->mTouch.xc_ & kHeldDragged) {
        fn_7F11599C(acts, DownIsDragged);
    }
}

/* and drags him. */
static void DownIsDragged(WatcherActs* acts, s32 time) {
    fn_7F115CE4(acts, 0x2800);
    HELD_FLAGS(acts);
    if (time == 0) {
        if (acts->mTouch.xc_ & kHeldFront) {
            fn_7F115B94(acts, 0, 0xD3, 0, ALL_BONES, 40);
        } else if (acts->mLies == kLiesOnBack || acts->mLies == kLiesSits) {
            fn_7F115B94(acts, 0, 0xDC, 0, ALL_BONES, 40);
        } else {
            fn_7F115B94(acts, 0, 0xDB, 0, ALL_BONES, 40);
        }
    }
    if (DownIsLetGo(acts)) {
        return;
    }
    if (DownStayInHands(acts, 0)) {
        return;
    }
    if (!(acts->mTouch.xc_ & kHeldDragged)) {
        fn_7F11599C(acts, DownIsHeld);
    }
}

static Vec4 sAhead = {0.0f, 0.0f, 100.0f, 0.0f};

/* 1: his belly points up. */
static s32 DownLooksUp(WatcherActs* acts) {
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

/* How he lies from now on. */
#define NOTE_HOW_HE_LIES(acts)                                                          \
    if (DownLooksUp(acts)) {                                                            \
        (acts)->mTouch.xc_ = 4;                                                         \
        (acts)->mLies = kLiesOnBack;                                                    \
    } else {                                                                            \
        (acts)->mTouch.xc_ = 2;                                                         \
        (acts)->mLies = kLiesFaceDown;                                                  \
    }

static void DownIsDropped(WatcherActs* acts, s32 time) {
    fn_7F115CE4(acts, 0x8804);
    fn_7F115D00(acts, 0x400);
    if (time == 0) {
        if (acts->mTouch.xc_ & kHeldFront) {
            fn_7F115B94(acts, 0, 0xCF, 0, ALL_BONES, 40);
        } else if (acts->mLies == kLiesOnBack || acts->mLies == kLiesSits) {
            fn_7F115B94(acts, 0, 0xD6, 0, ALL_BONES, 40);
        } else {
            fn_7F115B94(acts, 0, 0xD5, 0, ALL_BONES, 40);
        }
        acts->mControl->mFlags &= ~0x403;
    }
    DownMoveTargets(acts);
    if (acts->mControl->mPosition.y - acts->mControl->mGround < 500.0f) {
        ControlLieOnSlope(acts->mControl);
    }
    if (time == 30) {
        fn_7F14B18C(&acts->mPocket, &acts->mControl->mPosition, *acts->mWorkFlags1, acts->mTouch.xc_ & kHeldFront ? 1.0f : 2.0f);
    }
    if (MOTION_ENDED(acts)) {
        acts->xf4c_ = 1;
        NOTE_HOW_HE_LIES(acts);
        fn_7F11599C(acts, DownLies);
    }
}

static void DownIsLaidDown(WatcherActs* acts, s32 time) {
    s32 isDead, frames;

    fn_7F115CE4(acts, 0x8000000002800LL);
    acts->mControl->mFlags |= 0x403;
    if (time == 0) {
        if (acts->mTouch.xc_ & kHeldFront) {
            fn_7F115B94(acts, 0, 0xDD, 0, ALL_BONES, 40);
        } else if (acts->mLies == kLiesOnBack || acts->mLies == kLiesSits) {
            fn_7F115B94(acts, 0, 0xE3, 0, ALL_BONES, 40);
        } else {
            fn_7F115B94(acts, 0, 0xE4, 0, ALL_BONES, 40);
        }
        ControlLieLevel(acts->mControl);
    }
    if (!(acts->mTouch.xc_ & kHeldLaidDown)) {
        fn_7F11599C(acts, DownFallsOut);
        return;
    }
    isDead = *acts->mWorkFlags2 & 0x1000;
    if (isDead) {
        if (acts->mNumbers[0] == 0xDD) {
            if (time > 74) {
                fn_7F11599C(acts, DownSlides);
            }
        } else if (acts->mNumbers[0] == 0xE3) {
            if (time > 130) {
                fn_7F11599C(acts, DownSlides);
            }
        } else if (acts->mNumbers[0] == 0xE4) {
            if (time > 138) {
                fn_7F11599C(acts, DownSlides);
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
        acts->xf4c_ = 1;
        fn_7F11599C(acts, DownStaysThere);
    }
}

static void DownSlides(WatcherActs* acts, s32 time) {
    fn_7F115CE4(acts, 0x8000000002800LL);
    fn_7F115CE4(acts, 0xC00000);
    if (time == 0) {
        if (acts->mNumbers[0] == 0xE3) {
            fn_7F115B94(acts, 0, 0xDE, 0, ALL_BONES, 0);
            TURN_AT_ONCE(acts);
        } else {
            fn_7F115B94(acts, 0, 0xDE, 0, ALL_BONES, 40);
        }
    }
    if (!(acts->mTouch.xc_ & kHeldLaidDown)) {
        fn_7F11599C(acts, DownFallsOut);
    } else if (MOTION_ENDED(acts)) {
        fn_7F11599C(acts, DownStaysThere);
    }
}

static void DownStaysThere(WatcherActs* acts, s32 time) {
    fn_7F115CE4(acts, 0x8000000000800LL);
    if (!(*acts->mWorkFlags2 & 0x1000)) {
        fn_7F115CE4(acts, 0x10000000);
    }
    acts->mControl->mStep = lbl_7F493220;
    acts->mControl->mFlags |= 0x403;
    if (time == 0) {
        if (acts->mNumbers[0] == 0xE3) {
            if (*acts->mWorkFlags2 & 0x1000) {
                fn_7F115B94(acts, 0, 0xDF, 0, ALL_BONES, 0);
            } else {
                fn_7F115B94(acts, 0, 0xE1, 0, ALL_BONES, 0);
            }
            TURN_AT_ONCE(acts);
        } else if (*acts->mWorkFlags2 & 0x1000) {
            fn_7F115B94(acts, 0, 0xDF, 0, ALL_BONES, 0);
        } else {
            fn_7F115B94(acts, 0, 0xE1, 0, ALL_BONES, 0);
        }
    }
    if (!(acts->mTouch.xc_ & kHeldLaidDown)) {
        fn_7F11599C(acts, DownFallsOut);
    }
}

static void DownFallsOut(WatcherActs* acts, s32 time) {
    fn_7F115CE4(acts, 0x804);
    if (time > 140) {
        fn_7F115CE4(acts, 0x8000);
    } else {
        acts->mControl->mFlags |= 0x403;
    }
    if (time == 0) {
        if (*acts->mWorkFlags2 & 0x1000) {
            fn_7F115B94(acts, 0, 0xE0, 0, ALL_BONES, 40);
        } else {
            fn_7F115B94(acts, 0, 0xE2, 0, ALL_BONES, 40);
        }
    }
    DownMoveTargets(acts);
    if (acts->mControl->mPosition.y - acts->mControl->mGround < 500.0f) {
        ControlLieOnSlope(acts->mControl);
    }
    if (time == 130) {
        fn_7F14B18C(&acts->mPocket, &acts->mControl->mPosition, *acts->mWorkFlags1, acts->mTouch.xc_ & kHeldFront ? 1.0f : 2.0f);
    }
    if (MOTION_ENDED(acts)) {
        acts->xf4c_ = 1;
        NOTE_HOW_HE_LIES(acts);
        fn_7F11599C(acts, DownLies);
    }
}

/* Which one was hit, -1: none. */
static s32 TargetsFindHit(Target* targets, s32 count) {
    s32 i;

    for (i = 0; i < count; i++) {
        if (targets->mHit & 1) {
            return i;
        }
        targets++;
    }
    return -1;
}

static void DownForgetHits(WatcherActs* acts) {
    Target* target;
    s32 i;

    target = acts->mTargets2;
    for (i = 0; i < 3; i++) {
        target->mHit = 0;
        target++;
    }
    target = acts->mTargets3;
    for (i = 0; i < 8; i++) {
        target->mHit = 0;
        target++;
    }
    acts->mTargets4[0].mHit = 0;
    acts->mTarget.mHit = 0;
    acts->mTouchBox.mHit = 0;
}

static void DownForgetAll(WatcherActs* acts) {
    DownForgetHits(acts);
    if (acts->mTouch.mOther != NULL) {
        acts->mTouch.mOther->xc_ |= 1;
        acts->mTouch.mOther = NULL;
        acts->mTouch.xc_ = 0;
    }
}

static void DownBleeds(WatcherActs* acts) {
    Target* target = acts->mHitTarget;

    ActorLink(acts->mActor, fn_7F1E50F0(&acts->mBody->mObject->mParts[acts->mHitPart].mMatrix, &target->x80_, &target->mDamage->x00_, 0,
                                        0));
    if (acts->mScars != NULL) {
        fn_7F2D8350(acts->mScars, acts->mHitPart, &target->x80_, 100.0f);
    }
}

#define BULLET_KINDS 0x800000004801CLL

/* What a hit in one of the boxes does. no: kinds that do nothing */
#define TAKE_HIT(n, targets, count, no)                                                 \
    target = targets;                                                                   \
    place = lbl_7F47C448.mLists[n];                                                     \
    i = TargetsFindHit(target, count);                                                  \
    if (i >= 0) {                                                                       \
        target += i;                                                                    \
        place += i;                                                                     \
        kind = target->mKind;                                                           \
        acts->mHitPart = place->mPart;                                                  \
        target->mKind = 0;                                                              \
        acts->mHitTarget = target;                                                      \
        DownForgetAll(acts);                                                            \
        if (kind & (no)) {                                                              \
            return 0;                                                                   \
        }                                                                               \
        if (kind & 2) {                                                                 \
            SoundPlayAt(0x86, &acts->mControl->mPosition, 1);                           \
            fn_7F12BFFC(acts->mBody, acts->mHitPart, &acts->mHitTarget->x80_);          \
        } else if (kind & BULLET_KINDS) {                                               \
            DownBleeds(acts);                                                           \
        }                                                                               \
        return 1;                                                                       \
    }

static s32 DownTakeHits(WatcherActs* acts) {
    Target* target;
    HitPlace* place;
    s32 i;
    u64 kind;

    TAKE_HIT(1, acts->mTargets2, 1, 0x80000000000LL);
    TAKE_HIT(2, acts->mTargets3, 8, 0x80000000000LL);
    TAKE_HIT(3, acts->mTargets4, 1, 0x40080000000000LL);
    return 0;
}

static s32 DownCheck(WatcherActs* acts) {
    if (acts->mTouch.mOther != NULL) {
        acts->mTarget.mHit = 0;
        DownForgetHits(acts);
        fn_7F11599C(acts, DownIsTaken);
        fn_7F115CE4(acts, 0x2800);
        return 1;
    }
    if (DownTakeHits(acts)) {
        fn_7F11599C(acts, DownIsHit);
        fn_7F115CE4(acts, 0x808);
        return 1;
    }
    return 0;
}

static void DownAct(WatcherDown* self) {
    WatcherActs* acts = &self->mActs;

    self->mBody.mFlags = 0;
    fn_7F115788(acts);
    if (!(self->mControl.mFlags & 2)) {
        if (self->mControl.mOnGround & 1) {
            self->mControl.mStep.y = 0.0f;
        }
        self->mControl.mStep.y -= 64.0f;
    } else {
        self->mControl.mStep.y = acts->mBody->mHeight - acts->mHeightBefore;
    }
    if (acts->mFlags & 0x800) {
        fn_7F115CC4(acts, kTargetOff);
    } else {
        fn_7F115CD4(acts, kTargetOff);
    }
    if (acts->mFlags & 0x10000000) {
        acts->mBody->mObject->mFlags |= 0x3000;
        self->mWork.mGun->mObject->mFlags |= 0x3000;
    } else {
        acts->mBody->mObject->mFlags &= ~0x3000;
        self->mWork.mGun->mObject->mFlags &= ~0x3000;
    }
}

static void DownStateLies(WatcherDown* self) {
    WatcherActs* acts = &self->mActs;

    if (self->mLies.mTime <= 0) {
        DownForgetAll(acts);
        fn_7F115CC4(&self->mActs, kTargetOff);
        self->mLies.mFlags |= kLiesFades;
        self->mWork.x304_ = kDownFades;
        self->mWork.x314_ = 0;
    } else if (acts->mFlags & 8) {
        self->mLies.mFlags |= kLiesIsHeld;
        self->mWork.x304_ = kDownIsHit;
        self->mWork.x314_ = 0;
    } else if (acts->mFlags & 0x2000) {
        self->mLies.mFlags |= kLiesIsHeld;
        self->mWork.x304_ = kDownIsHeld;
        self->mWork.x314_ = 0;
    } else {
        self->mWork.x314_++;
    }
}

static void DownStateIsHit(WatcherDown* self) {
    if (!(self->mActs.mFlags & 8)) {
        self->mLies.mFlags &= ~kLiesIsHeld;
        self->mWork.x304_ = kDownLies;
        self->mWork.x314_ = 0;
    } else if (self->mActs.mFlags & 0x2000) {
        self->mWork.x304_ = kDownIsHeld;
        self->mWork.x314_ = 0;
    } else {
        self->mWork.x314_++;
    }
}

static void DownStateHeld(WatcherDown* self) {
    if (self->mActs.mFlags & 4 && self->mActs.xf4c_ == 1) {
        self->mLies.mFlags &= ~kLiesIsHeld;
        self->mWork.x304_ = kDownLies;
        self->mWork.x314_ = 0;
    } else {
        self->mWork.x314_++;
    }
}

/* His light goes out, then he does. */
static void DownStateFades(WatcherDown* self) {
    if (self->mWork.x314_ < 60) {
        self->mLighting.mColors[3].x -= 1.0f;
        if (self->mLighting.mColors[3].x < 0.0f) {
            self->mLighting.mColors[3].x = 0.0f;
        }
        self->mLighting.mColors[3].y -= 1.0f;
        if (self->mLighting.mColors[3].y < 0.0f) {
            self->mLighting.mColors[3].y = 0.0f;
        }
        self->mLighting.mColors[3].z -= 2.0f;
        if (self->mLighting.mColors[3].z < 0.0f) {
            self->mLighting.mColors[3].z = 0.0f;
        }
        ObjectSetLighting(self->mBody.mObject, &self->mLighting);
    }
    if (self->mWork.x314_ > 60) {
        WatcherLiesRemove(&self->mLies);
        self->mLies.mFlags |= kLiesIsGone;
        self->mWork.x304_ = kDownIsGone;
        self->mWork.x314_ = 0;
        fn_7F2F6F10(self->mActs.mBody);
        if (HeapLargest(2) > 0x100000) {
            fn_7F133180(self->mModel, &self->mControl, &self->mBody, &self->mLighting, self->mActs.mFiles->mGun);
        }
        ActorEnd(self);
        self->mWork.x168_ = 0;
    } else {
        self->mWork.x314_++;
    }
}

static void DownState(WatcherDown* self) {
    switch (self->mWork.x304_) {
    case kDownLies:
        DownStateLies(self);
        break;
    case kDownIsHit:
        DownStateIsHit(self);
        break;
    case kDownIsHeld:
        DownStateHeld(self);
        break;
    case kDownFades:
        DownStateFades(self);
        break;
    case kDownIsGone:
        break;
    }
}

/* He jerks from a hit. */
static void DownShake(WatcherDown* self) {
    WatcherActs* acts = self->mWork.mActs;

    if (self->mLies.mFlags & kLiesIsHeld || !self->mShakes) {
        if (acts->mFlags & 0x8000) {
            fn_7F2D2900(acts->mShake, 0);
        } else if (acts->mFlags & 0x20000) {
            fn_7F2D2900(acts->mShake, 1);
        } else if (acts->mFlags & 0x10000) {
            fn_7F2D2900(acts->mShake, 2);
        } else {
            fn_7F2D2900(acts->mShake, -1);
        }
        if (acts->mFlags & 0x4000000) {
            if (acts->mHitPart == 2 || acts->mHitPart == 12 || acts->mHitPart == 0 || acts->mHitPart == 1) {
                fn_7F2D2D64(acts->mShake, -1);
            } else {
                fn_7F2D2D64(acts->mShake, acts->mHitPart);
            }
        }
        self->mShakes = fn_7F2D1DE0(acts->mShake);
    }
}

static void DownMove(WatcherDown* self) {
    Control* control = &self->mControl;

    if (!(self->mLies.mFlags & kLiesIsGone)) {
        self->mActs.mHeightBefore = self->mActs.mBody->mHeight;
        if (self->mLies.mFlags & kLiesIsHeld || !self->mShakes) {
            if (self->mActs.mTouchFlags & 0x400LL) {
                fn_7F02407C(control, 195.0f);
            }
            fn_7F04291C(&self->mBody);
            control->mHeight = self->mActs.mBody->mHeight;
            fn_7F023170(&self->mControl);
            fn_7F0429C4(&self->mBody);
            self->mBody.mObject->mFlags |= 0x1000000;
        } else {
            self->mBody.mObject->mFlags &= ~0x1000000;
        }
        DownShake(self);
        LightsAt(&self->mControl.mPosition, &self->mLighting, &self->mBody.mObject->mLights);
    }
}

static void DownNoteSeen(WatcherDown* self) {
    if (self->mActs.mFlags & 0x2000) {
        self->mLies.mFlags |= kLiesIsSeen;
    } else {
        self->mLies.mFlags &= ~kLiesIsSeen;
    }
}

static const u32 sHiddenPlaces[1] = {0xFE8A05};

static s32 DownIsHidden(WatcherDown* self) {
    return ControlInBoxes(&self->mControl, sHiddenPlaces, 1, 0) & 1;
}

static void DownFrame(WatcherDown* self) {
    DownMove(self);
    fn_7F129620(&self->mControl.mPosition);
    DownState(self);
    if (!(self->mLies.mFlags & kLiesFades)) {
        DownAct(self);
        DownNoteSeen(self);
        if (!(self->mActs.mTraits & 0x80000)) {
            if (gState->x13e_ == 1 || DownIsHidden(self)) {
                self->mLies.mTime -= 128;
            } else {
                self->mLies.mTime--;
            }
            if (self->mLies.mTime < 0) {
                self->mLies.mTime = 0;
            }
        }
    }
}

/* 1: he goes now, others need the memory. */
static s32 DownEndsNow(WatcherDown* self) {
    if (self->mLies.mFlags & kLiesEnds) {
        fn_7F2F6F10(&self->mBody);
        WatcherLiesRemove(&self->mLies);
        ActorEnd(self);
        self->mWork.x168_ = 0;
        return 1;
    }
    return 0;
}

static void DownUpdate(WatcherDown* self) {
    if (DownEndsNow(self)) {
        return;
    }
    DownFrame(self);
    self->mActs.mSleepTime = self->mLies.mTime;
}

static void DownEnd(WatcherDown* self) {
    WatcherNumberFree(self->mNumber);
    fn_7F10574C(self->mControl.mMap, (BoxWatch*)self->x110_);
    fn_7F12EAC0(&self->mWork);
}

static s32 DownSetPlace(WatcherDown* self, Vec4* position, Angles* rotation) {
    self->mWork.x304_ = kDownLies;
    self->mControl.mPosition = *position;
    self->mControl.mRotation = *rotation;
    fn_7F023FB4(&self->mControl, 750.0f, 100.0f + self->mControl.mPosition.y);
    self->mActs.mCheck = DownCheck;
    return 0;
}

/* He lies as the one did whose place he takes. */
static void DownCopyPose(WatcherDown* self, Body* from, s32 motion, s32 lies) {
    WatcherActs* acts = &self->mActs;

    acts->mNumbers[0] = motion;
    fn_7F042C94(self->mActs.mBody, 0, self->mActs.mMotionList[motion], 0, ALL_BONES, 0);
    fn_7F173CD0(from->mObject, self->mBody.mObject);
    memcpy(self->mBody.mMotion->mPose, from->mMotion->mPose, 21 * sizeof(Vec4));
    fn_7F173C6C(&self->mBody, from->mTextureSet);
    TransformMake(&self->mControl.mPosition, &self->mControl.mRotation);
    TransformToObject(self->mBody.mObject);
    LightsAt(&self->mControl.mPosition, &self->mLighting, &self->mBody.mObject->mLights);
    fn_7F11599C(acts, DownLies);
    acts->mLies = lies;
}

/* The same from the motion's number alone. Returns how high he is. */
static s32 DownMakePose(WatcherDown* self, s32 motion, s32 lies) {
    WatcherActs* acts = &self->mActs;

    acts->mNumbers[0] = motion;
    fn_7F042C94(self->mActs.mBody, 0, self->mActs.mMotionList[motion], 0, ALL_BONES, 0);
    TransformMake(&self->mControl.mPosition, &self->mControl.mRotation);
    TransformToObject(self->mBody.mObject);
    acts->mHeightBefore = self->mWork.mActs->mBody->mHeight = MotionStartHeight(self->mWork.mActs->mBody->mMotion, self->mWork.mActs->mNumbers[0]);
    fn_7F04291C(self->mWork.mActs->mBody);
    LightsAt(&self->mControl.mPosition, &self->mLighting, &self->mBody.mObject->mLights);
    if (motion == kMotionIsHidden || motion == kMotionIsHiddenDead) {
        acts->mControl->mFlags |= 3;
        fn_7F11599C(acts, DownStaysThere);
    } else {
        fn_7F11599C(acts, DownLies);
    }
    acts->mLies = lies;
    return self->mWork.mActs->mBody->mHeight;
}

/* A TargetFunc: he was hit; data: his WatcherWork */
static void DownHitFunc(Target* attack, Target* target, void* data) {
    WatcherWork* work = data;

    if (target->mHit & 1 && attack->mFlags & 1) {
        target->mDamage->x00_ = attack->mDamage->x00_;
        TargetHurt(attack, target);
        work->mActs->mHitFrom = attack->mPosition;
    }
}

static void DownInitTargets(WatcherDown* self, s32 lies) {
    WatcherHits* hits;
    Target *targets2, *targets3, *targets4;
    TargetDamage *damage2, *damage3, *damage4;
    Target* first = &self->mActs.mTarget;
    Control* control;
    Body* body;
    Vec4 size;
    Vec4 offset;
    s32 i;

    size.x = size.z = 1100.0f;
    size.y = 300.0f;
    TargetInit(first, kTargetHasParts | 0x2000011, 1, 2, &size, &lbl_7F493220);
    TargetSetKind(first, 0);
    hits = &self->mActs.mHits;
    TargetSetDamage(&hits->mTarget, &hits->mDamage, 1, 5, 3, 3, &lbl_7F493220);
    targets2 = hits->mTargets2;
    damage2 = hits->mDamage2;
    targets3 = hits->mTargets3;
    damage3 = hits->mDamage3;
    targets4 = hits->mTargets4;
    damage4 = hits->mDamage4;
    for (i = 0; i < 1; i++) {
        size.x = size.z = 96.0f;
        size.y = 130.0f;
        offset.x = offset.z = 0.0f;
        offset.y = 30.0f;
        TargetInit(targets2, kTargetTurned | 0x2000011, 1, 2, &size, &offset);
        TargetSetKind(targets2, 0);
        TargetSetDamage(targets2, damage2, 1, 5, 3, 3, &lbl_7F493220);
        TargetSetFunc(targets2, DownHitFunc, &self->mWork);
        targets2++;
        damage2++;
    }
    TargetAddParts(&hits->mTarget, hits->mTargets2, 3, 1);
    for (i = 0; i < 8; i++) {
        switch (i) {
        case 0:
        case 1:
        case 2:
        case 3:
            size.x = size.z = 75.0f;
            size.y = 150.0f;
            offset.x = offset.z = 0.0f;
            offset.y = -130.0f;
            break;
        case 4:
        case 6:
            size.x = 85.0f;
            size.z = 120.0f;
            size.y = 200.0f;
            offset.x = offset.z = -10.0f;
            offset.y = -200.0f;
            break;
        case 5:
        case 7:
            size.x = 85.0f;
            size.z = 120.0f;
            size.y = 250.0f;
            offset.x = offset.z = -20.0f;
            offset.y = -250.0f;
            break;
        }
        TargetInit(targets3, kTargetTurned | 0x2000011, 1, 2, &size, &offset);
        TargetSetKind(targets3, 0);
        TargetSetDamage(targets3, damage3, 1, 5, 3, 3, &lbl_7F493220);
        TargetSetFunc(targets3, DownHitFunc, &self->mWork);
        targets3++;
        damage3++;
    }
    TargetAddParts(&hits->mTarget, hits->mTargets3, 8, 2);
    for (i = 0; i < 1; i++) {
        size.x = 200.0f;
        size.z = 200.0f;
        size.y = 300.0f;
        offset.x = offset.z = 0.0f;
        offset.y = 0.0f;
        TargetInit(targets4, kTargetTurned | 0x2000011, 1, 2, &size, &offset);
        TargetSetKind(targets4, 0);
        TargetSetDamage(targets4, damage4, 1, 5, 3, 3, &lbl_7F493220);
        TargetSetFunc(targets4, DownHitFunc, &self->mWork);
        targets4++;
        damage4++;
    }
    TargetAddParts(&hits->mTarget, hits->mTargets4, 1, 3);
    TargetSetTouch(first, &self->mActs.mTouch, (s32)&self->mControl, (s32)&self->mBody);
    TargetAdd(first);
    first->mFlags |= 0x100;
    DownMoveTargets(&self->mActs);
    self->mControl.mFlags |= 0x403;
    if (lies == kLiesOnBack || lies == kLiesSits) {
        self->mActs.mTouch.xc_ = 4;
    } else {
        self->mActs.mTouch.xc_ = 2;
    }
    control = &self->mControl;
    body = &self->mBody;
    AimTargetSet(&self->mWork.mAim, &body->mObject->mParts[2].mMatrix, body, &control->mMap, control, 0x11);
    AimTargetSetTarget(&self->mWork.mAim, &hits->mTarget);
    AimTargetAdd(&self->mWork.mAim);
}

/* from: a body whose pose he takes over, NULL: the motion's. Of what he was before, "before" is needed only here. */
static s32 DownInit(WatcherDown* self, WatcherFiles* files, Vec4* position, Angles* rotation, Body* from, s32 motion, s32 lies,
                    Object** object, s32 state, WatcherActs* before, s32 options, s32 time) {
    WatcherWork* work = &self->mWork;
    f32 height;
    s32 stars;

    work->x168_ = before->mControl->mName;
    work->x32c_ = state | 0x200;
    if (before->mFace->mGoggles == 2) {
        work->x32c_ &= ~0x20;
        work->x32c_ |= 0x80;
    } else if (before->mFace->mGoggles == 1) {
        work->x32c_ |= 0x20;
        work->x32c_ &= ~0x80;
    }
    work->mSquad = fn_7F1701F4();
    work->mFiles = *files;
    self->mActs.mActor = self;
    work->mActor = self;
    self->mNumber = WatcherNumberTake();
    if (self->mNumber >= 64) {
        return -1;
    }
    fn_7F130084(work, &self->mControl, self->mNumber << 24 | 0x276CAE);
    work->x32c_ |= 0x10;
    fn_7F13019C(work, &self->mBody, work->mFiles.mModel, &self->mControl, &self->mLighting);
    self->mBody.mObject->mFlags &= ~0x1000000;
    stars = gFrames % 4;
    switch (stars) {
    case 0:
        stars = 5;
        break;
    case 1:
        stars = 4;
        break;
    case 2:
        stars = 3;
        break;
    case 3:
        stars = 0;
        break;
    }
    work->mFace.mStars = stars;
    fn_7F1317C0(work, &self->mActs, &self->mControl, &self->mBody, 3000, 9, 6000, 0);
    work->mControl = &self->mControl;
    work->mActs = &self->mActs;
    work->mActs->mPocket = before->mPocket;
    if (DownSetPlace(self, position, rotation) < 0) {
        return -1;
    }
    height = before->mBody->mHeight;
    if (from != NULL) {
        DownCopyPose(self, from, motion, lies);
    } else {
        height = DownMakePose(self, motion, lies);
    }
    fn_7F2D2B90(self->mActs.mShake, before->mShake);
    self->mShakes = 0;
    work->mActs->mBody->mHeight = height;
    work->mActs->mHeightBefore = height;
    work->x32c_ &= ~2;
    if (before->mTraits & 0x100) {
        work->mFiles.mGun = 0x310ACC;
    }
    fn_7F131214(work, &self->mBody, &self->mGun, work->mFiles.mGun, 0);
    work->mGunFlags = 5;
    DownInitTargets(self, lies);
    self->mControl.mTurn = *rotation;
    self->mControl.mRotation = self->mControl.mTurn;
    fn_7F023EA8(&self->mControl);
    if (from == NULL) {
        fn_7F023170(work->mControl);
        if (motion != kMotionIsHidden || motion != kMotionIsHiddenDead) {       /* always so */
            Control* control = work->mActs->mControl;

            control->mTurn.x = fn_7F173600(&control->mPosition, &control->mRotation, control->mMap, control->xc0_, control->xb4_, 1000.0f);
            control->mRotation.x = control->mTurn.x;
            TransformMake(&control->mPosition, &control->mRotation);
        }
        fn_7F0429C4(work->mControl->mBody);
    }
    DownMoveTargets(&self->mActs);
    WatcherLiesSet(&self->mLies, &self->mControl, &self->mControl.mPlace, files->x20_, work);
    WatcherLiesAdd(&self->mLies);
    self->mLies.mTime = time;
    self->mWork.x318_ = 0;
    self->mModel = files->mModel;
    if (motion == kMotionIsHidden || motion == kMotionIsHiddenDead) {
        self->mActs.mTouch.xc_ |= kHeldLaidDown;
        self->mLies.mFlags |= kLiesIsHeld;
        work->x304_ = kDownIsHeld;
        work->x314_ = 0;
        DownStaysThere(&self->mActs, 0);
    } else {
        DownLies(&self->mActs, 0);
    }
    work->mActs->xff8_ = NULL;
    if (options & 1) {
        ActorLink(self, work->mActs->xff8_ = fn_7F1CEC04(work->mActs->mBody->mObject));
    }
    self->mActs.mTraits = before->mTraits;
    return 0;
}

void* NewWatcherDown(WatcherFiles* files, Vec4* position, Angles* rotation, Body* from, s32 motion, s32 lies, void* scars, s32 state,
                     WatcherActs* before, s32 options) {
    Object* object = NULL;
    WatcherDown* self = ActorNew(6, 0x4000, sizeof(WatcherDown), 0x30);

    if (self != NULL) {
        ActorSetFuncs(self, (ActorFunc)DownUpdate, (ActorFunc)DownEnd);
        self->mActor.mFlags |= 0x80;
        self->mActor.mSibling = NULL;
        self->mActor.mOwner = NULL;
        self->mActor.mChild = NULL;
        self->mActor.mMessage = ActorDefaultMessage;
            if (DownInit(self, files, position, rotation, from, motion, lies, &object, state, before, options, 18000) < 0) {
            ActorEnd(self);
            return NULL;
        }
        self->mActs.mScars = scars;
        object = self->mBody.mObject;
        if (scars != NULL) {
            fn_7F2D86D0(scars, object);
        }
    }
    return self;
}

/* The same with new scars and another time to lie there. */
static void* NewWatcherDownFor(WatcherFiles* files, Vec4* position, Angles* rotation, Body* from, s32 motion, s32 lies, void* scars,
                               s32 state, WatcherActs* before, s32 options, s32 time) {
    Object* object = NULL;
    WatcherDown* self = ActorNew(6, 0x4000, sizeof(WatcherDown), 0x30);

    if (self != NULL) {
        ActorSetFuncs(self, (ActorFunc)DownUpdate, (ActorFunc)DownEnd);
        self->mActor.mFlags |= 0x80;
        self->mActor.mSibling = NULL;
        self->mActor.mOwner = NULL;
        self->mActor.mChild = NULL;
        self->mActor.mMessage = ActorDefaultMessage;
            if (DownInit(self, files, position, rotation, from, motion, lies, &object, state, before, options, time) < 0) {
            ActorEnd(self);
            return NULL;
        }
        self->mActs.mScars = fn_7F2D8CF0(self->mBody.mObject, files->mModel);
        object = self->mBody.mObject;
    }
    return self;
}

/* If this guard lay on the ground when Snake left the stage, he does so again: 0: he doesn't. */
void* fn_7F1252E8(WatcherWork* work) {
    Vec4 at;
    Angles angles;
    s32 motion, lies;
    WatcherActs* acts;
    WatcherRecord* record = fn_7F14AF44(gStageNow, work->mControl->mName);

    if (record == NULL) {
        return NULL;
    }
    acts = work->mActs;
    acts->mLife = 0;
    acts->mFaint = record->mFaint;
    acts->mPocket.mCount = record->mPockets & 0xF;
    acts->mPocket2.mCount = record->mPockets >> 4 & 0xF;
    if (record->mState != 5) {
        return NULL;
    }
    if (record->mSleepTime < 300) {
        return NULL;
    }
    at.x = record->x;
    at.y = record->y;
    at.z = record->z;
    angles.x = 0;
    angles.y = record->mYaw;
    angles.z = 0;
    motion = 0xD4;
    lies = kLiesOnBack;
    switch (record->mLies) {
    case 1:
        motion = 0xD4;
        lies = kLiesOnBack;
        break;
    case 2:
        motion = 0x74;
        lies = kLiesFaceDown;
        break;
    case 3:
        motion = 0x82;
        lies = kLiesSits;
        break;
    case 4:
        motion = *acts->mWorkFlags2 & 0x1000 ? kMotionIsHiddenDead : kMotionIsHidden;
        lies = kLiesOnBack;
        break;
    }
    return NewWatcherDownFor(acts->mFiles, &at, &angles, NULL, motion, lies, NULL, *acts->mWorkFlags1, acts, 0, record->mSleepTime);
}
