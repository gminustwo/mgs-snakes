#include "Game/StormActs.h"

#include "Engine/Math.h"
#include "Engine/Transform.h"
#include "Engine/Vector.h"
#include "Game/Cartridges.h"
#include "Game/Effects.h"
#include "Game/Ground.h"
#include "Game/GunShots.h"
#include "Game/HungModel.h"
#include "Game/SoundPlace.h"
#include "Game/Status.h"
#include "Game/StormTools.h"
#include "Sdk/MTX.h"

/* What the guards that hunt Snake as a group do: WatcherActs.mFunc for each order. Each begins its motion in its first frame, then lets
 * mCheck and mObey break it off; at the motion's end he goes back to standing. What the motions show is mostly a guess. */

enum { kAllBones = 0xFFFFFF };      /* for a motion */

enum {                              /* WatcherActs.mTraits: kinds of guards that move in their own way */
    kTraitShield = 0x8,             /* he has a second motion on his upper body (guesses, all four) */
    kTraitB = 0x10,
    kTraitD = 0x100,
    kTraitC = 0x4000,
    kTraitThrows = 0x20
};

enum {                              /* the ways to throw something */
    kThrowHigh = 0,
    kThrowPlain = 1,
    kThrowLow = 2,
    kThrowGas = 3,                  /* (a guess) */
    kShootGrenade = 4,              /* from the gun */
    kThrowIndoors = 5               /* a guess: the zone has 0x48 in its flags */
};

enum { kHand = 6, kHeldModel = 0x1AAAE, kThrowVoice = 0x128 };

#define MOTION_ENDED(acts) ((acts)->mBody->mMotion->mLayers->mFlags & 4)
#define MOTION_TURNS(acts) ((acts)->mBody->mMotion->mLayers->mFlags & 5)

/* The places that one of them throws to at once. */
Vec4 gStormThrowAt[3] = {{6750.0f, 0.0f, 2000.0f, 0.0f}, {7250.0f, 0.0f, 500.0f, 0.0f}, {6750.0f, 0.0f, -1000.0f, 0.0f}};

/* What he throws is in his hand, */
#define TAKE_THING(acts)                                                                                              \
    if ((acts)->x1190_ == NULL) {                                                                                     \
        ActorLink((acts)->mActor,                                                                                     \
                  (acts)->x1190_ = NewHungModel((acts)->mBody, kHand, &lbl_7F493220, &gNoAngles, kHeldModel));        \
    }

/* and no longer. */
#define DROP_THING(acts)                                                                                              \
    if ((acts)->x1190_ != NULL) {                                                                                     \
        ActorEndIfAlive((acts)->x1190_);                                                                              \
        (acts)->x1190_ = NULL;                                                                                        \
    }

#define SHOW_MAGAZINE(acts)                                                                                           \
    if ((acts)->mTraits & kTraitShield) {                                                                             \
        (acts)->mFace->mHasMagazine = 1;                                                                              \
    }

/* His eyes as they were. */
#define FACE_BACK(acts)                                                                                               \
    if ((acts)->mTraits & kTraitB) {                                                                                  \
        (acts)->mFace->xa8_ = 0;                                                                                      \
    } else if ((acts)->mMotion != 0xFC) {                                                                             \
        (acts)->mFace->xa8_ = 1;                                                                                      \
    }

static void Say(s32 sound, WatcherActs* acts) {
    if (!GameStatus(0x80000000)) {
        SoundPlayAt(sound + acts->mFiles->x18_[3] % 4, &acts->mControl->mPosition, 0);
    }
}

static void LayerOff(WatcherActs* acts, s32 layer) {
    acts->mBody->mMotion->mLayers[layer].mFlags &= 0x7FFFFFFF;
}

/* The upper body's own motion. */
static void UpperBody(WatcherActs* acts) {
    fn_7F115B94(acts, 1, 0xF4, 0, 0x1FFE, 40);
    acts->mBody->mMotion->mLayers[1].mFlags |= 0x80000000;
}

/* Something flies from his hand to that place; to where Snake is for the kinds below 3. If something is in the way it goes over that or
 * past it. */
