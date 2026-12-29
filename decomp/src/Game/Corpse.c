#include "Engine/Actor.h"
#include "Engine/Ease.h"
#include "Engine/GameState.h"
#include "Engine/Light.h"
#include "Engine/Message.h"
#include "Engine/NameHash.h"
#include "Engine/Script.h"
#include "Engine/Transform.h"
#include "Engine/Vector.h"
#include "Game/Blink.h"
#include "Game/Body.h"
#include "Game/Control.h"
#include "Game/DizzyStars.h"
#include "Game/Effects.h"
#include "Game/Ground.h"
#include "Game/GuardTools.h"
#include "Game/MapBoxes.h"
#include "Game/Meryl.h"
#include "Game/RainSpray.h"
#include "Game/SleepZs.h"
#include "Game/SnakeActor.h"
#include "Game/SoundPlace.h"
#include "Game/Status.h"
#include "Game/TagNames.h"
#include "Game/Target.h"
#include "Game/Walls.h"
#include "Game/Watcher.h"
#include "Game/ZoneDoor.h"
#include "Runtime/String.h"
#include "Sdk/MTX.h"

/* A body that lies there when the stage begins ("corps" is the name of its motions). Snake can take hold of it, drag it, search it and put it
 * away; it moves when it is shot. The code goes the same ways as that for a guard who lies (Game/JailGuardActs.c). Meanings are guesses from
 * the code where no more is said. */

struct Corpse;
struct CorpseActs;
typedef void (*CorpseAct)(struct CorpseActs* acts, s32 time);

enum { kCorpseParts = 10 };

enum {                              /* CorpseActs.mLies */
    kLiesOnBack = 0,
    kLiesFaceDown = 1,
    kLiesFaceDown2 = 2              /* the same with another motion */
};

enum {                              /* CorpseActs.mTouch.xc_: how it is held */
    kGripEnds = 1,
    kGripOnBack = 2,
    kGripFaceDown = 4,
    kGripFront = 0x10,              /* by the feet or the shoulders */
    kGripPulled = 0x100,            /* is being dragged now */
    kGripHidden = 0x40000           /* it is put away, in a locker or the like */
};

enum {                              /* CorpseActs.mFlags, for one frame */
    kActShakes1 = 2,                /* how strong */
    kActIsHit = 4,
    kActShakesPart = 8,             /* only the part that was hit */
    kActIsHeld = 0x10,
    kActFalls = 0x40,
    kActTargetsOff = 0x80,
    kActShakes2 = 0x100,
    kActShakes3 = 0x200,
    kActHidden = 0x400,
    kActMotionBegins = 0x800
};

enum {                              /* Corpse.mFlags */
    kCorpseMoves = 1,
    kCorpseIsDead = 2,
    kCorpseEnds = 8,
    kCorpseInArea = 0x10,           /* 0x3E61A2 */
    kCorpseAlwaysMoves = 0x20
};

enum {                              /* Corpse.mOptions, the script's option s */
    kOptionActor1 = 2,
    kOptionActor2 = 4,
    kOptionActor3 = 8,
    kOptionScars = 0x10,
    kOptionMoves = 0x20,
    kOptionInArea = 0x40,
    kOptionNoBlood = 0x80,
    kOptionNoHits = 0x100
};

enum { kStateLies = 0, kStateIsHit = 1, kStateIsHeld = 3, kStateFades = 4, kStateEnds = 5 };

enum {                              /* its motions */
    kMotionLies2 = 0,
    kMotionLies = 1,
    kMotionDroppedFront = 2,
    kMotionDraggedFront = 3,
    kMotionTakenFront = 4,
    kMotionTakenFrontFaceDown = 5,
    kMotionPulledFront = 6,
    kMotionLiesFaceDown = 7,
    kMotionDropped = 8,
    kMotionDroppedFaceDown = 9,
    kMotionDragged = 10,
    kMotionDraggedFaceDown = 11,
    kMotionTaken = 12,
    kMotionTakenFaceDown = 13,
    kMotionPulled = 14,
    kMotionPulledFaceDown = 15,
    kMotionHidesFront = 16,
    kMotionHidden = 17,
    kMotionFallsOut = 18,
    kMotionHidesFaceDown = 19,
    kMotionHides = 20
};

typedef struct CorpsePart {
    s16 mOrder;                     /* 0x00  see TargetAddParts */
    s16 mPart;                      /* 0x02  the object's */
    u8 x04_[0xC];
    Target mTarget;                 /* 0x10 */
    TargetDamage mDamage;           /* 0xD0 */
} CorpsePart;
CHECK_SIZEOF(CorpsePart, 0xF0);

typedef struct CorpseActs {
    Control* mControl;              /* 0x000 */
    Body* mBody;                    /* 0x004 */
    u8 x008_[8];
    Target mTarget;                 /* 0x010 */
    TargetDamage mDamage;           /* 0x0D0 */
    CorpsePart mParts[kCorpseParts];        /* 0x0F0 */
    TargetTouch mTouch;             /* 0xA50  mOther: of the one who holds it, its x0_ is his Control */
    Target* mHitTarget;             /* 0xA60 */
    s32 mHitPart;                   /* 0xA64 */
    u8 xa68_[0x10];
    void* mShake;                   /* 0xA78 */
    s32 xa7c_;
    void* mScars;                   /* 0xA80  or NULL */
    struct Corpse* mActor;          /* 0xA84 */
    CorpseAct mAct;                 /* 0xA88 */
    s32 mActTime;                   /* 0xA8C */
    u32 mFallTime;                  /* 0xA90  from then on it goes up and down with the one who holds it */
    s32 (*mCheck)(struct CorpseActs* acts);     /* 0xA94  1: something else was begun */
    s32 mFlags;                     /* 0xA98 */
    s32* mCorpseFlags;              /* 0xA9C */
    s16 mLies;                      /* 0xAA0 */
    s16 mMotion;                    /* 0xAA2 */
    s16 xaa4_;                      /* 0xAA4  1 for one frame when something ends */
    f32 mHeight;                    /* 0xAA8  mBody->mHeight of the last frame */
    WatcherPocket mDrops;                  /* 0xAAC */
    TagPocket mTag;                  /* 0xAD0 */
    Vec4 mTakenPlaces[4];           /* 0xAFC  where it goes from the one who takes it, */
    Vec4 mDraggedPlaces[4];         /* 0xB3C  or drags it; see CorpseTakenPlace */
    u8 xb7c_[4];
} CorpseActs;
CHECK_SIZEOF(CorpseActs, 0xB80);
CHECK_OFFSETOF(CorpseActs, mTouch, 0xA50);
CHECK_OFFSETOF(CorpseActs, mActor, 0xA84);
CHECK_OFFSETOF(CorpseActs, mTag, 0xAD0);

/* Told about its end and its beginning: whoever made it. No caller gives one. */
typedef void (*CorpseFunc)(void* data, Body* body, Control* control);

typedef struct Corpse {
    Actor mActor;                   /* 0x000 */
    Control mControl;               /* 0x030 */
    u8 x110_[0xB0];                 /* 0x110  goes with the control */
    Body mBody;                     /* 0x1C0 */
    u8 x1ec_[0x2C];
    Lighting mLighting;             /* 0x218 */
    u8 x298_[0x24];
    s32 mLife;                      /* 0x2BC  300 */
    s32 mFlags;                     /* 0x2C0 */
    s32 mOptions;                   /* 0x2C4 */
    s32 mShakes;                    /* 0x2C8  fn_7F2D1DE0's result, 0: nothing moves any more (a guess) */
    u8 x2cc_[0x34];
    CorpseActs mActs;               /* 0x300 */
    s32 mState;                     /* 0xE80 */
    u8 xe84_[8];
    s32 mStateTime;                 /* 0xE8C */
    s32 xe90_;
    s32 xe94_;
    s32 mModel;                     /* 0xE98 */
    u8 xe9c_[4];
    ZoneUser mZoneUser;             /* 0xEA0 */
    s32 mScripts[4];                /* 0xEB4  functions of the script; the first when it is hit */
    void* mData;                    /* 0xEC4 */
    CorpseFunc mBegins;             /* 0xEC8  or NULL */
    CorpseFunc mEnds;               /* 0xECC */
    Blink* mBlink;                  /* 0xED0  or NULL */
    void* xed4_;                    /* 0xED4 */
    void* mSpecial;                 /* 0xED8  the actor of kOptionActor1 or 2, or NULL */
    u8 xedc_[4];
} Corpse;
CHECK_OFFSETOF(Corpse, mLighting, 0x218);
CHECK_OFFSETOF(Corpse, mLife, 0x2BC);
CHECK_OFFSETOF(Corpse, mActs, 0x300);
CHECK_OFFSETOF(Corpse, mState, 0xE80);
CHECK_OFFSETOF(Corpse, mZoneUser, 0xEA0);
CHECK_OFFSETOF(Corpse, mSpecial, 0xED8);
CHECK_SIZEOF(Corpse, 0xEE0);

void fn_7F2D86D0(void* scars, Object* object);                  /* they go over to another object */

static void CorpseActLies(CorpseActs* acts, s32 time);
static void CorpseIsTaken(CorpseActs* acts, s32 time);
static void CorpseIsDragged(CorpseActs* acts, s32 time);
static void CorpseIsPulled(CorpseActs* acts, s32 time);
static void CorpseIsDropped(CorpseActs* acts, s32 time);
static void CorpseIsPutAway(CorpseActs* acts, s32 time);
static void CorpseIsHidden(CorpseActs* acts, s32 time);
static void CorpseFallsOut(CorpseActs* acts, s32 time);
static void CorpseDo(CorpseActs* acts, CorpseAct act);
static void CorpseMotion(CorpseActs* acts, s32 layer, s32 motion, s32 r6, u64 bones, s32 frames);
static void CorpseUpdateArea(Corpse* self);

#define MOTION_ENDED(acts) ((acts)->mBody->mMotion->mLayers->mFlags & 4)
#define LIES_FACE_DOWN(acts) ((acts)->mLies == kLiesFaceDown || (acts)->mLies == kLiesFaceDown2)

/* It lies as the ground slopes: ControlLieOnSlope of Game/Control.h with another copy of the function behind it. */
static void CorpseLieOnSlope(Control* control) {
    control->mTurn.x = fn_7F173A34(control, 1000.0f);
}

static void fn_7F11859C(Control* control) {
    control->mTurn.x = 0;
}

/* One model can't be held by the feet: Snake lets go of it at once. */
static s32 CorpseIsRefused(Corpse* self) {
    if (self->mModel == 0x5292DF && (self->mActs.mTouch.xc_ & kGripFront)) {
        return 1;
    }
    return 0;
}

static void CorpseMoveTargets(CorpseActs* acts) {
    Body* body = acts->mBody;
    CorpsePart* part;
    s32 i;

    TargetSetPlace(&acts->mTarget, &acts->mControl->mPosition, gCurrentMap);
    part = acts->mParts;
    for (i = 0; i < kCorpseParts; i++) {
        TargetSetMatrix(&part->mTarget, &body->mObject->mParts[part->mPart].mMatrix, gCurrentMap);
        part++;
    }
}

static void CorpseSlipsAway(CorpseActs* acts) {
    acts->mControl->mStep = lbl_7F493220;
    if (acts->mTouch.mOther != NULL) {
        acts->mTouch.mOther->xc_ |= 1;
        acts->mTouch.mOther = NULL;
        acts->mTouch.xc_ &= ~kGripEnds;
    }
    CorpseDo(acts, CorpseIsDropped);
}

static void CorpseDo(CorpseActs* acts, CorpseAct act) {
    acts->mAct = act;
    acts->mActTime = 0;
}

/* Puts the point before the wall that is between it and the one who holds the body. */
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

static void CorpseDraggedPlace(CorpseActs* acts, Vec4* to) {
    Vec4 way;
    Vec4 at;
    Vec4* offset;
    Control* control = (Control*)acts->mTouch.mOther->x0_;

    at = control->mPosition;
    TransformMake(&at, &control->mRotation);
    if (acts->mTouch.xc_ & kGripFront) {
        if (LIES_FACE_DOWN(acts)) {
            offset = &acts->mDraggedPlaces[1];
        } else {
            offset = &acts->mDraggedPlaces[1];
        }
    } else {
        if (LIES_FACE_DOWN(acts)) {
            offset = &acts->mDraggedPlaces[0];
        } else {
            offset = &acts->mDraggedPlaces[2];
        }
    }
    TransformPoints(offset, to, 1);
    KEEP_OFF_WALLS(acts, &at, to);
}

static void CorpseTakenPlace(CorpseActs* acts, Vec4* to) {
    Vec4 way;
    Vec4 at;
    Vec4* offset;
    Control* control = (Control*)acts->mTouch.mOther->x0_;

    at = control->mPosition;
    TransformMake(&at, &control->mRotation);
    if (acts->mTouch.xc_ & kGripFront) {
        if (LIES_FACE_DOWN(acts)) {
            offset = &acts->mTakenPlaces[1];
        } else {
            offset = &acts->mTakenPlaces[3];
        }
    } else {
        if (LIES_FACE_DOWN(acts)) {
            offset = &acts->mTakenPlaces[0];
        } else {
            offset = &acts->mTakenPlaces[2];
        }
    }
    TransformPoints(offset, to, 1);
    KEEP_OFF_WALLS(acts, &at, to);
}

/* It is moved to where the hands of the one who drags it are, in so many frames. 1: it can't get there */
static s32 CorpseMoveToHands(CorpseActs* acts, s32 frames) {
    Control* control = acts->mControl;
    Vec4 to;
    Vec4 at;

    acts->mBody->mFlags |= 1;
    CorpseTakenPlace(acts, &to);
    at.x = EaseFIn(acts->mControl->mPosition.x, to.x, frames);
    at.z = EaseFIn(acts->mControl->mPosition.z, to.z, frames);
    acts->mControl->mStep.x += at.x - acts->mControl->mPosition.x;
    acts->mControl->mStep.z += at.z - acts->mControl->mPosition.z;
    control->mTurn.x = fn_7F173600(&control->mPosition, &control->mRotation, control->mMap, 0xF, control->xb4_, 1000.0f);
    if (acts->mControl->mFlags & 2) {
        at.y = EaseFIn(acts->mControl->mPosition.y, to.y, frames);
        if (fn_7F10B744(acts->mControl->mMap, &at, &acts->mControl->mPosition, 0xF, 0x20, 0x20)) {
            CorpseSlipsAway(acts);
            return 1;
        }
        acts->mControl->mPosition.y = at.y;
    }
    CorpseMoveTargets(acts);
    return 0;
}