static s32 ThrowThing(WatcherActs* acts, Vec4* to, s32 kind) {
    Vec4 sides[2];
    Vec4 ends[2];
    Vec4 from;
    Vec4 way;
    Vec4 over;
    Vec4 at;
    Vec4 high;
    Angles turn;
    f32 height;
    s16 yaw;
    s32 i;

    MatrixGetPlace(&acts->mBody->mObject->mParts[kHand].mMatrix, &from);
    if (kind == kShootGrenade) {
        Vec4 muzzle = {19.5f, -653.0f, 29.5f, 0.0f};

        TransformSet(&acts->mBody->mObject->mParts[kHand].mMatrix);
        TransformPoints(&muzzle, &from, 1);
    }
    at = lbl_80580A90;
    high = lbl_80580A90;
    high.y = 10.0f + gSnakeControl->mGround;
    PSVEC4Subtract(&lbl_80580A90, &from, &way);
    if (kind == kThrowGas || kind == kShootGrenade || kind == kThrowIndoors) {
        at = *to;
        high = *to;
        high.y = 10.0f + gSnakeControl->mGround;
        PSVEC4Subtract(to, &from, &way);
    }
    yaw = VecYaw(&way);
    height = VecLength(&way) / 6.0f;
    turn.x = 0;
    turn.y = yaw;
    turn.z = 0;
    switch (kind) {
    case kThrowHigh:
        height = 100.0f;
        at = high;
        break;
    case kThrowLow:
        height = 100.0f;
        break;
    case kThrowPlain:
    case kThrowGas:
    case kShootGrenade:
    case kThrowIndoors:
        if (fn_7F10B744(gSnakeControl->mMap, &from, &high, 0xF, 0x10000, 0x20)) {
            over = high;
            over.y += 1250.0f;
            if (!fn_7F10B744(gSnakeControl->mMap, &from, &over, 0xF, 0x10000, 0x20)) {
                at = over;
                height = 1000.0f;
            } else {
                sides[0] = sides[1] = lbl_7F493220;
                sides[0].x = 1000.0f;
                sides[1].x = -1000.0f;
                TransformMake(&high, &turn);
                TransformPoints(sides, ends, 2);
                for (i = 0; i < 2; i++) {
                    if (!fn_7F10B744(gSnakeControl->mMap, &from, &ends[i], 0xF, 0x10000, 0x20)) {
                        at = ends[i];
                        break;
                    }
                }
            }
        }
        break;
    }
    switch (kind) {
    case kThrowHigh:
        fn_7F384AF4(&from, &at, height, 1, 120, 0);
        break;
    case kShootGrenade:
        fn_7F384AF4(&from, &at, 100.0f, 1, -1, 3);
        break;
    case kThrowIndoors:
        fn_7F384AF4(&from, &at, 2000.0f, 1, 120, 4);
        break;
    default:
        fn_7F384AF4(&from, &at, height, 1, 180, 0);
        break;
    }
    return 0;
}