/* It goes along with them, as steep as the ground is between the two. frames < 0: at once, and it isn't turned */
static s32 CorpseStayInHands(CorpseActs* acts, s32 frames) {
    Control* control = acts->mControl;
    Control* holder;
    s32 lies;
    f32 up;
    Vec4 to;
    Vec4 at;

    acts->mBody->mFlags |= 1;
    CorpseDraggedPlace(acts, &to);
    lies = 0;
    if (acts->mMotion == kMotionDraggedFaceDown || acts->mMotion == kMotionTakenFaceDown || acts->mMotion == kMotionPulledFaceDown) {
        lies = 1;
    } else if (acts->mMotion == kMotionDragged || acts->mMotion == kMotionPulled) {
        lies = 2;
    }
    if (frames >= 0) {
        if (acts->mMotion == kMotionDraggedFaceDown || acts->mMotion == kMotionPulledFaceDown) {
            acts->mControl->mTurn.y = acts->mControl->mRotation.y = ((Control*)acts->mTouch.mOther->x0_)->mRotation.y + 0x800;
        } else if (acts->mMotion == kMotionDraggedFront || acts->mMotion == kMotionDragged || acts->mMotion == kMotionPulledFront ||
                   acts->mMotion == kMotionPulled) {
            acts->mControl->mTurn.y = acts->mControl->mRotation.y = ((Control*)acts->mTouch.mOther->x0_)->mRotation.y;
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
        holder = (Control*)acts->mTouch.mOther->x0_;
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
            CorpseSlipsAway(acts);
            return 1;
        }
        acts->mControl->mPosition.y = at.y;
    }
    CorpseMoveTargets(acts);
    return 0;
}

/* 1: the one who held it let go, or puts it away */
static s32 CorpseIsLetGo(CorpseActs* acts) {
    if (acts->mTouch.xc_ & kGripEnds) {
        acts->mTouch.mOther = NULL;
        acts->mTouch.xc_ &= ~kGripEnds;
        CorpseDo(acts, CorpseIsDropped);
        return 1;
    }
    if (acts->mTouch.xc_ & kGripHidden) {
        CorpseStayInHands(acts, 0);
        acts->mTouch.mOther = NULL;
        acts->mTouch.xc_ &= ~kGripEnds;
        acts->mControl->mFlags |= 0x403;
        CorpseDo(acts, CorpseIsPutAway);
        return 1;
    }
    return 0;
}

static void CorpseActLies(CorpseActs* acts, s32 time) {
    acts->mFlags |= 1 | kActShakes1;
    acts->mControl->mStep = lbl_7F493220;
    if (time == 0) {
        if (acts->mLies == kLiesFaceDown) {
            CorpseMotion(acts, 0, kMotionLiesFaceDown, 0, 0xFFFFFF, 0);
        } else if (acts->mLies == kLiesFaceDown2) {
            CorpseMotion(acts, 0, kMotionLies2, 0, 0xFFFFFF, 40);
        } else {
            CorpseMotion(acts, 0, kMotionLies, 0, 0xFFFFFF, 0);
        }
        acts->mFlags |= kActMotionBegins;
        acts->mControl->mFlags |= 0x403;
    }
    if (time == 1) {
        CorpseMoveTargets(acts);
    }
    if (acts->mCheck(acts)) {
        return;
    }
}

static void CorpseMotion(CorpseActs* acts, s32 layer, s32 motion, s32 r6, u64 bones, s32 frames) {
    if (acts->mMotion != motion) {
        acts->mMotion = motion;
        fn_7F042C94(acts->mBody, layer, acts->mMotion, r6, bones, frames);
    }
}

static void CorpseIsHit(CorpseActs* acts, s32 time) {
    acts->mFlags |= 1 | kActShakes1 | kActIsHit;
    acts->mControl->mStep = lbl_7F493220;
    if (time == 0) {
        acts->mFlags |= kActShakesPart;
        acts->mControl->mFlags &= ~0x403;
    }
    CorpseMoveTargets(acts);
    if (acts->mCheck(acts)) {
        return;
    }
    if (time > 12) {
        CorpseDo(acts, CorpseActLies);
    }
}

#define SHAKE_AS_HELD(acts)                     \
    if ((acts)->mTouch.xc_ & kGripFront) {      \
        (acts)->mFlags |= kActShakes2;          \
    } else {                                    \
        (acts)->mFlags |= kActShakes3;          \
    }

static void CorpseIsTaken(CorpseActs* acts, s32 time) {
    Vec4 way;
    s32 yaw;

    acts->mFlags |= kActIsHeld | 0x20 | kActTargetsOff;
    if (CorpseIsRefused(acts->mActor) == 1) {
        if (time == 0) {
            lbl_80580B64->x87c_ |= 1;
        } else if (time == 2) {
            acts->mTouch.mOther = NULL;
            acts->mTouch.xc_ &= ~kGripEnds;
            acts->mTouch.xc_ &= ~kGripFront;
            acts->mFlags |= kActShakes1 | kActFalls | kActTargetsOff;
            acts->mTouch.xc_ = kGripFaceDown;
            acts->mLies = kLiesFaceDown;
            acts->xaa4_ = 1;
            CorpseDo(acts, CorpseActLies);
        }
        return;
    }
    SHAKE_AS_HELD(acts);
    if (time == 0) {
        PSVEC4Subtract((Control*)acts->mTouch.mOther->x0_, acts->mControl, &way);
        yaw = fn_7F174188(&way);
        if (acts->mLies == kLiesFaceDown) {
            if (acts->mTouch.xc_ & kGripFront) {
                CorpseMotion(acts, 0, kMotionTakenFrontFaceDown, 0, 0xFFFFFF, 300);
                acts->mControl->mTurn.y = yaw + 0x800;
                acts->mFallTime = 50;
            } else {
                CorpseMotion(acts, 0, kMotionTakenFaceDown, 0, 0xFFFFFF, 300);
                acts->mControl->mTurn.y = yaw;
                acts->mFallTime = 50;
            }
        } else if (acts->mLies == kLiesFaceDown2) {
            if (acts->mTouch.xc_ & kGripFront) {
                CorpseMotion(acts, 0, kMotionTakenFrontFaceDown, 0, 0xFFFFFF, 300);
                acts->mControl->mTurn.y = yaw + 0x800;
                acts->mFallTime = 50;
            } else {
                CorpseMotion(acts, 0, kMotionTakenFaceDown, 0, 0xFFFFFF, 300);
                acts->mControl->mTurn.y = yaw;
                acts->mFallTime = 50;
            }
        } else {
            if (acts->mTouch.xc_ & kGripFront) {
                CorpseMotion(acts, 0, kMotionTakenFront, 0, 0xFFFFFF, 300);
                acts->mControl->mTurn.y = yaw;
                acts->mFallTime = 90;
            } else {
                CorpseMotion(acts, 0, kMotionTaken, 0, 0xFFFFFF, 300);
                acts->mControl->mTurn.y = yaw + 0x800;
                acts->mFallTime = 50;
            }
        }
        acts->mControl->mFlags &= ~0x403;
        fn_7F11859C(acts->mControl);
    }
    if (CorpseIsLetGo(acts)) {
        return;
    }
    if (time > acts->mFallTime) {
        acts->mControl->mFlags |= 2;
    }
    if (time < 16) {
        if (CorpseMoveToHands(acts, 16 - time)) {
            return;
        }
    } else {
        s32 frames = fn_7F1738EC(acts->mBody->mMotion->mLayers);

        if (CorpseStayInHands(acts, frames)) {
            return;
        }
    }
    if (MOTION_ENDED(acts)) {
        acts->xaa4_ = 1;
        CorpseDo(acts, CorpseIsDragged);
    }
}

static void CorpseIsDragged(CorpseActs* acts, s32 time) {
    acts->mFlags |= kActIsHeld | kActTargetsOff;
    SHAKE_AS_HELD(acts);
    if (time == 0) {
        if (acts->mTouch.xc_ & kGripFront) {
            CorpseMotion(acts, 0, kMotionDraggedFront, 0, 0xFFFFFF, 40);
        } else if (LIES_FACE_DOWN(acts)) {
            CorpseMotion(acts, 0, kMotionDraggedFaceDown, 0, 0xFFFFFF, 40);
        } else {
            CorpseMotion(acts, 0, kMotionDragged, 0, 0xFFFFFF, 40);
        }
        acts->mControl->mFlags |= 2;
    }
    if (CorpseIsLetGo(acts)) {
        return;
    }
    if (time == 0) {
        if (CorpseStayInHands(acts, -1)) {
            return;
        }
    } else {
        if (CorpseStayInHands(acts, 0)) {
            return;
        }
    }
    if (acts->mTouch.xc_ & kGripPulled) {
        CorpseDo(acts, CorpseIsPulled);
    }
}

static void CorpseIsPulled(CorpseActs* acts, s32 time) {
    acts->mFlags |= kActIsHeld | kActTargetsOff;
    SHAKE_AS_HELD(acts);
    if (time == 0) {
        if (acts->mTouch.xc_ & kGripFront) {
            CorpseMotion(acts, 0, kMotionPulledFront, 0, 0xFFFFFF, 40);
        } else if (LIES_FACE_DOWN(acts)) {
            CorpseMotion(acts, 0, kMotionPulledFaceDown, 0, 0xFFFFFF, 40);
        } else {
            CorpseMotion(acts, 0, kMotionPulled, 0, 0xFFFFFF, 40);
        }
    }
    if (CorpseIsLetGo(acts)) {
        return;
    }
    if (CorpseStayInHands(acts, 0)) {
        return;
    }
    if (!(acts->mTouch.xc_ & kGripPulled)) {
        CorpseDo(acts, CorpseIsDragged);
    }
}

static s32 sHeight = 750;
static Vec4 sInFront = {0.0f, 0.0f, 100.0f, 0.0f};

/* 1: a point in front of its hips is above them (a guess: up or down depends on the model's axes) */
static s32 CorpseLooksDown(CorpseActs* acts) {
    Matrix matrix;
    Matrix* hips = &acts->mBody->mObject->mParts[0].mMatrix;

    TransformSet(hips);
    TransformMove(&sInFront);
    TransformGet2(&matrix);
    if (matrix.mRow[3].y > hips->mRow[3].y) {
        return 1;
    }
    return 0;
}

/* What it had falls down: its tag, or something else. */
#define DROP(acts)                                                                                                              \
    if ((acts)->mTag.mNumber >= 0 && (acts)->mTag.mPocket.mCount == 0) {                                                              \
        fn_7F14B02C(&(acts)->mTag.mPocket, &(acts)->mControl->mPosition, *(acts)->mCorpseFlags, (acts)->mTag.mNumber, 1.0f);            \
        (acts)->mTag.mIsShown = -1;                                                                                             \
    } else {                                                                                                                    \
        fn_7F14B18C(&(acts)->mDrops, &(acts)->mControl->mPosition, *(acts)->mCorpseFlags,                                       \
                    (acts)->mTouch.xc_ & kGripFront ? 1.0f : 2.0f);                                                             \
    }

/* From now on it lies there again. */
#define LIE_DOWN(acts)                          \
    (acts)->xaa4_ = 1;                          \
    if (CorpseLooksDown(acts)) {                \
        (acts)->mTouch.xc_ = kGripFaceDown;     \
        (acts)->mLies = kLiesFaceDown;          \
    } else {                                    \
        (acts)->mTouch.xc_ = kGripOnBack;       \
        (acts)->mLies = kLiesOnBack;            \
    }                                           \
    CorpseDo(acts, CorpseActLies)

static void CorpseIsDropped(CorpseActs* acts, s32 time) {
    acts->mFlags |= kActShakes1 | kActFalls | kActTargetsOff;
    if (time == 0) {
        if (acts->mTouch.xc_ & kGripFront) {
            CorpseMotion(acts, 0, kMotionDroppedFront, 0, 0xFFFFFF, 40);
        } else if (LIES_FACE_DOWN(acts)) {
            CorpseMotion(acts, 0, kMotionDroppedFaceDown, 0, 0xFFFFFF, 40);
        } else {
            CorpseMotion(acts, 0, kMotionDropped, 0, 0xFFFFFF, 40);
        }
        acts->mControl->mFlags &= ~0x403;
    }
    CorpseMoveTargets(acts);
    if (acts->mControl->mPosition.y - acts->mControl->mGround < 500.0f) {
        CorpseLieOnSlope(acts->mControl);
    }
    if (time == 30) {
        DROP(acts);
    }
    if (MOTION_ENDED(acts)) {
        LIE_DOWN(acts);
    }
}

static void CorpseIsPutAway(CorpseActs* acts, s32 time) {
    acts->mFlags |= kActIsHeld | kActTargetsOff;
    acts->mControl->mFlags |= 0x403;
    if (time == 0) {
        if (acts->mTouch.xc_ & kGripFront) {
            CorpseMotion(acts, 0, kMotionHidesFront, 0, 0xFFFFFF, 40);
        } else if (LIES_FACE_DOWN(acts)) {
            CorpseMotion(acts, 0, kMotionHidesFaceDown, 0, 0xFFFFFF, 40);
        } else {
            CorpseMotion(acts, 0, kMotionHides, 0, 0xFFFFFF, 40);
        }
        fn_7F11859C(acts->mControl);
    }
    if (!(acts->mTouch.xc_ & kGripHidden)) {
        CorpseDo(acts, CorpseFallsOut);
    } else if (MOTION_ENDED(acts)) {
        acts->xaa4_ = 1;
        CorpseDo(acts, CorpseIsHidden);
    }
}