void fn_7F37B5FC(WatcherActs* acts, s32 time) {
    s32 isOwn = 0;

    if (acts->mCheck(acts)) {
        return;
    }
    if (acts->mWantedYaw >= 0) {
        acts->mControl->mTurn.y = acts->mWantedYaw;
    } else {
        fn_7F11599C(acts, fn_7F1263C4);
        return;
    }
    if (acts->mOrders != acts->xfd8_) {
        if (acts->mObey(acts)) {
            return;
        }
    }
    fn_7F115CE4(acts, 3);
    if (acts->mTraits & kTraitD) {
        fn_7F115CE4(acts, 0x80000000000000LL);
    }
    if (acts->mWantedYaw >= 0) {
        switch (acts->xf4e_) {
        case kGoesFast:
            if (acts->mHeldTime != 0) {
                acts->mHeldTime--;
                if (acts->mTraits & kTraitC) {
                    acts->mMotion = 0x161;
                } else {
                    acts->mMotion = 0x3F;
                }
            } else if (acts->mTraits & kTraitC) {
                acts->mMotion = 0x15F;
            } else {
                acts->mMotion = 0x3E;
            }
            break;
        case kGoesRunning:
            if (acts->mTraits & kTraitC) {
                acts->mMotion = 0x16B;
            } else {
                acts->mMotion = 2;
            }
            break;
        case kGoesAiming:
            if (acts->mTraits & kTraitC) {
                acts->mMotion = 0x15C;
            } else {
                acts->mMotion = 0x65;
            }
            break;
        case kGoesLeft:
            if (acts->mTraits & kTraitC) {
                acts->mMotion = 0x15E;
            } else {
                acts->mMotion = 0x42;
            }
            break;
        case kGoesRight:
            if (acts->mTraits & kTraitC) {
                acts->mMotion = 0x15D;
            } else {
                acts->mMotion = 0x43;
            }
            break;
        case kGoesBack:
            if (acts->mTraits & kTraitC) {
                acts->mMotion = 0x15B;
            } else {
                acts->mMotion = 0x4D;
            }
            break;
        case kGoesSneaking:
            acts->mMotion = 0xEE;
            break;
        case kGoesSlowly:
            if (acts->mTraits & kTraitC) {
                acts->mMotion = 0x16E;
            } else {
                acts->mMotion = 0x12;
            }
            break;
        default:
            acts->mMotion = 0x65;
            break;
        }
        acts->mWantedYaw &= 0xFFF;
    }
    if (acts->mTraits & kTraitShield) {
        switch (acts->mMotion) {
        case 2:
        case 0x3E:
            acts->mMotion = 0xF3;
            LayerOff(acts, 1);
            break;
        case 0x65:
            acts->mMotion = 0xF2;
            LayerOff(acts, 1);
            break;
        default:
            isOwn = 1;
            break;
        }
    } else if (acts->mTraits & kTraitD) {
        switch (acts->mMotion) {
        case 0x3E:
            acts->mMotion = 0x14D;
            LayerOff(acts, 1);
            break;
        case 0x65:
            acts->mMotion = 0x149;
            LayerOff(acts, 1);
            break;
        case 0x42:
            acts->mMotion = 0x14B;
            break;
        case 0x43:
            acts->mMotion = 0x14C;
            break;
        case 0x4D:
            acts->mMotion = 0x14A;
            break;
        }
    }
    if (time == 0 || acts->mNumbers[0] != acts->mMotion) {
        fn_7F115B94(acts, 0, acts->mMotion, 0, kAllBones, 40);
        fn_7F12AB7C(&acts->mTarget, 0);
        if (isOwn) {
            UpperBody(acts);
        } else {
            LayerOff(acts, 1);
        }
        if (acts->mTraits & kTraitC && acts->mMotion == 0x15F) {
            fn_7F110BF4(acts->mBody->mMotion, 3.0f);
        } else if (acts->xf4e_ == kGoesFast || acts->xf4e_ == kGoesRunning) {
            if (acts->mTraits & kTraitShield) {
                fn_7F110BF4(acts->mBody->mMotion, 4.5f);
            } else {
                fn_7F110BF4(acts->mBody->mMotion, 3.0f);
            }
        } else {
            fn_7F110BF4(acts->mBody->mMotion, 5.0f);
        }
    }
    if (acts->xf4e_ != kGoesFast && acts->xf4e_ != kGoesRunning && acts->xf4e_ != kGoesSlowly) {
        acts->mStepYaw = acts->xf52_;
    }
}