static void CorpseIsHidden(CorpseActs* acts, s32 time) {
    acts->mFlags |= kActTargetsOff | kActHidden;
    acts->mControl->mStep = lbl_7F493220;
    acts->mControl->mFlags |= 0x403;
    if (time == 0) {
        if (acts->mMotion == kMotionHidesFaceDown) {
            CorpseMotion(acts, 0, kMotionHidden, 0, 0xFFFFFF, 0);
        } else {
            CorpseMotion(acts, 0, kMotionHidden, 0, 0xFFFFFF, 0);
        }
        acts->mFlags |= kActMotionBegins;
    }
    if (!(acts->mTouch.xc_ & kGripHidden)) {
        CorpseDo(acts, CorpseFallsOut);
    }
}

static void CorpseFallsOut(CorpseActs* acts, s32 time) {
    acts->mFlags |= kActFalls | kActTargetsOff;
    if (time > 140) {
        acts->mFlags |= kActShakes1;
    } else {
        acts->mControl->mFlags |= 0x403;
    }
    if (time == 0) {
        CorpseMotion(acts, 0, kMotionFallsOut, 0, 0xFFFFFF, 40);
    }
    CorpseMoveTargets(acts);
    if (acts->mControl->mPosition.y - acts->mControl->mGround < 500.0f) {
        CorpseLieOnSlope(acts->mControl);
    }
    if (time == 130) {
        DROP(acts);
    }
    if (MOTION_ENDED(acts)) {
        LIE_DOWN(acts);
    }
}

/* The first part that was hit, -1: none. */
static s32 CorpseFindHit(CorpseActs* acts) {
    s32 i;

    for (i = 0; i < kCorpseParts; i++) {
        if (acts->mParts[i].mTarget.mHit & 1) {
            return i;
        }
    }
    return -1;
}

static void CorpseForgetHits(CorpseActs* acts) {
    CorpsePart* part = acts->mParts;
    s32 i;

    for (i = 0; i < kCorpseParts; i++) {
        part->mTarget.mHit = 0;
        part->mTarget.mKind = 0;
        part++;
    }
    acts->mTarget.mHit = 0;
    acts->mTarget.mKind = 0;
}

static void CorpseGetFree(CorpseActs* acts) {
    CorpseForgetHits(acts);
    if (acts->mTouch.mOther != NULL) {
        acts->mTouch.mOther->xc_ |= 1;
        acts->mTouch.mOther = NULL;
        acts->mTouch.xc_ = 0;
    }
}

static void CorpseBleeds(CorpseActs* acts) {
    Target* target;

    if (acts->mActor->mOptions & kOptionNoBlood) {
        return;
    }
    target = acts->mHitTarget;
    ActorLink(acts->mActor, fn_7F1E50F0(&acts->mBody->mObject->mParts[acts->mHitPart].mMatrix, &target->x80_, &target->mDamage->x00_, 0, 0));
    if (acts->mScars != NULL) {
        fn_7F2D8350(acts->mScars, acts->mHitPart, &target->x80_, 50.0f);
    }
}

static s32 sParts[kCorpseParts] = {12, 4, 5, 8, 9, 13, 14, 17, 18, 2};

/* 1: it was hit, and moves */
static s32 CorpseTakeHits(CorpseActs* acts) {
    u64 kind;
    Corpse* self = acts->mActor;
    Target* target;
    s32 i;

    i = CorpseFindHit(acts);
    if (i >= 0) {
        target = &acts->mParts[i].mTarget;
        kind = target->mKind;
        acts->mHitPart = sParts[i];
        target->mKind = 0;
        acts->mHitTarget = target;
        CorpseGetFree(acts);
        if (self->mOptions & kOptionNoHits) {
            return 0;
        }
        if (kind & 0x40080000000000LL) {
            return 0;
        }
        if (kind & 2) {
            SoundPlayAt(0x86, &acts->mControl->mPosition, 1);
            fn_7F12BFFC(acts->mBody, acts->mHitPart, &acts->mHitTarget->x80_);
        } else if (kind & 0x800000004801CLL) {
            if (acts->mHitPart == 12 && (self->mOptions & kOptionMoves)) {
                self->mOptions &= ~kOptionMoves;
                self->mOptions &= ~kOptionActor1;
                self->mOptions &= ~kOptionActor2;
                if (self->mSpecial != NULL) {
                    ActorEndIfAlive(self->mSpecial);
                    self->mSpecial = NULL;
                }
                self->mFlags &= ~kCorpseAlwaysMoves;
                fn_7F173570();
            }
            CorpseBleeds(acts);
        }
        return 1;
    }
    target = &acts->mTarget;
    if (target->mHit & 1) {
        acts->mHitPart = 2;
        target->mKind = 0;
        acts->mHitTarget = target;
        CorpseGetFree(acts);
        return self->mOptions & kOptionNoHits ? 0 : 0;
    }
    return 0;
}

static s32 CorpseCheck(CorpseActs* acts) {
    if (acts->mTouch.mOther != NULL) {
        acts->mTarget.mHit = 0;
        CorpseForgetHits(acts);
        CorpseDo(acts, CorpseIsTaken);
        acts->mFlags |= kActIsHeld | kActTargetsOff;
        return 1;
    }
    if (CorpseTakeHits(acts)) {
        CorpseDo(acts, CorpseIsHit);
        acts->mFlags |= kActIsHit | kActTargetsOff;
        return 1;
    }
    return 0;
}

static void CorpseRunAct(Corpse* self) {
    CorpseActs* acts = &self->mActs;
    CorpseAct act;
    s32 time;

    self->mBody.mFlags = 0;
    self->mActs.xaa4_ = 0;
    self->mActs.mFlags = 0;
    time = self->mActs.mActTime++;
    act = self->mActs.mAct;
    if (act == NULL) {
        return;
    }
    act(acts, time);
    if (!(self->mControl.mFlags & 2)) {
        if (self->mControl.mOnGround & 1) {
            self->mControl.mStep.y = 0.0f;
        }
        self->mControl.mStep.y -= 64.0f;
    } else {
        self->mControl.mStep.y = acts->mBody->mHeight - acts->mHeight;
    }
    if (acts->mFlags & kActTargetsOff) {
        acts->mTarget.mFlags |= kTargetOff;
    } else {
        acts->mTarget.mFlags &= ~kTargetOff;
    }
    if (acts->mFlags & kActHidden) {
        if (acts->mBody->mShadow == NULL) {
            acts->mBody->mObject->mFlags |= 0x3000;
        } else {
            acts->mBody->mShadow->mFlags |= 0x300;
        }
    } else {
        if (acts->mBody->mShadow == NULL) {
            acts->mBody->mObject->mFlags &= ~0x3000;
        } else {
            acts->mBody->mShadow->mFlags &= ~0x300;
        }
    }
    if (acts->mBody->mMotion->x5c_ != 0) {
        acts->mFlags |= kActMotionBegins;
        acts->mControl->mTurn.y += acts->mBody->mMotion->x5c_;
        acts->mControl->mTurn.y &= 0xFFF;
        acts->mControl->mRotation.y = acts->mControl->mTurn.y;
        acts->mBody->mMotion->x5c_ = 0;
    }
}