void fn_7F37BA74(WatcherActs* acts, s32 time) {
    acts->mSlow = 0.2f;
    acts->mControl->mStep = lbl_7F493220;
    fn_7F115CE4(acts, 1);
    if (acts->mTraits & kTraitShield) {
        fn_7F115CE4(acts, 0x80001);
        if (time == 22) {
            TAKE_THING(acts);
        }
        if (time > 22 && time < 153) {
            acts->mFace->mHasMagazine = 0;
        } else {
            acts->mFace->mHasMagazine = 1;
        }
    } else {
        if (time > 5 && time < 149) {
            fn_7F115CE4(acts, 0x80001);
        }
        if (time == 33) {
            TAKE_THING(acts);
        }
    }
    if (acts->mCheck(acts)) {
        SHOW_MAGAZINE(acts);
        DROP_THING(acts);
        return;
    }
    if (acts->mWantedYaw < 0) {
        SHOW_MAGAZINE(acts);
        DROP_THING(acts);
        fn_7F11599C(acts, fn_7F1263C4);
        return;
    }
    if (time == 0) {
        fn_7F12AB7C(&acts->mTarget, 0);
        fn_7F115B94(acts, 0, acts->mMotion, 0, kAllBones, 60);
        LayerOff(acts, 1);
    }
    if (acts->mTraits & kTraitShield) {
        if (time == 60) {
            Say(kThrowVoice, acts);
        }
    } else if (time == 12) {
        Say(kThrowVoice, acts);
    }
    if (acts->mOrders != acts->xfd8_) {
        if (acts->mObey(acts)) {
            SHOW_MAGAZINE(acts);
            DROP_THING(acts);
            acts->xf4c_ = 1;
            return;
        }
    }
    if (acts->mMotion == 0x156) {
        if (time == 99) {
            if (acts->mTraits & kTraitThrows) {
                ThrowThing(acts, &acts->mGoTo, kThrowGas);
            } else {
                MapZone* zone = fn_7F1328C4(lbl_80580B20);

                if (ThrowThing(acts, &acts->mGoTo, zone->mFlags & 0x48 ? kThrowIndoors : kThrowGas) == 1) {
                    acts->xf4c_ = 2;
                }
            }
            DROP_THING(acts);
        }
    } else if (time == 96) {
        if (acts->mTraits & kTraitThrows) {
            ThrowThing(acts, &acts->mGoTo, kThrowGas);
        } else {
            MapZone* zone = fn_7F1328C4(lbl_80580B20);

            if (ThrowThing(acts, &acts->mGoTo, zone->mFlags & 0x48 ? kThrowIndoors : kThrowGas) == 1) {
                acts->xf4c_ = 2;
            }
        }
        DROP_THING(acts);
    }
    if (MOTION_TURNS(acts)) {
        acts->xf4c_ = 1;
        SHOW_MAGAZINE(acts);
        DROP_THING(acts);
        fn_7F11599C(acts, fn_7F1263C4);
    }
}

void fn_7F37BED8(WatcherActs* acts, s32 time) {
    acts->mSlow = 0.2f;
    acts->mControl->mStep = lbl_7F493220;
    fn_7F115CE4(acts, 1);
    if (time > 5 && time < 192) {
        fn_7F115CE4(acts, 0x80001);
    }
    if (time == 45) {
        TAKE_THING(acts);
    }
    if (acts->mCheck(acts)) {
        DROP_THING(acts);
        return;
    }
    if (acts->mWantedYaw < 0) {
        DROP_THING(acts);
        fn_7F11599C(acts, fn_7F1263C4);
        return;
    }
    if (time == 0) {
        fn_7F12AB7C(&acts->mTarget, 0);
        fn_7F115B94(acts, 0, acts->mMotion | 0x40000000, 0, kAllBones, 60);
        LayerOff(acts, 1);
        fn_7F110BF4(acts->mBody->mMotion, 2.0f * acts->mBody->mMotion->mLayers->mSpeed);
    }
    if (time == 12) {
        Say(kThrowVoice, acts);
    }
    if (acts->mOrders != acts->xfd8_) {
        if (acts->mObey(acts)) {
            DROP_THING(acts);
            acts->xf4c_ = 1;
            return;
        }
    }
    if (time == 109) {
        s32 kind = fn_7F1328C4(lbl_80580B20)->mFlags & 0x48 ? kThrowIndoors : kThrowGas;

        ThrowThing(acts, &gStormThrowAt[0], kind);
        ThrowThing(acts, &gStormThrowAt[1], kind);
        ThrowThing(acts, &gStormThrowAt[2], kind);
        DROP_THING(acts);
    }
    if (MOTION_TURNS(acts)) {
        acts->xf4c_ = 1;
        DROP_THING(acts);
        fn_7F11599C(acts, fn_7F1263C4);
    }
}