#define SET_STATE(self, state)  \
    (self)->mState = state;     \
    (self)->mStateTime = 0

static void CorpseStateLies(Corpse* self) {
    if (self->mLife <= 0) {
        self->mActs.mTarget.mFlags |= kTargetOff;
        self->mFlags |= kCorpseIsDead;
        SET_STATE(self, kStateFades);
    } else if (self->mActs.mFlags & kActIsHit) {
        self->mFlags |= kCorpseMoves;
        SET_STATE(self, kStateIsHit);
    } else if (self->mActs.mFlags & kActIsHeld) {
        self->mFlags |= kCorpseMoves;
        SET_STATE(self, kStateIsHeld);
    } else {
        self->mStateTime++;
    }
}

static void CorpseStateIsHit(Corpse* self) {
    if (!(self->mActs.mFlags & kActIsHit)) {
        self->mFlags &= ~kCorpseMoves;
        SET_STATE(self, kStateLies);
    } else if (self->mActs.mFlags & kActIsHeld) {
        SET_STATE(self, kStateIsHeld);
    } else {
        self->mStateTime++;
    }
}

static void CorpseStateIsHeld(Corpse* self) {
    if ((self->mActs.mFlags & kActFalls) && self->mActs.xaa4_ == 1) {
        self->mFlags &= ~kCorpseMoves;
        SET_STATE(self, kStateLies);
    } else {
        self->mStateTime++;
    }
}

/* It gets dark, and is gone. */
static void CorpseStateFades(Corpse* self) {
    if (self->mStateTime < 60) {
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
    if (self->mStateTime > 60) {
        self->mFlags |= kCorpseEnds;
        SET_STATE(self, kStateEnds);
        ActorEnd(self);
    } else {
        self->mStateTime++;
    }
}

static void CorpseRunState(Corpse* self) {
    switch (self->mState) {
    case kStateLies:
        CorpseStateLies(self);
        break;
    case kStateIsHit:
        CorpseStateIsHit(self);
        break;
    case kStateIsHeld:
        CorpseStateIsHeld(self);
        break;
    case kStateFades:
        CorpseStateFades(self);
        break;
    case kStateEnds:
        break;
    }
}

/* It lies still only when nothing of this is so. */
#define MOVES(self) \
    (((self)->mFlags & (kCorpseMoves | kCorpseAlwaysMoves)) || ((self)->mActs.mFlags & kActMotionBegins) || (self)->mShakes == 0)

static void CorpseShake(Corpse* self) {
    if (!MOVES(self)) {
        return;
    }
    if (self->mActs.mFlags & kActShakes1) {
        fn_7F2D2900(self->mActs.mShake, 0);
    } else if (self->mActs.mFlags & kActShakes2) {
        fn_7F2D2900(self->mActs.mShake, 1);
    } else if (self->mActs.mFlags & kActShakes3) {
        fn_7F2D2900(self->mActs.mShake, 2);
    } else {
        fn_7F2D2900(self->mActs.mShake, -1);
    }
    if (self->mActs.mFlags & kActShakesPart) {
        s32 part = self->mActs.mHitPart;

        if (part == 2 || part == 12 || part == 0 || part == 1) {
            fn_7F2D2D64(self->mActs.mShake, -1);
        } else {
            fn_7F2D2D64(self->mActs.mShake, part);
        }
    }
    self->mShakes = fn_7F2D1DE0(self->mActs.mShake);
}

static void CorpseMove(Corpse* self) {
    if (!(self->mFlags & kCorpseEnds)) {
        self->mActs.mHeight = self->mActs.mBody->mHeight;
        if (MOVES(self)) {
            if (CorpseIsRefused(self) != 1) {
                fn_7F04291C(&self->mBody);
                self->mControl.mHeight = self->mActs.mBody->mHeight;
                fn_7F023170(&self->mControl);
                fn_7F0429C4(&self->mBody);
                self->mBody.mObject->mFlags |= 0x1000000;
                MotionSetSounds(self->mBody.mMotion, gCurrentMap, 1, (u32)self->mControl.mGroundKinds[0] >> 28, 0);
            }
        } else {
            if (!(self->mFlags & kCorpseInArea)) {
                self->mBody.mObject->mFlags &= ~0x1000000;
            }
        }
        CorpseShake(self);
        LightsAt(&self->mControl.mPosition, &self->mLighting, &self->mBody.mObject->mLights);
    }
}

static void CorpseCallScript(Corpse* self, s32 which) {
    fn_7F174790(self->mScripts[which], NULL);
    self->mScripts[which] = 0;
}

static void CorpseCallIfHit(Corpse* self) {
    if (self->mActs.mFlags & kActIsHit) {
        CorpseCallScript(self, 0);
    }
}

/* Tells Snake's actor when he is close and nothing is between them. */
static void CorpseFindSnake(Corpse* self) {
    Vec4* at = &self->mControl.mPosition;
    f32 x, y, z;

    x = at->x - gSnakePosition.x;
    if (x > 750.0f || x < -750.0f) {
        return;
    }
    z = at->z - gSnakePosition.z;
    if (z > 750.0f || z < -750.0f) {
        return;
    }
    y = at->y - gSnakePosition.y;
    if (y < -1250.0f || y > 0.0f) {
        return;
    }
    if (fn_7F10B744(gSnakeControl->mMap, at, &gSnakePosition, 0xF, 0x10, 0x10)) {
        return;
    }
    gSnakeStatus |= 0x400000000000LL;
}

static void CorpseUpdateArea(Corpse* self) {
    if (fn_7F173A00(&self->mControl, 0x3E61A2)) {
        self->mFlags |= kCorpseInArea;
    } else {
        self->mFlags &= ~kCorpseInArea;
    }
}

static void CorpseFrame(Corpse* self) {
    CorpseMove(self);
    CorpseUpdateArea(self);
    CorpseFindSnake(self);
    CorpseRunState(self);
    if (!(self->mFlags & kCorpseIsDead)) {
        CorpseRunAct(self);
        CorpseCallIfHit(self);
    }
    if (self->mModel == 0x5292DF && (self->mActs.mTouch.xc_ & kGripPulled)) {
        Message message;
        s32 words[5];

        message.mTo = 0x3C4E80;
        message.mWordCount = 5;
        message.mWords = words;
        message.mWords[0] = 3;
        message.mWords[1] = self->mControl.mPosition.x;
        message.mWords[2] = self->mControl.mPosition.y;
        message.mWords[3] = self->mControl.mPosition.z;
        message.mWords[4] = -1;
        MessageSend(&message);
    }
}

static void CorpseUpdate(Corpse* self) {
    CorpseFrame(self);
}

static void CorpseEnd(Corpse* self) {
    if (self->mEnds != NULL) {
        self->mEnds(self->mData, &self->mBody, &self->mControl);
    }
    fn_7F2D23E8(self->mActs.mShake);
    if (!ActorIsEndedByLevel(self) && self->mActs.mScars != NULL) {
        ActorEndNow(self->mActs.mScars);
    }
    if (self->xed4_ != NULL) {
        TagNameEnd(self->xed4_);
    }
    fn_7F2F6F10(&self->mBody);
    ZoneUserRemove(&self->mZoneUser);
    fn_7F023E10(&self->mControl);
    fn_7F042AAC(&self->mBody);
    TargetEnd(&self->mActs.mTarget);
    if (self->mBlink != NULL) {
        BlinkFree(self->mBlink);
    }
}

static s32 CorpseInitPlace(Corpse* self, Vec4* position, Angles* rotation) {
    self->mState = kStateLies;
    self->mControl.mPosition = *position;
    self->mControl.mRotation = *rotation;
    fn_7F023FB4(&self->mControl, sHeight, 100.0f + self->mControl.mPosition.y);
    self->mActs.mCheck = CorpseCheck;
    return 0;
}

/* from: a body whose pose it takes over, or NULL. */
static void CorpseInitPose(Corpse* self, Body* from, s32 motion, s32 lies) {
    CorpseActs* acts = &self->mActs;

    self->mActs.mMotion = motion;
    fn_7F042C94(&self->mBody, 0, motion, 0, 0xFFFFFF, 0);
    if (from != NULL) {
        fn_7F173CD0(from->mObject, self->mBody.mObject);
        memcpy(self->mBody.mMotion->mPose, from->mMotion->mPose, 21 * sizeof(Vec4));
        TransformMake(&self->mControl.mPosition, &self->mControl.mRotation);
        TransformToObject(self->mBody.mObject);
        fn_7F04291C(&self->mBody);
    } else {
        self->mControl.x38_[1] = self->mControl.mPosition.y;
        fn_7F04291C(&self->mBody);
        self->mControl.mHeight = self->mBody.mHeight;
        fn_7F023170(&self->mControl);
        fn_7F0429C4(&self->mBody);
    }
    LightsAt(&self->mControl.mPosition, &self->mLighting, NULL);
    CorpseDo(acts, CorpseActLies);
    acts->mLies = lies;
}

static void CorpseHit(Target* attack, Target* target, void* data) {
    if ((target->mHit & 1) && (attack->mFlags & 1)) {
        target->mDamage->x00_ = attack->mDamage->x00_;
    }
}

static void CorpseInitTargets(Corpse* self, s32 lies) {
    Target* target;
    Target* whole;
    CorpseActs* acts = &self->mActs;
    CorpsePart* part;
    s32 i;
    Target* first = &self->mActs.mTarget;
    Vec4 size;
    Vec4 offset;

    size.x = size.z = 1000.0f;
    size.y = 500.0f;
    TargetInit(first, 0x2040011, 0, 2, &size, &lbl_7F493220);
    TargetSetKind(first, 0);
    whole = &acts->mTarget;
    TargetSetDamage(whole, &acts->mDamage, 1, 5, 3, 3, &lbl_7F493220);
    for (i = 0; i < kCorpseParts; i++) {
        part = &acts->mParts[i];
        target = &part->mTarget;
        part->mPart = sParts[i];
        switch (i) {
        case 0:
            size.x = size.z = 96.0f;
            size.y = 130.0f;
            offset.x = offset.z = 0.0f;
            offset.y = 30.0f;
            part->mOrder = 1;
            break;
        case 1:
        case 2:
        case 3:
        case 4:
            size.x = size.z = 96.0f;
            size.y = 130.0f;
            offset.x = offset.z = 0.0f;
            offset.y = 30.0f;
            part->mOrder = 2;
            break;
        case 5:
        case 6:
            size.x = 85.0f;
            size.z = 120.0f;
            size.y = 200.0f;
            offset.x = offset.z = -10.0f;
            offset.y = -200.0f;
            part->mOrder = 2;
            break;
        case 7:
        case 8:
            size.x = 85.0f;
            size.z = 120.0f;
            size.y = 250.0f;
            offset.x = offset.z = -20.0f;
            offset.y = -250.0f;
            part->mOrder = 2;
            break;
        case 9:
            size.x = 200.0f;
            size.z = 200.0f;
            size.y = 300.0f;
            offset.x = offset.z = 0.0f;
            offset.y = 0.0f;
            part->mOrder = 3;
            break;
        }
        TargetInit(target, 0x2004011, 0, 2, &size, &offset);
        TargetSetKind(target, 0);
        TargetSetDamage(target, &part->mDamage, 1, 5, 3, 3, &lbl_7F493220);
        TargetSetFunc(target, CorpseHit, self);
        TargetAddParts(whole, target, 1, part->mOrder);
    }
    TargetSetTouch(whole, &acts->mTouch, (s32)&self->mControl, (s32)&self->mBody);
    TargetAdd(whole);
    whole->mFlags |= 0x100;
    CorpseMoveTargets(&self->mActs);
    self->mControl.mFlags |= 0x403;
    if (lies == kLiesFaceDown || lies == kLiesFaceDown2) {
        self->mActs.mTouch.xc_ = kGripFaceDown;
    } else {
        self->mActs.mTouch.xc_ = kGripOnBack;
    }
}

static s32 CorpseInit(Corpse* self, s32 name, Body* from, Vec4* position, Angles* rotation, s32 model, s32 shadow, s32 lies, s32 motion,
                      void* scars, void* data, CorpseFunc begins, CorpseFunc ends, s32 options, WatcherPocket* drops, s32 motions, Vec4* places,
                      s32 last) {
    Control* control;
    Body* body;
    CorpseActs* acts;
    Object* object;
    s32 first;
    void* special;
    s32 i;

    self->mFlags = 0;
    self->mOptions = options;
    if (options & kOptionMoves) {
        self->mFlags |= kCorpseAlwaysMoves;
    }
    if (options & kOptionInArea) {
        self->mFlags |= kCorpseInArea;
    }
    acts = &self->mActs;
    control = acts->mControl = &self->mControl;
    body = acts->mBody = &self->mBody;
    fn_7F022FB4(control, name, 0, 0);
    fn_7F023EA8(control);
    fn_7F023F7C(control, 1200, 450, 550);
    control->mPosition = *position;
    fn_7F023FB4(control, sHeight, 100.0f + control->mPosition.y);
    fn_7F023FEC(control);
    fn_7F023FCC(control);
    control->mFlags |= 4;
    control->x9c_ |= 0x20;
    ZoneUserSet(&self->mZoneUser, control, 0, 0, 4);
    ZoneUserAdd(&self->mZoneUser);
    if (shadow != 0) {
        fn_7F04272C(body, model, 0x1000022);
        BodyNothing(body, shadow, 0x10);
        body->mObject->mFlags |= 0x3000;
    } else {
        fn_7F04272C(body, model, 0x1000022);
    }
    fn_7F042B20(body, &self->mLighting);
    fn_7F042C2C(body, 1, motions, 0x20000);
    fn_7F042B6C(body, &control->mStep);
    fn_7F042C94(body, 0, 0, 0, 0xFFFFF, 0);
    fn_7F023E5C(control, body);
    fn_7F042C94(acts->mBody, 0, 0, 0, 0xFFFFFF, 0);
    acts->mActor = self;
    if (CorpseInitPlace(self, position, rotation) < 0) {
        return -1;
    }
    first = kMotionLies;
    if (lies == kLiesFaceDown) {
        first = kMotionLiesFaceDown;
    }
    if (motion > 2) {
        first = motion;
    }
    CorpseInitPose(self, from, first, lies);
    acts->mShake = fn_7F2D2410(control, body);
    acts->xa7c_ = 0;
    self->mShakes = 0;
    self->mControl.mTurn = *rotation;
    self->mControl.mRotation = self->mControl.mTurn;
    fn_7F023EA8(&self->mControl);
    CorpseInitTargets(self, lies);
    self->mLife = 300;
    self->xe90_ = 0;
    self->mActs.mScars = scars;
    object = self->mBody.mObject;
    if (scars != NULL) {
        fn_7F2D86D0(scars, object);
    }
    if ((options & kOptionScars) && scars == NULL) {
        self->mActs.mScars = fn_7F2D8CF0(body->mObject, model);
    }
    self->mModel = model;
    self->mData = data;
    self->mBegins = begins;
    self->mEnds = ends;
    if (self->mBegins != NULL) {
        begins(self->mData, body, control);
    }
    self->mSpecial = NULL;
    if (options & kOptionActor1) {
        special = self->mSpecial = NewSleepZs(&acts->mBody->mObject->mParts[12].mMatrix);
        ActorLink(self, special);
    } else if (options & kOptionActor2) {
        special = self->mSpecial = NewDizzyStars(&acts->mBody->mObject->mParts[12].mMatrix, &control->mMapBit);
        ActorLink(self, special);
    }
    if (options & kOptionActor3) {
        self->xe94_ = 1;
        ActorLink(self, fn_7F206B10(acts->mBody->mObject, acts->mControl, model, &self->xe94_));
    }
    fn_7F105008(control->mMap, (BoxWatch*)((ControlZones*)control)->xe0_);
    CorpseUpdateArea(self);
    if (!(self->mFlags & kCorpseInArea)) {
        self->mBody.mObject->mFlags &= ~0x1000000;
    }
    if (drops != NULL) {
        acts->mDrops = *drops;
    } else {
        acts->mDrops.mCount = acts->mDrops.mMost = 0;
    }
    self->mActs.mCorpseFlags = &self->mFlags;
    for (i = 0; i < 4; i++) {
        acts->mTakenPlaces[i] = *places++;
    }
    for (i = 0; i < 4; i++) {
        acts->mDraggedPlaces[i] = *places++;
    }
    if (last != 0) {
        NewBlinker();
        if ((self->mBlink = BlinkNew(body->mShadow, last, 0)) == NULL) {
            return -1;
        }
        BlinkSet(self->mBlink, 0, 0, 0);
    } else {
        self->mBlink = NULL;
    }
    ActorEndOn(self, name);
    return 0;
}

/* By how it lies and is held, see CorpseTakenPlace; the second half for CorpseDraggedPlace. */
static Vec4 sPlaces[8] = {{0.0f, -421.119f, 1192.692f, 0.0f},
                          {26.483f, -393.755f, 940.002f, 0.0f},
                          {0.0f, -346.867f, 1192.629f, 0.0f},
                          {45.761f, -317.266f, 946.003f, 0.0f},
                          {0.0f, -382.115f, 422.438f, 0.0f},
                          {0.0f, -113.487f, 291.057f, 0.0f},
                          {0.0f, -294.03f, 463.501f, 0.0f},
                          {0.0f, 0.0f, 0.0f, 0.0f}};

void* NewCorpse(s32 name, s32 where) {
    Corpse* self;
    Body* body;
    s32 model, lies, shadow, motion, options, motions, last;
    Vec4* places;
    char* at;
    s32 i;
    Vec4 readPlaces[8];
    WatcherPocket drops;
    Vec4 position;
    Angles rotation;

    model = ScriptNumber('m', 0);
    if (model == 0) {
        return NULL;
    }
    lies = ScriptNumber('d', 0);
    at = ScriptFind('p');
    if (at != NULL) {
        ScriptVector(at, &position);
    } else {
        return NULL;
    }
    at = ScriptFind('r');
    if (at != NULL) {
        ScriptShorts(at, &rotation.x);
    } else {
        return NULL;
    }
    if (ScriptFind('f') != NULL) {
        if (fn_7F174860(readPlaces) != 7) {
            return NULL;
        }
        places = readPlaces;
    } else {
        places = sPlaces;
    }
    motion = ScriptNumber('n', 0);
    options = ScriptNumber('s', 0);
    shadow = ScriptNumber('e', 0);
    motions = ScriptNumber('l', NameHash("corps"));
    last = ScriptNumber('a', 0);
    if (ScriptFind('q') != NULL) {
        fn_7F14AFB0(&drops, name);
    } else {
        drops.mCount = drops.mMost = 0;
    }
    self = ActorNew(6, 0x4000, sizeof(Corpse), 0x30);
    if (self != NULL) {
        ActorSetFuncs(self, (ActorFunc)CorpseUpdate, (ActorFunc)CorpseEnd);
        self->mActor.mFlags |= 0x80;
        self->mActor.mSibling = NULL;
        self->mActor.mOwner = NULL;
        self->mActor.mChild = NULL;
        self->mActor.mMessage = ActorDefaultMessage;
        for (i = 0; i < 4; i++) {
            self->mScripts[i] = 0;
        }
        if (ScriptFind('b') != NULL) {
            for (i = 0; i < 4; i++) {
                if (ScriptMore() == NULL) {
                    break;
                }
                self->mScripts[i] = ScriptNextNumber();
            }
        }
        if (CorpseInit(self, name, NULL, &position, &rotation, model, shadow, lies, motion, NULL, NULL, NULL, NULL, options, &drops, motions,
                       places, last) < 0) {
            ActorEnd(self);
            return NULL;
        }
        self->xed4_ = NULL;
        body = &self->mBody;
        if (ScriptFind('j') != NULL) {
            s32 level = 0;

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
            ScriptMore();
            self->mActs.mTag.mPocket.mScripts[0] = ScriptNextNumber();
            at = ScriptNextBlock();
            for (i = 0; i < level; i++) {
                at = ScriptNextBlock();
            }
            ScriptGoOnAt(at);
            self->mActs.mTag.mNumber = ScriptNextNumber();
            self->mActs.mTag.mPocket.mName = ScriptNextString();
            ScriptNextString();
            ScriptNextNumber();
            self->mActs.mTag.mPocket.mChances[0] = 100;
            self->mActs.mTag.mPocket.mMost = 1;
            self->mActs.mTag.mPocket.mCount = 0;
            if (fn_7F37CE50(self->mActs.mTag.mNumber)) {
                self->mActs.mTag.mPocket.mCount = 1;
            } else {
                self->mActs.mTag.mIsShown = 1;
                ActorLink(self, fn_7F2136D0(body, 0x938048, &lbl_7F493220, &self->mActs.mTag.mIsShown));
            }
        } else {
            self->mActs.mTag.mNumber = -1;
            self->mActs.mTag.mPocket.mMost = 0;
            self->mActs.mTag.mPocket.mCount = 0;
        }
    }
    return self;
}