void fn_7F37C1BC(WatcherActs* acts, s32 time) {
    fn_7F115CE4(acts, 1);
    if (acts->mCheck(acts)) {
        acts->mFace->xda_ = 0;
        return;
    }
    if (acts->mWantedYaw >= 0) {
        acts->mControl->mTurn.y = acts->mWantedYaw;
    } else {
        fn_7F11599C(acts, fn_7F1263C4);
        acts->mFace->xda_ = 0;
        return;
    }
    if (time == 0) {
        fn_7F12AB7C(&acts->mTarget, 0);
        fn_7F115B94(acts, 0, acts->mMotion, 0, kAllBones, 60);
    }
    if (acts->mOrders != acts->xfd8_) {
        if (acts->mObey(acts)) {
            acts->mFace->xda_ = 0;
            acts->xf4c_ = 1;
            return;
        }
    }
    if (time == 42) {
        acts->mFace->xda_ = 1;
    }
    if (time == 52) {
        fn_7F270748(&acts->mBody->mObject->mParts[kHand].mMatrix, acts->mBody, (Vec4*)acts->mControl);
    }
    if (time == 140) {
        acts->mFace->xda_ = 2;
        Say(kThrowVoice, acts);
    }
    if (time == 182) {
        Matrix* gun = &acts->mBody->mObject->mParts[kHand].mMatrix;

        ThrowThing(acts, &acts->mGoTo, kShootGrenade);
        SoundPlayAt(0xA4, &acts->mControl->mPosition, 1);
        fn_7F264F20(gun, 0, 0);
    }
    if (MOTION_TURNS(acts)) {
        acts->xf4c_ = 1;
        fn_7F11599C(acts, fn_7F1263C4);
        acts->mFace->xda_ = 0;
    }
}

void fn_7F37C39C(WatcherActs* acts, s32 time) {
    if (fn_7F16E37C() & 1 && !(gSnakeStatus & 0x4000000000000000LL)) {
        fn_7F115CE4(acts, 0x101);
    } else {
        fn_7F115CE4(acts, 1);
    }
    if (acts->mCheck(acts)) {
        return;
    }
    if (acts->mWantedYaw >= 0) {
        acts->mControl->mTurn.y = acts->mWantedYaw;
    } else {
        fn_7F11599C(acts, fn_7F1263C4);
        return;
    }
    if (time == 0) {
        fn_7F12AB7C(&acts->mTarget, 0);
        fn_7F115B94(acts, 0, acts->mMotion, 0, kAllBones, 60);
        LayerOff(acts, 1);
    }
    if (time == 37) {
        acts->mFace->xda_ = 1;
    }
    if (time == 52) {
        Matrix* gun = &acts->mBody->mObject->mParts[kHand].mMatrix;
        Vec4 by;

        by.x = 0.0f;
        by.y = -5.0f;
        by.z = 0.0f;
        by.w = 1.0f;
        TransformSet(gun);
        TransformMove(&by);
        TransformGet2(gun);
        fn_7F270768(gun, acts->mBody, (Vec4*)acts->mControl);
    }
    if (time == 75) {
        acts->mFace->xa8_ = 2;
    }
    if (time == 110) {
        acts->mFace->xa8_ = 1;
    }
    if (time == 132) {
        acts->mFace->xda_ = 2;
    }
    if (time == 150) {
        acts->mFace->xda_ = 0;
    }
    if (time == 185) {
        fn_7F12BB10(acts, 1, NULL);
        ++*acts->mFace->xdc_;
        acts->mFace->xa8_ = 0;
    }
    if (MOTION_TURNS(acts)) {
        acts->xf4c_ = 1;
        acts->mMotion = 0x3F;
        fn_7F11599C(acts, fn_7F1263C4);
    }
}

void fn_7F37C5E8(WatcherActs* acts, s32 time) {
    fn_7F115CE4(acts, 0x401);
    acts->xf0c_ = 0x21;
    if (acts->mCheck(acts)) {
        return;
    }
    if (acts->mWantedYaw >= 0) {
        acts->mControl->mTurn.y = acts->mWantedYaw;
    } else {
        fn_7F11599C(acts, fn_7F1263C4);
        return;
    }
    if (time == 0) {
        if (acts->mWantedYaw >= 0) {
            acts->mControl->mTurn.y = acts->mWantedYaw;
        }
        fn_7F115B94(acts, 0, acts->mMotion, 0, kAllBones, 60);
        fn_7F12AB7C(&acts->mTarget, 1);
        LayerOff(acts, 1);
    }
    if (MOTION_TURNS(acts)) {
        acts->xf4c_ = 1;
        if (!acts->mObey(acts)) {
            fn_7F11599C(acts, fn_7F1263C4);
        }
    }
}

void fn_7F37C70C(WatcherActs* acts, s32 time) {
    fn_7F115CE4(acts, 1);
    if (acts->mCheck(acts)) {
        FACE_BACK(acts);
        return;
    }
    if (acts->mWantedYaw >= 0) {
        acts->mControl->mTurn.y = acts->mWantedYaw;
    } else {
        fn_7F11599C(acts, fn_7F1263C4);
        FACE_BACK(acts);
        return;
    }
    if (time == 0) {
        fn_7F12AB7C(&acts->mTarget, 0);
        fn_7F125F38(acts, 0, acts->mMotion, 0, kAllBones, 40, 3);
        LayerOff(acts, 1);
    }
    if (acts->mOrders != acts->xfd8_) {
        if (acts->mObey(acts)) {
            FACE_BACK(acts);
            return;
        }
    }
    switch (acts->mMotion) {
    case 0x109:
        if (time == 40) {
            acts->mFace->xa8_ = 2;
        }
        if (time == 69) {
            acts->mFace->xa8_ = 1;
        }
        break;
    case 0x142:
        if (time == 19) {
            acts->mFace->xa8_ = 2;
        }
        if (time == 75) {
            acts->mFace->xa8_ = 1;
        }
        break;
    case 0x159:
        if (time == 24) {
            acts->mFace->xa8_ = 4;
        }
        if (time == 130) {
            acts->mFace->xa8_ = 2;
        }
        if (time == 181) {
            acts->mFace->xa8_ = 1;
        }
        break;
    default:
        if (time == 19) {
            acts->mFace->xa8_ = 4;
        }
        if (time == 66) {
            acts->mFace->xa8_ = 2;
        }
        if (time == 112) {
            acts->mFace->xa8_ = 1;
        }
        break;
    }
    if (MOTION_TURNS(acts)) {
        FACE_BACK(acts);
        acts->xf4c_ = 1;
        fn_7F11599C(acts, fn_7F1263C4);
    }
}

void fn_7F37C9FC(WatcherActs* acts, s32 time) {
    if (time == 0) {
        fn_7F115B94(acts, 0, acts->mMotion, 0, kAllBones, 60);
        acts->mFace->mStars = 2;
        fn_7F12A928(acts, 12, 0x8000);
        if (!(gGameStatus & 1)) {
            SoundPlayAt(0x53, &acts->mControl->mPosition, 1);
            fn_7F171C94();
        }
    }
    if (acts->mCheck(acts)) {
        acts->mFace->mStars = 1;
        return;
    }
    if (acts->mOrders != acts->xfd8_) {
        if (acts->mObey(acts)) {
            acts->mFace->mStars = 1;
            return;
        }
    }
    if (MOTION_ENDED(acts)) {
        acts->xf4c_ = 1;
        acts->mFace->mStars = 1;
        fn_7F11599C(acts, fn_7F1263C4);
        return;
    }
    if (acts->mWantedYaw >= 0) {
        acts->mControl->mTurn.y = acts->mWantedYaw;
    }
}

void fn_7F37CB40(WatcherActs* acts, s32 time) {
    if (time == 30) {
        TAKE_THING(acts);
    }
    fn_7F115CE4(acts, 0x80001);
    if (acts->mCheck(acts)) {
        DROP_THING(acts);
        return;
    }
    if (acts->mWantedYaw >= 0) {
        acts->mControl->mTurn.y = acts->mWantedYaw;
    } else {
        DROP_THING(acts);
        fn_7F11599C(acts, fn_7F1263C4);
        return;
    }
    if (time == 0) {
        fn_7F115B94(acts, 0, acts->mMotion, 0, kAllBones, 60);
        fn_7F12AB7C(&acts->mTarget, 0);
        LayerOff(acts, 1);
        Say(kThrowVoice, acts);
    }
    if (acts->mOrders != acts->xfd8_) {
        if (acts->mObey(acts)) {
            acts->xf4c_ = 1;
            DROP_THING(acts);
            return;
        }
    }
    if (time == 227) {
        Vec4 to = {0.0f, 0.0f, 200.0f, 0.0f};

        ThrowThing(acts, &to, kThrowHigh);
        DROP_THING(acts);
    }
    if (MOTION_TURNS(acts)) {
        acts->xf4c_ = 1;
        DROP_THING(acts);
        fn_7F11599C(acts, fn_7F1263C4);
    }
}
