#include "Game/Gull.h"

#include "Engine/Ease.h"
#include "Engine/Matrix.h"
#include "Engine/NameHash.h"
#include "Engine/System.h"
#include "Engine/Transform.h"
#include "Engine/Vector.h"
#include "Game/Effects.h"
#include "Game/Feathers.h"
#include "Game/Ground.h"
#include "Game/GuardTools.h"
#include "Game/Items.h"
#include "Game/PadVibration.h"
#include "Game/PointTools.h"
#include "Game/Route.h"
#include "Game/Situation.h"
#include "Game/SoundPlace.h"
#include "Game/Status.h"
#include "Game/Walls.h"
#include "Game/Watcher.h"
#include "Game/WeaponUse.h"
#include "Game/Wind.h"
#include "Runtime/String.h"

/* The middle of the file that Game/GullCommands.c begins: what hits a gull, how it flies, and its states. What it does in most of them is
 * read from the code; the names are guesses. */

enum {                              /* Gull.mState */
    kGullSits = 0,
    kGullWalks = 1,
    kGullFlies = 2,                 /* from one of mPoints to the next */
    kGullGlides = 3,
    kGullToPerch = 4,               /* on a curve to mGoal, */
    kGullHovers = 5,                /* and then in the wind above it */
    kGullIdle = 6,
    kGullToGoal = 7,                /* to mGoal, */
    kGullLands = 8,                 /* and down */
    kGullChases = 9,                /* mVictim */
    kGullPecks = 10,
    kGullStarts = 11,
    kGullStartsSteeply = 12,
    kGullTurnsAway = 13,
    kGullToVictim = 14,             /* high above mVictim, */
    kGullOverVictim = 15,           /* and stays there */
    kGullOverSnake = 16,
    kGullToBox = 17,                /* Snake's box: */
    kGullLandsOnBox = 18,
    kGullSitsOnBox = 19,
    kGullToWatch = 20,              /* a perch that it leaves when Snake comes */
    kGullLandsToWatch = 21,
    kGullWatches = 22,
    kGullToPerson = 23,             /* a part of somebody's body: */
    kGullLandsOnPerson = 24,
    kGullSitsOnPerson = 25,
    kGullDizzyFalls = 27,
    kGullDizzyLies = 28,
    kGullAsleepFalls = 29,
    kGullAsleepLies = 30,
    kGullAsleepSits = 31,           /* it was hit on the ground */
    kGullWakes = 32,
    kGullWaits = 33,
    kGullIsHit = 34,
    kGullDeadFalls = 35,
    kGullDeadLies = 36
};

/* It lands with the motion 8 and starts with 9; half of each is on the ground. */
#define STARTS_STILL(self) ((self)->mMotion == 9 && (self)->mPlayer.mFrame < 30.0f)
#define HAS_LANDED(self) ((self)->mMotion == 8 && (self)->mPlayer.mFrame < 69.0f)
#define IS_ON_GROUND(self) \
    ((self)->mMotion == 0 || ((self)->mMotion >= 11 && (self)->mMotion <= 15) || STARTS_STILL(self) || HAS_LANDED(self))
#define IS_AT_BOX(self) ((self)->mState >= kGullToBox && (self)->mState <= kGullSitsOnBox)

void fn_7F368E1C(Gull* self, s32 time) {
    if (time == 0) {
        if (self->mMotion == 21) {
            GullPlay(self, 0, 20);
        } else {
            GullPlay(self, 0, 20);
        }
        TargetEnd(&self->mTarget);
    }
    if ((self->mMotion == 20 || self->mMotion == 20) && PosePlayerIsDone(&self->mPlayer, 0)) {
        GullPlay(self, 0, 19);
    }
    self->mHits |= kGullHurt | kGullDead;
    if (!self->mTakeHits(self) && self->mAction != self->mLastAction && !self->mChooseMove(self)) {
        GullSetMove(self, fn_7F36777C);
    }
}

static void GullBeginMove(Gull* self, GullMove move, s32 motion, s32 action);

/* A GullTest: shows what the state wants. */
static s32 GullChooseMove(Gull* self) {
    if (self->mAction == 0) {
        return 0;
    }
    switch (self->mAction) {
        case 1:
            GullBeginMove(self, GullStand, 0, self->mAction);
            break;
        case 2:
            GullBeginMove(self, GullWalk, 0, self->mAction);
            break;
        case 3:
            GullBeginMove(self, GullFly, 8, self->mAction);
            break;
        case 4:
            GullBeginMove(self, fn_7F368290, 6, self->mAction);
            break;
        case 5:
            if (rand() % 2) {
                GullBeginMove(self, fn_7F36831C, 10, self->mAction);
            } else {
                GullBeginMove(self, fn_7F36831C, 26, self->mAction);
            }
            break;
        case 6:
            GullBeginMove(self, fn_7F3683EC, 3, self->mAction);
            break;
        case 7:
            GullBeginMove(self, fn_7F3685CC, 3, self->mAction);
            break;
        case 8:
            GullBeginMove(self, fn_7F368688, 9, self->mAction);
            break;
        case 9:
            GullBeginMove(self, fn_7F368788, 3, self->mAction);
            break;
        case 15:
            GullBeginMove(self, fn_7F368844, 3, self->mAction);
            break;
        case 10:
            GullBeginMove(self, fn_7F3688E8, 6, self->mAction);
            break;
        case 17:
            GullBeginMove(self, fn_7F368E1C, 6, self->mAction);
            break;
        case 11:
            GullBeginMove(self, fn_7F368A08, 0, self->mAction);
            break;
        case 12:
            GullBeginMove(self, fn_7F368B1C, 0, self->mAction);
            break;
        case 16:
            GullBeginMove(self, fn_7F368BA8, 0, self->mAction);
            break;
        case 13:
            GullBeginMove(self, fn_7F368C70, 0, self->mAction);
            break;
        case 14:
            GullBeginMove(self, fn_7F368D70, 0, self->mAction);
            break;
    }
    return 1;
}

static void GullBeginMove(Gull* self, GullMove move, s32 motion, s32 action) {
    self->mActionMotion = motion;
    self->mLastAction = action;
    GullSetMove(self, move);
}

static void GullSetChooseMove(Gull* self, GullTest fn);

void GullBeginKind(Gull* self, s32 kind) {
    switch (kind) {
        case 0:
            self->mMove = fn_7F36777C;
            break;
        case 2:
            self->mMove = GullFly;
            break;
        case 3:
            self->mMove = fn_7F3683EC;
            break;
        default:
            self->mMove = fn_7F36777C;
            break;
    }
    GullSetChooseMove(self, GullChooseMove);
    self->mMoveTime = 0;
    self->mHits = 0;
    self->xd8_ = 0;
    self->mMoveDone = 0;
    self->mAction = 0;
    self->xe8_ = 0;
}

static void GullSetChooseMove(Gull* self, GullTest fn) {
    self->mChooseMove = fn;
}

static void GullSetMode(Gull* self, s32 mode, s32 xf4, s32 state);

/* What a blow by hand or foot does. */
#define FEEL_BLOW(kind) \
    if ((kind) & 0x10000000000LL || (kind) & 0x20000000000LL) { \
        if (gWeaponFlags[SnakeStance()] & 0x40000) { \
            NewPadVibrationTimed(NameHash("rai_punch_02"), 0); \
        } else { \
            NewPadVibrationTimed(NameHash("rai_punch_01"), 0); \
        } \
    } else if ((kind) & 0x10000000) { \
        NewPadVibrationTimed(NameHash("rai_kick_01"), 0); \
    } else { \
        NewPadVibrationTimed(NameHash("rai_kick_02"), 0); \
    }

s32 GullTakeHits(Gull* self) {
    GullFlock* flock = self->mFlock;
    u64 kind;

    if (self->mHits & kGullHurt || self->mHits & kGullDead) {
        self->mTarget.mKind = 0;
        self->mTarget.mHit = 0;
        return 0;
    }
    if (self->mTarget.mHit & 1) {
        kind = self->mTarget.mKind;
        self->mHits |= kGullHurt | kGullHit;
        self->mTarget.mKind = 0;
        self->mTarget.mHit = 0;
        if (kind & 0x10000000000LL || kind & 0x20000000000LL || kind & 0x200000000LL) {
            SoundPlayAt(0x34, &self->mTarget.x80_, 1);
            FEEL_BLOW(kind)
            GullBeginMove(self, fn_7F368844, 3, self->mAction);
            NoiseMake(10, &self->mPosition, self->mMap);
            self->mLife -= 50;
            if (self->mLife <= 0) {
                GullFlockTell(flock, 0);
            }
            NewFeathers(&self->mPosition, &self->mHitWay, 0x20, -1);
            flock->mPecks++;
        } else if (kind & 2 || kind & 0x80000) {
            self->mHits |= kGullAsleep;
            self->mHits &= ~kGullHit;
            NoiseMake(6, &self->mPosition, self->mMap);
            GullFlockTell(flock, 1);
            NewFeathers(&self->mPosition, &self->mHitWay, 0x20, -1);
            flock->mPecks++;
        } else if (kind & 0x800) {
            self->mHits |= kGullDizzy;
            self->mHits &= ~kGullHit;
            NoiseMake(6, &self->mPosition, self->mMap);
            GullFlockTell(flock, 2);
            NewFeathers(&self->mPosition, &self->mHitWay, 0x10, -1);
        } else if (kind & 0x4000) {
            if (IS_ON_GROUND(self)) {
                GullSetMode(self, 0, 0, kGullStarts);
            } else {
                GullSetMode(self, 0, 0, kGullStartsSteeply);
            }
            self->mHits |= kGullHurt;
            self->mHits &= ~kGullHit;
            return 0;
        } else if (kind & 0x400000000000LL) {
            self->mHits |= kGullHurt;
            self->mHits &= ~kGullHit;
            return 0;
        } else if (kind & 0x1000000000000LL || kind & 0x80000000000LL || kind & 1) {
            self->mHits |= kGullHurt;
            self->mHits &= ~kGullHit;
            return 0;
        } else {
            GullBeginMove(self, fn_7F368844, 3, self->mAction);
            NoiseMake(10, &self->mPosition, self->mMap);
            self->mLife -= 50;
            GullFlockTell(flock, 0);
            NewFeathers(&self->mPosition, &self->mHitWay, 0x20, -1);
            flock->mPecks++;
        }
        if (self->mLife <= 0) {
            self->mHits |= kGullDead;
            self->mLife = 0;
            GullCry(self, rand() % 2 + 0x14, 1);
        } else {
            GullCry(self, rand() % 2 + 0x12, 1);
        }
        return 1;
    }
    return 0;
}

static void GullSetPart(Gull* self, s32 xf4, s32 state);

static void GullSetMode(Gull* self, s32 mode, s32 xf4, s32 state) {
    self->mMode = mode;
    GullSetPart(self, xf4, state);
}

static void GullSetPart(Gull* self, s32 xf4, s32 state) {
    self->xf4_ = xf4;
    GullSetState(self, state);
}

/* The same for one that is asleep or dizzy. */
static s32 GullTakeHitsLying(Gull* self) {
    GullFlock* flock = self->mFlock;
    u64 kind;

    if (self->mHits & kGullHurt || self->mHits & kGullDead) {
        self->mTarget.mKind = 0;
        self->mTarget.mHit = 0;
        return 0;
    }
    if (self->mTarget.mHit & 1) {
        kind = self->mTarget.mKind;
        self->mHits |= kGullHurt | kGullHit;
        self->mTarget.mKind = 0;
        self->mTarget.mHit = 0;
        if (kind & 0x10000000000LL || kind & 0x20000000000LL || kind & 0x200000000LL) {
            SoundPlayAt(0x34, &self->mTarget.x80_, 1);
            FEEL_BLOW(kind)
            GullBeginMove(self, fn_7F368844, 3, self->mAction);
            NoiseMake(10, &self->mPosition, self->mMap);
            self->mLife -= 50;
            if (self->mLife <= 0) {
                GullFlockTell(flock, 0);
            }
            NewFeathers(&self->mPosition, &self->mHitWay, 0x20, -1);
            flock->mPecks++;
        } else if (kind & 2 || kind & 0x80000) {
            self->mHits |= kGullAsleep;
            self->mHits &= ~kGullHit;
            NoiseMake(6, &self->mPosition, self->mMap);
            GullFlockTell(flock, 1);
            NewFeathers(&self->mPosition, &self->mHitWay, 0x20, -1);
            flock->mPecks++;
        } else if (kind & 0x800) {
            self->mHits |= kGullDizzy;
            self->mHits &= ~kGullHit;
            NoiseMake(6, &self->mPosition, self->mMap);
            GullFlockTell(flock, 2);
            NewFeathers(&self->mPosition, &self->mHitWay, 0x10, -1);
        } else if (kind & 0x4000) {
            if (self->mHits & kGullLies) {
                GullSetMode(self, 0, 0, kGullWakes);
            } else {
                GullSetMode(self, 0, 0, kGullStarts);
            }
            self->mHits |= kGullHurt;
            self->mHits &= ~kGullHit;
            return 0;
        } else if (kind & 0x400000000000LL) {
            self->mHits |= kGullHurt;
            self->mHits &= ~kGullHit;
            return 0;
        } else if (kind & 0x1000000000000LL || kind & 0x80000000000LL || kind & 1) {
            self->mHits |= kGullHurt;
            self->mHits &= ~kGullHit;
            return 0;
        } else {
            GullBeginMove(self, fn_7F368844, 3, self->mAction);
            NoiseMake(10, &self->mPosition, self->mMap);
            self->mLife -= 50;
            GullFlockTell(flock, 0);
            NewFeathers(&self->mPosition, &self->mHitWay, 0x20, -1);
            flock->mPecks++;
        }
        if (self->mLife <= 0) {
            self->mHits |= kGullDead;
            self->mLife = 0;
            flock->mPecks++;
            GullCry(self, rand() % 2 + 0x14, 1);
        } else {
            GullCry(self, rand() % 2 + 0x12, 1);
        }
        return 1;
    }
    return 0;
}

void GullRunMove(Gull* self) {
    s32 time;

    self->mMoveDone = 0;
    self->mHits = 0;
    if (self->mLife <= 0) {
        self->mHits |= kGullHurt | kGullDead;
    }
    time = self->mMoveTime++;
    if (self->mMove != NULL) {
        self->mMove(self, time);
    }
}

/* The curve from here to the next of its points. 1: it is there already. */
static s32 GullNextCurve(Gull* self) {
    GullFlock* flock = self->mFlock;
    Vec4 way;
    Vec4 wayAfter;
    Vec4 next;
    Vec4 after;
    s32 length;
    f32 speed;

    next = self->mPoints[self->mPoint];
    after = self->mPoints[(self->mPoint + 1) % 16];
    self->mFrom = self->mPosition;
    self->mTo = next;
    PSVEC4Subtract(&next, &self->mPosition, &way);
    length = fn_7F17413C(&way);
    PSVEC4Subtract(&after, &next, &wayAfter);
    speed = self->mSpeed * flock->mSpeed;
    self->mFromStep = self->mToStep;
    PSVEC4Add(&self->mPosition, &after, &self->mToStep);
    VecNormalize(&self->mToStep, &self->mToStep);
    PSVEC4Scale(&self->mToStep, &self->mToStep, speed);
    if (length < 20) {
        GullSetState(self, kGullFlies);
        return 1;
    }
    self->mCurveTime = 0;
    self->mCurveFrames = length / 20;
    return 0;
}

void GullStartFlying(Gull* self) {
    GullFlock* flock = self->mFlock;
    Vec4 way;
    Vec4 wayAfter;
    s32 length;
    f32 speed;

    self->mPoint = 0;
    self->mCurveTime = 0;
    self->mCurveFrames = 0;
    self->mStateEnd = -1;
    GullMakePoints(self, &self->mMin, &self->mMax);
    self->mFrom = self->mPosition;
    self->mTo = self->mPoints[0];
    PSVEC4Subtract(&self->mPoints[0], &self->mPosition, &way);
    length = fn_7F17413C(&way);
    PSVEC4Subtract(&self->mPoints[1], &self->mPoints[0], &wayAfter);
    speed = self->mSpeed * flock->mSpeed;
    PSVEC4Scale(&self->mMatrix.mRow[2], &self->mFromStep, speed);
    self->mFromStep = self->mToStep;
    PSVEC4Add(&self->mPosition, &self->mPoints[1], &self->mToStep);
    VecNormalize(&self->mToStep, &self->mToStep);
    PSVEC4Scale(&self->mToStep, &self->mToStep, speed);
    if (length < 20) {
        GullSetState(self, kGullFlies);
    } else {
        self->mCurveTime = 0;
        self->mCurveFrames = length / 20;
        self->mCurveFrames = 0;
        self->mDistance = 0;
        self->mNext = self->mPosition;
        self->mGoal = self->mPosition;
        self->mGoalStep.x = 0.0f;
        self->mGoalStep.y = 0.0f;
        self->mGoalStep.z = 1.0f;
        self->mGoalStep.w = 0.0f;
    }
}

/* It sways where it is. */
static s32 GullSway(Gull* self) {
    Vec4 sway;

    sway.x = 10.0f * fn_7F22F6C4(self->mTime * 8 % 4096);
    sway.y = 2.0f * fn_7F22F6C4((self->mTime * 8 + 0x400) % 4096);
    sway.z = 0.5f * sway.x;
    sway.w = 1.0f;
    self->mTurn.x = 0;
    self->mTurn.z = 16.0f * -sway.x;
    PointByMatrix(&self->mNext, &sway, &self->mMatrix);
    return 0;
}

/* 1: it is at the curve's end. */
static s32 GullFollowCurve(Gull* self) {
    Vec4 way;

    CurvePoint(&self->mNext, &way, &self->mFrom, &self->mTo, &self->mFromStep, &self->mToStep,
               (f32)self->mCurveTime / (f32)self->mCurveFrames);
    if (self->mCurveTime++ >= self->mCurveFrames) {
        self->mCurveTime = 0;
        self->mFrom = self->mPosition;
        self->mFromStep = self->mToStep;
        return 1;
    }
    VecNormalize(&way, &way);
    fn_7F22F628(&self->mTurn, &way);
    return 0;
}

static Vec4 sLandRise = {0.0f, 2.0f, 0.0f, 1.0f};

/* Down to mGoal: first the wind holds it up. */
static s32 GullSinkToGoal(Gull* self) {
    f32 part = GullMotionPart(self);
    f32 drift;
    Vec4 way;

    if (part >= 0.4f) {
        PointBetween(&self->mNext, &self->mNext, &self->mGoal, 0.1f);
    } else {
        drift = 0.3f * (1.0f - part * part);
        drift = lbl_80575900 * drift;
        if (drift > 2.0f) {
            drift = 2.0f;
        }
        VecNormalize(&self->mToStep, &way);
        PSVEC4Scale(&way, &way, -drift);
        PSVEC4Add(&way, &sLandRise, &way);
        PSVEC4Add(&self->mPosition, &way, &self->mNext);
        PointBetween(&self->mNext, &self->mNext, &self->mGoal, 0.05f * part * part);
    }
    return 0;
}

static Vec4 sHoverRise = {0.0f, 2.0f, 0.0f, 1.0f};
static Vec4 sHoverRise2 = {0.0f, 1.5f, 0.0f, 1.0f};

static s32 GullHoverAtGoal(Gull* self) {
    f32 part = GullMotionPart(self);
    Vec4 direction;

    if (self->mMotion == 6) {
        f32 drift;
        Vec4 way;
        Vec4 step;

        drift = 0.3f * (1.0f - part * part);
        drift = lbl_80575900 * drift;
        if (drift > 8.0f) {
            drift = 8.0f;
        }
        VecNormalize(&lbl_80575908.mRow[2], &way);
        PSVEC4Scale(&way, &way, drift);
        PSVEC4Add(&way, &sHoverRise, &way);
        PSVEC4Add(&self->mPosition, &way, &self->mNext);
        PSVEC4Scale(&self->mMatrix.mRow[2], &step, -16.0f);
        PSVEC4Add(&self->mNext, &step, &self->mNext);
        self->mSway.x = fn_7F22F6C4(self->mTime * 8 % 4096);
        PSVEC4Scale(&self->mMatrix.mRow[0], &step, 0.5f * self->mSway.x);
        PSVEC4Add(&self->mNext, &step, &self->mNext);
        PointBetween(&self->mNext, &self->mNext, &self->mGoal, 0.05f);
        VecNormalize(&self->mToStep, &direction);
        fn_7F22F628(&self->mTurn, &direction);
        self->mTurn.x -= 0x100;
        self->mTurn.z = 10.0f * self->mSway.x;
    } else {
        f32 drift;
        Vec4 way;

        drift = 0.3f * (1.0f - part * part);
        drift = lbl_80575900 * drift;
        if (drift > 6.0f) {
            drift = 6.0f;
        }
        VecNormalize(&lbl_80575908.mRow[2], &way);
        PSVEC4Scale(&way, &way, drift);
        PSVEC4Add(&way, &sHoverRise2, &way);
        PSVEC4Add(&self->mPosition, &way, &self->mNext);
        PointBetween(&self->mNext, &self->mNext, &self->mGoal, 0.08f * part * part);
        VecNormalize(&self->mToStep, &direction);
        fn_7F22F628(&self->mTurn, &direction);
        self->mTurn.x -= 0x100;
    }
    return 0;
}

/* Straight at mVictim. 1: it is there, -1: something is in the way. */
static s32 GullChase(Gull* self) {
    Control* victim = self->mVictim;
    GullFlock* flock = self->mFlock;
    Vec4 ahead;
    Vec4 direction;
    Vec4 to;
    Vec4 way;
    Vec4 from;
    s32 distance;

    from = self->mPosition;
    WayTo(&direction, &distance, NULL, &self->mPosition, &victim->mPosition);
    PointBetween(&ahead, &self->mMatrix.mRow[2], &direction, 0.1f);
    PSVEC4Scale(&ahead, &way, self->mSpeed * flock->mSpeed + 100.0f);
    PSVEC4Add(&way, &self->mPosition, &to);
    if (fn_7F10B744(self->mGrounds, &from, &to, 0x83, 0, 0x2000044)) {
        way = lbl_7F493220;
        fn_7F22F628(&self->mTurn, &direction);
        self->mTurn.x -= 0x200;
        return -1;
    }
    PSVEC4Scale(&ahead, &way, self->mSpeed * flock->mSpeed + 10.0f);
    fn_7F22F628(&self->mTurn, &direction);
    PSVEC4Add(&way, &self->mPosition, &self->mNext);
    if (distance < 2000) {
        self->mGoal = victim->mPosition;
        return 1;
    }
    return 0;
}

static s32 GullPeck(Gull* self) {
    GullFlock* flock = self->mFlock;
    Vec4 to;
    Vec4 ahead;
    Vec4 direction;
    Vec4 way;
    s32 distance;

    WayTo(&direction, &distance, NULL, &self->mPosition, &self->mVictim->mPosition);
    if (distance >= 400) {
        PointBetween(&ahead, &self->mMatrix.mRow[2], &direction, 0.1f);
        PSVEC4Scale(&ahead, &way, 100.0f);
        PSVEC4Add(&way, &self->mPosition, &to);
        if (fn_7F10B744(self->mGrounds, &self->mPosition, &to, 0x83, 0, 0x2000044)) {
            fn_7F22F628(&self->mTurn, &direction);
            self->mTurn.x -= 0x80;
        } else {
            fn_7F22F628(&self->mTurn, &direction);
            PSVEC4Scale(&ahead, &way, self->mSpeed * flock->mSpeed + 10.0f);
            PSVEC4Add(&way, &self->mPosition, &self->mNext);
        }
    } else {
        self->mSounds |= 1;
        GullFlockAddAttacker(self->mFlock, self);
        self->mTurn.x = -0x80;
    }
    return 0;
}

static s32 GullStayOverVictim(Gull* self) {
    Control* victim = self->mVictim;
    Vec4 at;

    at.x = 10.0f * fn_7F22F6C4(self->mTime * 8 % 4096);
    at.y = 2.0f * fn_7F22F6C4((self->mTime * 8 + 0x400) % 4096);
    at.z = 0.5f * at.x;
    at.w = 1.0f;
    self->mTurn.x = 0;
    self->mTurn.y = victim->mRotation.y;
    self->mTurn.z = 16.0f * -at.x;
    PointByMatrix(&self->mNext, &at, &self->mMatrix);
    at.x = victim->mPosition.x;
    at.y = 5000.0f + victim->mPosition.y;
    at.z = victim->mPosition.z;
    PointBetween(&self->mNext, &self->mNext, &at, 0.1f);
    return 0;
}

/* Above Snake, where the camera looks (a guess: 5 m along its z). */
static s32 GullStayOverSnake(Gull* self) {
    Vec4 at;
    Vec4 way;

    at.x = 10.0f * fn_7F22F6C4(self->mTime * 8 % 4096);
    at.y = 2.0f * fn_7F22F6C4((self->mTime * 8 + 0x400) % 4096);
    at.z = 0.5f * at.x;
    at.w = 1.0f;
    self->mTurn.x = 0;
    self->mTurn.z = 16.0f * -at.x;
    PointByMatrix(&self->mNext, &at, &self->mMatrix);
    PSVEC4Scale(&gChannels[kChannelMain].mCamera.mRow[2], &way, 5000.0f);
    PSVEC4Add(&gSnakePosition, &way, &at);
    PointBetween(&self->mNext, &self->mNext, &at, 0.1f);
    return 0;
}

/* GullFollowCurve to a place on Snake's box, which may move. */
static s32 GullFollowBox(Gull* self) {
    Matrix box;
    Vec4 way;

    PSMTX44Copy(&lbl_80580B4C->mObject->mParts[0].mMatrix, &box);
    WayByMatrix(&self->mTo, &self->mGoal, &box);
    PSVEC4Add(&self->mTo, &box.mRow[3], &self->mTo);
    self->mTo.y += 128.0f;
    CurvePoint(&self->mNext, &way, &self->mFrom, &self->mTo, &self->mFromStep, &self->mToStep,
               (f32)self->mCurveTime / (f32)self->mCurveFrames);
    if (self->mCurveTime++ >= self->mCurveFrames) {
        self->mCurveTime = 0;
        self->mFrom = self->mPosition;
        self->mFromStep = self->mToStep;
        return 1;
    }
    VecNormalize(&way, &way);
    fn_7F22F628(&self->mTurn, &way);
    return 0;
}

static s32 GullFlockAddFalling(GullFlock* flock, Gull* gull) {
    s32 i;

    if (flock == NULL) {
        return 0;
    }
    for (i = 0; i < 20; i++) {
        if (flock->mPeckers[i] == NULL) {
            flock->mPeckers[i] = gull;
            return 1;
        }
    }
    return 0;
}

/* 1: it is on the ground. */
static s32 GullFall(Gull* self) {
    GullFlock* flock = self->mFlock;

    GullFlockAddFalling(flock, self);
    self->mNext = self->mPosition;
    if (self->mSpeed > 0.0f) {
        Vec4 way;

        way.x = self->mFall.x * self->mSpeed;
        way.y = 0.0f;
        way.z = self->mFall.z * self->mSpeed;
        PSVEC4Add(&self->mNext, &way, &self->mNext);
        self->mSpeed -= 0.01f;
        if (self->mSpeed < 0.0f) {
            self->mSpeed = 0.0f;
        }
    }
    self->mNext.y -= self->mFall.y;
    if (self->mFall.y < flock->mFallSpeed) {
        self->mFall.y += 5.0f;
    }
    switch (self->mNumber % 4) {
        case 0:
            self->mTurn.y += 0x20;
            break;
        case 1:
            self->mTurn.y -= 0x20;
            break;
        case 2:
            self->mTurn.y -= 0x10;
            break;
        case 3:
            self->mTurn.y += 0x10;
            break;
    }
    if (fn_7F10B744(self->mGrounds, &self->mPosition, &self->mNext, 0x83, 0, 0x2000044)) {
        fn_7F10B7C4(&self->mNext);
        self->mNext.y += 70.0f;
        self->mTurn.x = 0;
        self->mTurn.y = GullYawAlongWall(self);
        self->mTurn.z = 0;
        return 1;
    }
    return 0;
}

/* Where to fly next on the way to mVictim, from a point in the zone or zones place. -1: there is no victim. */
static s32 GullFindWay(Gull* self, Vec4* at, s32 place, Vec4* to, s32* next) {
    Route route;
    RoutePoint point;

    if (self->mVictim == NULL) {
        return -1;
    }
    route.mControl = self->mVictim;
    route.mGoal = -1;
    point.mPosition = *at;
    point.mPlace = place;
    RouteFollow(&route, &point);
    to->x = route.mTarget.x;
    to->y = self->mPosition.y;
    to->z = route.mTarget.z;
    *next = route.mNext;
    return 0;
}

/* 1: the zones are the same or next to each other */
static s32 PlacesTouch(s32 from, s32 to) {
    s32 zone;
    s32 other;
    MapZone* place;
    s32 i;

    zone = PlaceZone(from);
    other = PlaceZone(to);
    if (other == -1) {
        return 0;
    }
    if (zone == other) {
        return 1;
    }
    place = fn_7F1328C4(to);
    for (i = 0; i < 6; i++) {
        if (place->mNext[i] != 0xFF && place->mNext[i] == zone) {
            return 1;
        }
    }
    return 0;
}

/* The 4 x 2 x 2 parts of the box, x + 4 * z + 8 * y, in four mixed orders. */
static u8 sPointOrders[4][16] = {
    {0, 2, 15, 13, 4, 1, 7, 14, 8, 10, 6, 12, 9, 3, 5, 11},
    {11, 5, 3, 9, 12, 6, 10, 8, 14, 7, 1, 4, 13, 15, 2, 0},
    {3, 13, 11, 1, 4, 14, 2, 0, 6, 15, 9, 12, 5, 7, 10, 8},
    {8, 10, 7, 5, 12, 9, 15, 6, 0, 2, 14, 4, 1, 11, 13, 3}
};

void GullMakePoints(Gull* self, Vec4* min, Vec4* max) {
    s32 i, stepX, stepY, stepZ;
    s32 column, layer, row;
    u8* order;
    GullFlock* flock = self->mFlock;

    stepX = (s32)(max->x - min->x) / 4;
    stepY = (s32)(max->y - min->y) / 2;
    stepZ = (s32)(max->z - min->z) / 2;
    order = sPointOrders[GullRandom(flock, 4)];
    for (i = 0; i < 16; i++) {
        column = order[i] % 4;
        layer = order[i] / 8;
        row = order[i] / 4 % 2;

        self->mPoints[i].x = min->x + (stepX * column + GullRandom(flock, stepX));
        self->mPoints[i].y = min->y + (stepY * layer + GullRandom(flock, stepY));
        self->mPoints[i].z = min->z + (stepZ * row + GullRandom(flock, stepZ));
        self->mPoints[i].w = 1.0f;
    }
}

/* From point to point, faster with each beat of its wings. 1: it has been at all of them. */
static s32 GullFlyAbout(Gull* self) {
    s32 isRound = 0;
    GullFlock* flock = self->mFlock;
    Vec4 way;
    Vec4 ahead;
    Vec4 rest;
    Angles to;
    s32 bank;
    f32 slow;
    f32 rise;
    f32 part;
    s32 most;
    s32 turn;

    PSVEC4Subtract(&self->mTo, &self->mPosition, &way);
    VecNormalize(&way, &way);
    fn_7F22F628(&to, &way);
    bank = AngleWay(self->mRotation.y, to.y);
    if (bank > 900) {
        bank = 900;
    } else if (bank < -900) {
        bank = -900;
    }
    slow = 0.5f * (1.0f - __abs(bank) / 900.0f) + 0.5f;
    rise = 0.0f;
    if (self->mMotion == 3 || self->mMotion == 4 || self->mMotion == 5) {
        part = GullMotionPart(self);
        if (part < 0.25f) {
            self->mSpeed += 0.05f * (4.0f * part);
        } else if (part < 0.5f) {
            self->mSpeed += 0.05f;
        } else if (part < 0.75f) {
            self->mSpeed += 0.05f * (1.0f - (f32)(4.0f * (part - 0.5f)));
        } else {
            self->mSpeed -= 0.02f * (4.0f * (part - 0.75f));
        }
        if (part < 0.6666667f) {
            rise = 16.0f * (part / 0.6666667f);
        } else {
            rise = 16.0f * ((1.0f - part) / 0.3333333f);
        }
        if (self->mSpeed > 1.0f) {
            self->mSpeed = 1.0f;
        } else if (self->mSpeed < 0.0f) {
            self->mSpeed = 0.0f;
        }
    } else if (self->mMotion == 6) {
        self->mSpeed -= 0.01f;
        if (self->mSpeed > 1.0f) {
            self->mSpeed = 1.0f;
        } else if (self->mSpeed < 0.8f) {
            self->mSpeed = 0.8f;
        }
        rise = 0.0f;
    }
    PSVEC4Scale(&self->mMatrix.mRow[2], &ahead, flock->mSpeed * (self->mSpeed * slow));
    PSVEC4Add(&self->mPosition, &ahead, &self->mNext);
    self->mNext.y += rise;
    most = (s32)(16.0f * slow) + 6;
    turn = AngleWay(self->mRotation.x, to.x);
    if (turn > most) {
        turn = most;
    } else if (turn < -most) {
        turn = -most;
    }
    self->mRotation.x += turn;
    turn = AngleWay(self->mRotation.y, to.y);
    if (turn > most) {
        turn = most;
    } else if (turn < -most) {
        turn = -most;
    }
    self->mRotation.y += turn;
    self->mTurn.x = self->mRotation.x;
    self->mTurn.y = self->mRotation.y;
    bank = -bank;
    EaseAnglesBy16(&self->mRotation.z, &bank, 1);       /* reads an s16: only bank's upper half (the game's mistake) */
    self->mTurn.z = self->mRotation.z;
    PSVEC4Subtract(&self->mTo, &self->mPosition, &rest);
    if ((s32)PSVECDotProduct(&rest, &rest) < 360000) {
        if (self->mHasLeft) {
            self->mPoint++;
            self->mHasLeft = 0;
            if (self->mPoint >= 16) {
                self->mPoint = 0;
                isRound = 1;
            }
            self->mTo = self->mPoints[self->mPoint];
        }
    } else if (!self->mHasLeft) {
        self->mHasLeft = 1;
    }
    return isRound;
}

/* The same to mGoal. 1: it is less than 60 cm away. */
static s32 GullFlyToGoal(Gull* self) {
    GullFlock* flock = self->mFlock;
    Vec4 way;
    Vec4 ahead;
    Vec4 rest;
    Angles to;
    s32 bank;
    f32 slow;
    s32 most;
    s32 turn;

    PSVEC4Subtract(&self->mGoal, &self->mPosition, &way);
    VecNormalize(&way, &way);
    fn_7F22F628(&to, &way);
    bank = AngleWay(self->mRotation.y, to.y);
    if (bank > 900) {
        bank = 900;
    } else if (bank < -900) {
        bank = -900;
    }
    slow = 0.5f * (1.0f - __abs(bank) / 900.0f) + 0.5f;
    PSVEC4Scale(&self->mMatrix.mRow[2], &ahead, slow * (self->mSpeed * flock->mSpeed));
    PSVEC4Add(&self->mPosition, &ahead, &self->mNext);
    most = (s32)(16.0f * slow) + 6;
    turn = AngleWay(self->mRotation.x, to.x);
    if (turn > most) {
        turn = most;
    } else if (turn < -most) {
        turn = -most;
    }
    self->mRotation.x += turn;
    turn = AngleWay(self->mRotation.y, to.y);
    if (turn > most) {
        turn = most;
    } else if (turn < -most) {
        turn = -most;
    }
    self->mRotation.y += turn;
    self->mTurn.x = self->mRotation.x;
    self->mTurn.y = self->mRotation.y;
    bank = -bank;
    EaseAnglesBy16(&self->mRotation.z, &bank, 1);
    self->mTurn.z = self->mRotation.z;
    PSVEC4Subtract(&self->mGoal, &self->mPosition, &rest);
    return (s32)PSVECDotProduct(&rest, &rest) < 360000;
}

/* 1: there is no ground within 20 cm below it. */
static s32 GullIsInAir(Gull* self) {
    Vec4 below = self->mPosition;

    below.y -= 200.0f;
    return !fn_7F10B744(self->mGrounds, &self->mPosition, &below, 0x83, 0, 0x2000044);
}

/* 1: it was hit and has another state now. */
static s32 GullFeelHits(Gull* self) {
    GullFlock* flock = self->mFlock;

    if (self->mHits & kGullDead) {
        GullSetMode(self, 1, 1, kGullDeadFalls);
        return 1;
    }
    if (self->mHits & kGullAsleep) {
        if (self->mState == kGullAsleepLies || self->mState == kGullAsleepSits) {
            GullSetMode(self, 0, 0, self->mState);
            self->mWakesAt = GullRandomBetween(flock, 3600, 4000);
        } else if (self->mState == kGullSits || self->mState == kGullWalks) {
            GullSetMode(self, 0, 0, kGullAsleepSits);
            self->mWakesAt = GullRandomBetween(flock, 3600, 4000);
        } else {
            GullSetMode(self, 0, 0, kGullAsleepFalls);
            self->mWakesAt = GullRandomBetween(flock, 3600, 4000);
        }
        return 1;
    }
    if (self->mHits & kGullDizzy) {
        if (self->mState == kGullAsleepLies || self->mState == kGullAsleepSits) {
            GullSetMode(self, 0, 0, self->mState);
            self->mWakesAt = GullRandomBetween(flock, 1200, 1500);
        } else {
            GullSetMode(self, 0, 0, kGullDizzyFalls);
            self->mWakesAt = GullRandomBetween(flock, 1200, 1500);
        }
        return 1;
    }
    if (self->mHits & kGullHit) {
        GullSetMode(self, 1, 1, kGullIsHit);
        return 1;
    }
    return 0;
}

static s32 GullGoesOn(Gull* self);

/* The states. */

static void GullSit(Gull* self) {
    GullFlock* flock = self->mFlock;

    if (IS_AT_BOX(self) && (!(flock->mFlags & kGullsBoxSeen) || flock->mFlags & kGullsLeave)) {
        GullSetState(self, kGullFlies);
        self->mStateEnd = -1;
        return;
    }
    if (self->mState == kGullSitsOnPerson) {
        Control* person;
        Body* body;
        Vec4 at;

        person = ControlFind(self->mVictimName);
        if (person == NULL) {
            GullSetState(self, kGullFlies);
            self->mStateEnd = -1;
            return;
        }
        body = person->mBody;
        if (body == NULL) {
            GullSetState(self, kGullFlies);
            self->mStateEnd = -1;
            return;
        }
        MatrixApply(&body->mObject->mParts[self->mPart].mMatrix, &self->mOnPart, &at);
        self->mGoal.x = at.x;
        self->mGoal.y = 128.0f + at.y;
        self->mGoal.z = at.z;
        self->mGoal.w = 1.0f;
        self->mTo = self->mGoal;
        self->mNext = self->mGoal;
    }
    self->mAction = 1;
    if (GullGoesOn(self)) {
        return;
    }
    if (self->mStateEnd > 0 && self->mTime >= self->mStateEnd) {
        GullSetState(self, kGullFlies);
        self->mStateEnd = -1;
        return;
    }
    self->mTime++;
}

/* 1: mNextState has begun. */
static s32 GullGoesOn(Gull* self) {
    if (self->mNextState > 0) {
        if (self->mNextWait == 0) {
            GullSetState(self, self->mNextState);
            self->mNextState = -1;
            self->mNextWait = 0;
            return 1;
        } else if (self->mNextWait > 0) {
            self->mNextWait--;
        }
    }
    return 0;
}

static void GullWalkAbout(Gull* self) {
    GullFlock* flock = self->mFlock;

    if (IS_AT_BOX(self) && (!(flock->mFlags & kGullsBoxSeen) || flock->mFlags & kGullsLeave)) {
        GullSetState(self, kGullFlies);
        self->mStateEnd = -1;
        return;
    }
    if (self->mNumber % 8 == gFrames % 8 && GullIsInAir(self)) {
        GullSetState(self, kGullFlies);
        self->mStateEnd = -1;
        return;
    }
    if (self->mTime == 0) {
        self->mGoal = self->mPosition;
    }
    self->mAction = 2;
    if (GullGoesOn(self)) {
        return;
    }
    if (self->mStateEnd > 0 && self->mTime >= self->mStateEnd) {
        GullSetState(self, kGullFlies);
        self->mStateEnd = -1;
        return;
    }
    self->mTime++;
}

static void GullFlyRound(Gull* self) {
    if (self->mTime == 0) {
        self->mHasLeft = 0;
        GullNextCurve(self);
    }
    self->mAction = 3;
    if (GullGoesOn(self)) {
        return;
    }
    if (!IS_ON_GROUND(self)) {
        GullFlyAbout(self);
    }
    self->mTime++;
}

static void GullGlide(Gull* self) {
    self->mAction = 4;
    GullSway(self);
    if (GullGoesOn(self)) {
        return;
    }
    self->mTime++;
}

static void GullGoToGoal(Gull* self) {
    self->mAction = 3;
    if (self->mTime == 0) {
        self->mCurveTime = 0;
        self->mFrom = self->mPosition;
        WayTo(NULL, &self->mDistance, NULL, &self->mFrom, &self->mGoal);
        if (self->mDistance < 20) {
            GullSetState(self, kGullLands);
            return;
        }
        self->mCurveFrames = self->mDistance / 20;
        self->mFromStep = self->mMatrix.mRow[2];
    }
    if (GullGoesOn(self)) {
        return;
    }
    if (GullFlyToGoal(self)) {
        GullSetState(self, kGullLands);
        return;
    }
    if (self->mTime > 1800) {
        GullSetState(self, kGullFlies);
        return;
    }
    self->mTime++;
}

static void GullLand(Gull* self) {
    GullFlock* flock = self->mFlock;

    if (IS_AT_BOX(self)) {
        if (!(flock->mFlags & kGullsBoxSeen) || flock->mFlags & kGullsLeave) {
            GullSetState(self, kGullFlies);
            return;
        }
        self->mToStep = self->mMatrix.mRow[2];
        self->mTurn.x = 0;
        self->mTurn.z = 0;
    }
    if (self->mState == kGullLandsOnPerson) {
        Control* person;
        Body* body;
        Vec4 at;

        person = ControlFind(self->mVictimName);
        if (person == NULL) {
            GullSetState(self, kGullFlies);
            self->mStateEnd = -1;
            return;
        }
        body = person->mBody;
        if (body == NULL) {
            GullSetState(self, kGullFlies);
            return;
        }
        MatrixApply(&body->mObject->mParts[self->mPart].mMatrix, &self->mOnPart, &at);
        self->mGoal.x = at.x;
        self->mGoal.y = 128.0f + at.y;
        self->mGoal.z = at.z;
        self->mGoal.w = 1.0f;
        self->mTo = self->mGoal;
    }
    if (self->mTime == 0) {
        self->mAction = 5;
        self->mStartY = self->mGoal.y;
        self->mToStep = self->mGoalStep;
        self->mTurn.x = 0;
        self->mTurn.y = self->mStartYaw;
        self->mTurn.z = 0;
    }
    GullSinkToGoal(self);
    if (self->mMoveDone && FloorDistance(&self->mPosition, &self->mGoal) < 10.0f) {
        self->mNext = self->mGoal;
        if (IS_AT_BOX(self)) {
            GullSetState(self, kGullSitsOnBox);
        } else if (self->mState == kGullLandsToWatch) {
            GullSetState(self, kGullWatches);
        } else if (self->mState == kGullLandsOnPerson) {
            GullSetState(self, kGullSitsOnPerson);
        } else {
            GullSetState(self, kGullSits);
        }
        return;
    }
    self->mTime++;
}

static void GullGoToPerch(Gull* self) {
    GullFlock* flock = self->mFlock;

    if (self->mTime == 0) {
        self->mCurveTime = 0;
        self->mFrom = self->mPosition;
        self->mTo = self->mGoal;
        WayTo(NULL, &self->mDistance, NULL, &self->mFrom, &self->mTo);
        if (self->mDistance < 20) {
            GullSetState(self, kGullHovers);
            return;
        }
        self->mCurveFrames = self->mDistance / 20;
        WayTo(&self->mGoalStep, NULL, NULL, &self->mTo, &self->mBeforeGoal);
        self->mFromStep = self->mMatrix.mRow[2];
        PSVEC4Scale(&self->mFromStep, &self->mFromStep, self->mSpeed * flock->mSpeed);
        PSVEC4Scale(&self->mGoalStep, &self->mToStep, self->mSpeed * flock->mSpeed);
    }
    self->mAction = 3;
    if (GullGoesOn(self)) {
        return;
    }
    if (GullFollowCurve(self)) {
        GullSetState(self, kGullHovers);
        return;
    }
    self->mTime++;
}

static void GullHover(Gull* self) {
    if (self->mTime == 0) {
        self->mSway = lbl_7F493220;
    }
    self->mAction = 6;
    if (GullGoesOn(self)) {
        return;
    }
    GullHoverAtGoal(self);
    self->mTime++;
}

static void GullDoNothing(Gull* self) {
}

static u32 sNoChase[] = {0xEEFD9E};     /* a box of the map where Snake is safe from them (a guess) */

static void GullGoForVictim(Gull* self) {
    GullFlock* flock = self->mFlock;
    MapZone* zone;
    Vec4 to;
    s32 map;
    s32 place;
    s32 next;
    s32 found;

    self->mAction = 3;
    if (!GullFindVictim(self, self->mVictimName)) {
        GullSetState(self, kGullFlies);
        return;
    }
    if (self->mVictim == NULL || self->mVictimTarget == NULL) {
        GullSetState(self, kGullFlies);
        return;
    }
    if (flock->mFlags & kGullsLeave) {
        GullSetState(self, kGullFlies);
        return;
    }
    if (ControlInBoxes(gSnakeControl, sNoChase, 1, 0) & 1) {
        GullSetState(self, kGullFlies);
        return;
    }
    fn_7F103FE4(&self->mPosition, &map, &place);
    if (self->mTime == 0) {
        zone = PlaceZoneAt(place);
        found = GullFindWay(self, &self->mPosition, place, &to, &next);
        if (found == -1) {
            GullSetState(self, kGullFlies);
            return;
        }
        if (found == 1) {
            GullSetState(self, kGullPecks);
            return;
        }
        if (next == 0xFF || place == 0xFF || zone == NULL) {
            GullSetState(self, kGullFlies);
            return;
        }
        self->mCurveTime = 0;
        self->mFrom = self->mPosition;
        self->mTo = to;
        WayTo(NULL, &self->mDistance, NULL, &self->mFrom, &self->mTo);
        if (self->mDistance < 20) {
            GullSetState(self, kGullPecks);
            return;
        }
        self->mCurveFrames = self->mDistance / 20;
        self->mFromStep = self->mMatrix.mRow[2];
        PSVEC4Scale(&self->mFromStep, &self->mFromStep, self->mSpeed * flock->mSpeed);
        PSVEC4Add(&self->mPosition, &self->mVictim->mPosition, &self->mToStep);
        VecNormalize(&self->mToStep, &self->mToStep);
        PSVEC4Scale(&self->mToStep, &self->mToStep, self->mSpeed * flock->mSpeed);
        self->mIsNear = 0;
    }
    if (GullGoesOn(self)) {
        return;
    }
    if (self->mIsNear) {
        found = GullChase(self);
        if (found == 1) {
            GullSetState(self, kGullPecks);
            return;
        }
        if (found == -1) {
            GullSetState(self, kGullFlies);
            return;
        }
    } else if (GullFlyToGoal(self) || PlacesTouch(place, PlaceZone(self->mVictim->mPlace))) {
        self->mIsNear = 1;
    }
    self->mTime++;
}

static void GullPeckVictim(Gull* self) {
    GullFlock* flock = self->mFlock;

    if (self->mVictim == NULL || self->mVictimTarget == NULL) {
        GullSetState(self, kGullFlies);
        return;
    }
    if (flock->mFlags & kGullsLeave) {
        GullSetState(self, kGullFlies);
        return;
    }
    self->mAction = 9;
    if (GullGoesOn(self)) {
        return;
    }
    GullPeck(self);
    if (self->mTime >= 60) {
        GullSetState(self, kGullFlies);
        return;
    }
    self->mTime++;
}

static void GullStart(Gull* self) {
    GullFlock* flock = self->mFlock;
    Vec4 way;

    if (self->mTime == 0) {
        self->mAction = 8;
        self->mSpeed = 60.0f / flock->mSpeed;
    }
    if (!IS_ON_GROUND(self)) {
        if (self->mMotion == 9 && self->mPlayer.mFrame == 30.0f || self->mMotion == 8 && self->mPlayer.mFrame == 69.0f) {
            if (flock->x3c_) {
                self->mTurn.y += GullRandomBetween(flock, -96, 96);
                self->mTurn.x -= GullRandomBetween(flock, 100, 412);
            } else {
                self->mTurn.y += GullRandomBetween(flock, -96, 96);
                self->mTurn.x -= GullRandomBetween(flock, 400, 712);
            }
        }
        PSVEC4Scale(&self->mMatrix.mRow[2], &way, self->mSpeed * flock->mSpeed);
        PSVEC4Add(&self->mPosition, &way, &self->mNext);
    }
    if (self->mMoveDone) {
        GullSetState(self, kGullFlies);
        self->mAction = 3;
        return;
    }
    self->mTime++;
}

static void GullStartSteeply(Gull* self) {
    GullFlock* flock = self->mFlock;
    Vec4 way;

    if (self->mTime == 0) {
        self->mAction = 8;
        self->mTurn.y += GullRandomBetween(flock, -96, 96);
        self->mTurn.x -= GullRandomBetween(flock, 400, 512);
        self->mSpeed = 65.0f / flock->mSpeed;
    }
    PSVEC4Scale(&self->mMatrix.mRow[2], &way, self->mSpeed * flock->mSpeed);
    PSVEC4Add(&self->mPosition, &way, &self->mNext);
    if (self->mMoveDone) {
        GullSetState(self, kGullFlies);
        self->mAction = 3;
        return;
    }
    self->mTime++;
}

static void GullGoOverVictim(Gull* self) {
    GullFlock* flock = self->mFlock;
    Control* victim = self->mVictim;

    if (victim == NULL) {
        GullSetState(self, kGullFlies);
        return;
    }
    if (self->mTime == 0) {
        self->mCurveTime = 0;
        self->mFrom = self->mPosition;
        self->mTo.x = victim->mPosition.x;
        self->mTo.y = 5000.0f + victim->mPosition.y;
        self->mTo.z = victim->mPosition.z;
        WayTo(NULL, &self->mDistance, NULL, &self->mFrom, &self->mTo);
        if (self->mDistance < 20) {
            GullSetState(self, kGullOverVictim);
            return;
        }
        self->mCurveFrames = self->mDistance / 20;
        self->mFromStep = self->mMatrix.mRow[2];
        PSVEC4Scale(&self->mFromStep, &self->mFromStep, self->mSpeed * flock->mSpeed);
        PSVEC4Scale(&self->mGoalStep, &self->mToStep, self->mSpeed * flock->mSpeed);
    }
    self->mAction = 3;
    if (GullGoesOn(self)) {
        return;
    }
    if (GullFollowCurve(self)) {
        GullSetState(self, kGullOverVictim);
        return;
    }
    self->mTime++;
}

static void GullHangOverVictim(Gull* self) {
    if (self->mVictim == NULL || self->mVictimTarget == NULL) {
        GullSetState(self, kGullFlies);
        return;
    }
    self->mAction = 4;
    if (GullGoesOn(self)) {
        return;
    }
    if (GullStayOverVictim(self)) {
        GullSetState(self, kGullFlies);
        return;
    }
    self->mTime++;
}

static void GullHangOverSnake(Gull* self) {
    self->mAction = 4;
    if (!(gSnakeStatus & 1)) {
        GullSetState(self, kGullFlies);
        return;
    }
    if (GullGoesOn(self)) {
        return;
    }
    if (GullStayOverSnake(self)) {
        GullSetState(self, kGullFlies);
        return;
    }
    self->mTime++;
}

static void GullGoToBox(Gull* self) {
    GullFlock* flock = self->mFlock;

    if (!(flock->mFlags & kGullsBoxSeen) || flock->mFlags & kGullsLeave) {
        GullSetState(self, kGullFlies);
        return;
    }
    if (self->mTime == 0) {
        self->mFrom = self->mPosition;
        PSMTX44Copy(&lbl_80580B4C->mObject->mParts[0].mMatrix, &self->mMatrix);
        WayByMatrix(&self->mTo, &self->mGoal, &self->mMatrix);
        PSVEC4Add(&self->mTo, &self->mMatrix.mRow[3], &self->mTo);
        self->mTo.y += 128.0f;
        WayTo(NULL, &self->mDistance, NULL, &self->mFrom, &self->mTo);
        if (self->mDistance < 20) {
            GullSetState(self, kGullLandsOnBox);
            return;
        }
        self->mCurveTime = 0;
        self->mCurveFrames = self->mDistance / 20;
        self->mFromStep = self->mMatrix.mRow[2];
        PSVEC4Scale(&self->mFromStep, &self->mFromStep, self->mSpeed * flock->mSpeed);
        PSVEC4Scale(&self->mGoalStep, &self->mToStep, self->mSpeed * flock->mSpeed);
    }
    if (fn_7F10B744(self->mGrounds, &self->mPosition, &self->mNext, 0x40, 0, 0)) {
        Vec4 way;

        fn_7F10B7C4(&self->mNext);
        PSVEC4Scale(&self->mMatrix.mRow[2], &way, -10.0f);
        PSVEC4Add(&self->mNext, &way, &self->mNext);
        GullSetState(self, kGullTurnsAway);
        return;
    }
    self->mAction = 3;
    if (GullGoesOn(self)) {
        return;
    }
    if (GullFollowBox(self)) {
        GullSetState(self, kGullLandsOnBox);
        return;
    }
    self->mTime++;
}

static void GullGoToWatch(Gull* self) {
    GullFlock* flock = self->mFlock;
    Vec4 low;
    Vec4 high;
    s32 reach;

    if (self->mTime == 0) {
        self->mCurveTime = 0;
        self->mFrom = self->mPosition;
        self->mTo = self->mGoal;
        WayTo(NULL, &self->mDistance, NULL, &self->mFrom, &self->mTo);
        if (self->mDistance < 20) {
            GullSetState(self, kGullLandsToWatch);
            return;
        }
        self->mCurveFrames = self->mDistance / 20;
        self->mFromStep = self->mMatrix.mRow[2];
        PSVEC4Scale(&self->mFromStep, &self->mFromStep, self->mSpeed * flock->mSpeed);
        PSVEC4Scale(&self->mGoalStep, &self->mToStep, self->mSpeed * flock->mSpeed);
    }
    self->mAction = 3;
    if (GullGoesOn(self)) {
        return;
    }
    reach = flock->mReach;
    low.x = self->mPosition.x - reach;
    low.y = self->mPosition.y - reach;
    low.z = self->mPosition.z - reach;
    high.x = self->mPosition.x + reach;
    high.y = self->mPosition.y + reach;
    high.z = self->mPosition.z + reach;
    if (BoxHasPoint(&flock->mSnakeMiddle, &low, &high)) {
        GullSetState(self, kGullStarts);
        self->mStateEnd = -1;
        return;
    }
    if (GullFollowCurve(self)) {
        GullSetState(self, kGullLandsToWatch);
        return;
    }
    self->mTime++;
}

static void GullWatch(Gull* self) {
    GullFlock* flock = self->mFlock;
    Vec4 low;
    Vec4 high;
    s32 reach;

    self->mAction = 1;
    if (GullGoesOn(self)) {
        return;
    }
    reach = flock->mReach;
    low.x = self->mPosition.x - reach;
    low.y = self->mPosition.y - reach;
    low.z = self->mPosition.z - reach;
    high.x = self->mPosition.x + reach;
    high.y = self->mPosition.y + reach;
    high.z = self->mPosition.z + reach;
    if (BoxHasPoint(&flock->mSnakeMiddle, &low, &high)) {
        GullSetState(self, kGullStarts);
        self->mStateEnd = -1;
        return;
    }
    if (self->mStateEnd > 0 && self->mTime >= self->mStateEnd) {
        GullSetState(self, kGullFlies);
        self->mStateEnd = -1;
        return;
    }
    self->mTime++;
}

static void GullGoToPerson(Gull* self) {
    GullFlock* flock = self->mFlock;
    Control* person;
    Body* body;
    Vec4 at;

    if (ControlFind(self->mVictimName) == NULL) {
        GullSetState(self, kGullFlies);
        return;
    }
    if (self->mTime == 0) {
        self->mFrom = self->mPosition;
        self->mTo = self->mGoal;
        WayTo(NULL, &self->mDistance, NULL, &self->mFrom, &self->mTo);
        if (self->mDistance < 20) {
            GullSetState(self, kGullLandsOnPerson);
            return;
        }
        self->mCurveTime = 0;
        self->mCurveFrames = self->mDistance / 20;
        self->mFromStep = self->mMatrix.mRow[2];
        PSVEC4Scale(&self->mFromStep, &self->mFromStep, self->mSpeed * flock->mSpeed);
        PSVEC4Scale(&self->mGoalStep, &self->mToStep, self->mSpeed * flock->mSpeed);
    }
    person = ControlFind(self->mVictimName);
    if (person == NULL) {
        GullSetState(self, kGullFlies);
        return;
    }
    body = person->mBody;
    if (body == NULL) {
        GullSetState(self, kGullFlies);
        return;
    }
    MatrixApply(&body->mObject->mParts[self->mPart].mMatrix, &self->mOnPart, &at);
    self->mGoal.x = at.x;
    self->mGoal.y = 128.0f + at.y;
    self->mGoal.z = at.z;
    self->mGoal.w = 1.0f;
    self->mTo = self->mGoal;
    if (fn_7F10B744(self->mGrounds, &self->mPosition, &self->mNext, 0x40, 0, 0)) {
        Vec4 way;

        fn_7F10B7C4(&self->mNext);
        PSVEC4Scale(&self->mMatrix.mRow[2], &way, -10.0f);
        PSVEC4Add(&self->mNext, &way, &self->mNext);
        GullSetState(self, kGullTurnsAway);
        return;
    }
    self->mAction = 3;
    if (GullGoesOn(self)) {
        return;
    }
    if (GullFlyToGoal(self)) {
        GullSetState(self, kGullLandsOnPerson);
        return;
    }
    self->mTime++;
}

static void GullIsStruck(Gull* self) {
    if (self->mTime == 0) {
        self->mAction = 15;
    }
    if (self->mMoveDone) {
        GullSetMode(self, 0, 0, kGullFlies);
        return;
    }
    self->mTime++;
}

static void GullTurnAway(Gull* self) {
    GullFlock* flock = self->mFlock;
    Vec4 way;

    if (self->mTime == 0) {
        self->mTurnDown = GullRandomBetween(flock, 60, 90);
        self->mTurn.x -= 0x100;
        self->mToStep = self->mMatrix.mRow[1];
        self->mSpeed = 50.0f / flock->mSpeed;
    }
    self->mAction = 7;
    if (self->mSpeed > 0.05f) {
        self->mSpeed -= 0.005f;
    }
    PSVEC4Scale(&self->mToStep, &way, self->mSpeed * flock->mSpeed);
    PSVEC4Add(&self->mPosition, &way, &self->mNext);
    PSVEC4Scale(&self->mMatrix.mRow[2], &way, 0.5f * -self->mSpeed * flock->mSpeed);
    PSVEC4Add(&self->mNext, &way, &self->mNext);
    if (fn_7F10B744(self->mGrounds, &self->mPosition, &self->mNext, 0x40, 0, 0)) {
        fn_7F10B7C4(&self->mNext);
        PSVEC4Scale(&self->mMatrix.mRow[2], &way, -10.0f);
        PSVEC4Add(&self->mNext, &way, &self->mNext);
    }
    if (self->mMoveDone) {
        GullSetMode(self, 0, 0, kGullFlies);
        self->mAction = 3;
        self->mSpeed = 80.0f / flock->mSpeed;
        return;
    }
    self->mTime++;
}

static void GullFallDead(Gull* self) {
    GullFlock* flock = self->mFlock;

    if (self->mTime == 0) {
        Vec4 way;

        PSVEC4Scale(&self->mMatrix.mRow[2], &way, self->mSpeed * flock->mSpeed);
        self->mFall = way;
        self->mSpeed = 1.0f;
    }
    self->mAction = 10;
    if (GullFall(self)) {
        GullSetState(self, kGullDeadLies);
        self->mGoal.x = self->mPosition.x;
        self->mGoal.y = 128.0f + self->mPosition.y;
        self->mGoal.z = self->mPosition.z;
        self->mGoal.w = 1.0f;
        return;
    }
    self->mTime++;
}

static void GullFallAsleep(Gull* self) {
    if (self->mTime == 0) {
        self->mFall = self->mStep;
    }
    self->mAction = 10;
    if (GullFall(self)) {
        GullSetMode(self, 0, 0, kGullAsleepLies);
        self->mGoal.x = self->mPosition.x;
        self->mGoal.y = 128.0f + self->mPosition.y;
        self->mGoal.z = self->mPosition.z;
        self->mGoal.w = 1.0f;
        return;
    }
    self->mTime++;
}

static void GullLieAsleep(Gull* self) {
    GullFlock* flock = self->mFlock;

    if (self->mTime == 0) {
        self->mWakesAt = GullRandomBetween(flock, 3600, 4000);
        GullShowMarks(self, 0);
    }
    self->mAction = 11;
    if (self->mTime % 10 == 0 && GullIsInAir(self)) {
        GullSetMode(self, 0, 0, kGullAsleepFalls);
        GullEndMarks(self);
        return;
    }
    if (self->mTime >= self->mWakesAt) {
        GullSetMode(self, 0, 0, kGullWakes);
        GullEndMarks(self);
        return;
    }
    self->mTime++;
}

static void GullSitAsleep(Gull* self) {
    GullFlock* flock = self->mFlock;

    if (self->mTime == 0) {
        self->mWakesAt = GullRandomBetween(flock, 3600, 4000);
        GullShowMarks(self, 0);
    }
    self->mAction = 12;
    if (self->mTime % 10 == 0 && GullIsInAir(self)) {
        GullSetMode(self, 0, 0, kGullAsleepFalls);
        GullEndMarks(self);
        return;
    }
    if (self->mTime >= self->mWakesAt) {
        GullSetMode(self, 0, 0, kGullWaits);
        GullEndMarks(self);
        return;
    }
    self->mTime++;
}

static void GullWake(Gull* self) {
    if (self->mTime == 0) {
        self->mAction = 13;
    }
    if (self->mMoveDone) {
        GullSetMode(self, 0, 0, kGullFlies);
        GullEndMarks(self);
        return;
    }
    self->mTime++;
}

static void GullWait(Gull* self) {
    GullFlock* flock = self->mFlock;

    if (self->mTime == 0) {
        self->mWakesAt = GullRandomBetween(flock, 3600, 4000);
        GullShowMarks(self, 0);
    }
    self->mAction = 12;
    if (self->mTime >= self->mWakesAt) {
        GullSetMode(self, 0, 0, kGullStarts);
        GullEndMarks(self);
        return;
    }
    self->mTime++;
}

static void GullFallDizzy(Gull* self) {
    if (self->mTime == 0) {
        self->mFall = self->mStep;
    }
    self->mAction = 10;
    if (GullFall(self)) {
        GullSetMode(self, 0, 0, kGullDizzyLies);
        self->mGoal.x = self->mPosition.x;
        self->mGoal.y = 128.0f + self->mPosition.y;
        self->mGoal.z = self->mPosition.z;
        self->mGoal.w = 1.0f;
        return;
    }
    self->mTime++;
}

static void GullLieDizzy(Gull* self) {
    GullFlock* flock = self->mFlock;

    if (self->mTime == 0) {
        self->mWakesAt = GullRandomBetween(flock, 1200, 1500);
        GullShowMarks(self, 1);
    }
    self->mAction = 16;
    if (self->mTime % 10 == 0 && GullIsInAir(self)) {
        GullSetMode(self, 0, 0, kGullDizzyFalls);
        GullEndMarks(self);
        return;
    }
    if (self->mTime >= self->mWakesAt) {
        GullSetMode(self, 0, 0, kGullWakes);
        GullEndMarks(self);
        return;
    }
    self->mTime++;
}

static void GullLieDead(Gull* self) {
    if (self->mTime == 0) {
        self->mRotation.x = 0;
        self->mTurn.x = 0;
    }
    self->mAction = 17;
    if (self->mTime % 10 == 0 && GullIsInAir(self)) {
        GullSetMode(self, 0, 0, kGullDeadFalls);
        GullEndMarks(self);
        return;
    }
    self->mTime++;
}

static void GullRunState(Gull* self) {
    switch (self->mState) {
        case kGullSits:
            GullSit(self);
            break;
        case kGullWalks:
            GullWalkAbout(self);
            break;
        case kGullFlies:
            GullFlyRound(self);
            break;
        case kGullGlides:
            GullGlide(self);
            break;
        case kGullToGoal:
            GullGoToGoal(self);
            break;
        case kGullLands:
            GullLand(self);
            break;
        case kGullToPerch:
            GullGoToPerch(self);
            break;
        case kGullHovers:
            GullHover(self);
            break;
        case kGullIdle:
            GullDoNothing(self);
            break;
        case kGullChases:
            GullGoForVictim(self);
            break;
        case kGullPecks:
            GullPeckVictim(self);
            break;
        case kGullStarts:
            GullStart(self);
            break;
        case kGullStartsSteeply:
            GullStartSteeply(self);
            break;
        case kGullTurnsAway:
            GullTurnAway(self);
            break;
        case kGullToVictim:
            GullGoOverVictim(self);
            break;
        case kGullOverVictim:
            GullHangOverVictim(self);
            break;
        case kGullOverSnake:
            GullHangOverSnake(self);
            break;
        case kGullToBox:
            GullGoToBox(self);
            break;
        case kGullLandsOnBox:
            GullLand(self);
            break;
        case kGullSitsOnBox:
            GullSit(self);
            break;
        case kGullToWatch:
            GullGoToWatch(self);
            break;
        case kGullLandsToWatch:
            GullLand(self);
            break;
        case kGullWatches:
            GullWatch(self);
            break;
        case kGullToPerson:
            GullGoToPerson(self);
            break;
        case kGullLandsOnPerson:
            GullLand(self);
            break;
        case kGullSitsOnPerson:
            GullSit(self);
            break;
        case kGullWakes:
            GullWake(self);
            break;
        case kGullWaits:
            GullWait(self);
            break;
        case kGullDeadFalls:
            GullFallDead(self);
            break;
        case kGullAsleepFalls:
            GullFallAsleep(self);
            break;
        case kGullAsleepLies:
            GullLieAsleep(self);
            break;
        case kGullAsleepSits:
            GullSitAsleep(self);
            break;
        case kGullDizzyFalls:
            GullFallDizzy(self);
            break;
        case kGullDizzyLies:
            GullLieDizzy(self);
            break;
        case kGullDeadLies:
            GullLieDead(self);
            break;
    }
}

static void GullRunHurtState(Gull* self) {
    switch (self->mState) {
        case kGullIsHit:
            GullIsStruck(self);
            break;
        case kGullDeadFalls:
            GullFallDead(self);
            break;
        case kGullAsleepFalls:
            GullFallAsleep(self);
            break;
        case kGullAsleepLies:
            GullLieAsleep(self);
            break;
        case kGullAsleepSits:
            GullSitAsleep(self);
            break;
        case kGullDizzyFalls:
            GullFallDizzy(self);
            break;
        case kGullDizzyLies:
            GullLieDizzy(self);
            break;
        case kGullDeadLies:
            GullLieDead(self);
            break;
    }
}

static void GullThinkWell(Gull* self) {
    if (self->mState < kGullIsHit && GullFeelHits(self)) {
        return;
    }
    GullRunState(self);
}

static void GullThinkHurt(Gull* self) {
    GullRunHurtState(self);
}

void GullThink(Gull* self) {
    self->mSounds = 0;
    switch (self->mMode) {
        case 0:
            GullThinkWell(self);
            break;
        case 1:
            GullThinkHurt(self);
            break;
    }
}

/* The state it is made in. */
void GullSetFirstState(Gull* self, s32 kind) {
    self->mSpeed = 30.0f / self->mFlock->mSpeed;
    switch (kind) {
        case 0:
            GullSetMode(self, 0, 0, kGullSits);
            break;
        case 1:
            GullSetMode(self, 0, 0, kGullStarts);
            break;
        case 2:
            GullSetMode(self, 0, 0, kGullFlies);
            break;
        case 3:
            GullSetMode(self, 0, 0, kGullHovers);
            break;
        case 4:
            GullSetMode(self, 0, 0, kGullWalks);
            break;
        default:
            GullSetMode(self, 0, 0, kGullSits);
            break;
    }
}

void GullPrepare(Gull* self) {
    TransformMake(&self->mPosition, &self->mRotation);
    TransformGet2(&self->mMatrix);
    self->xd8_ = -1;
    self->mAction = 0;
    GullReadMessages(self);
    GullFindVictim(self, self->mVictimName);
    if (self->mState < kGullDizzyFalls || self->mState > kGullAsleepSits) {
        GullEndMarks(self);
    }
    if (self->mState >= kGullDizzyFalls && self->mState <= kGullWakes) {
        GullSetTakeHits(self, GullTakeHitsLying);
    } else {
        GullSetTakeHits(self, GullTakeHits);
    }
    self->mShown = 0;
}

void GullFinish(Gull* self) {
    TargetSetPlace(&self->mTarget, &self->mPosition, self->mMap);
    GullFindSounds(self);
    GullCountWaits(self);
}

void GullShowPlain(Gull* self, s32 body) {
    GullFlock* flock = self->mFlock;

    switch (body) {
        case 0:
            self->mShown = 0;
            break;
        case 1:
            if (flock->mModels[2] && self->mBody2.mObject->mPartCount == 1 && fn_7F173760(&self->mPosition) >= flock->mFar) {
                self->mShown = 1;
            }
            break;
        case 2:
            if (flock->mModels[3] && self->mBody3.mObject->mPartCount == 1 && fn_7F173760(&self->mPosition) >= flock->mFar) {
                self->mShown = 2;
            }
            break;
    }
}

static Vec4 sTargetSize = {150.0f, 150.0f, 150.0f, 1.0f};
static Vec4 sTargetSizeWide = {200.0f, 200.0f, 200.0f, 1.0f};

/* It goes to mNext and turns to mTurn. */
void GullMoveOn(Gull* self) {
    Vec4 before;
    s32 frames;

    if (SnakeStance() != 16 || SnakeStance() != 0x80000) {      /* always: the game's mistake */
        TargetSetSize(&self->mTarget, &sTargetSize);
    } else {
        TargetSetSize(&self->mTarget, &sTargetSizeWide);
    }
    frames = self->mTurnFrames;
    if (frames == 0) {
        EaseAnglesBy8(&self->mRotation, &self->mTurn, 3);
    } else {
        EaseAnglesIn(&self->mRotation, &self->mTurn, frames, 3);
        self->mTurnFrames = frames - 1;
    }
    if (STARTS_STILL(self) || HAS_LANDED(self)) {
        Matrix turned;
        Vec4 step;
        Angles yaw;

        yaw.x = 0;
        yaw.y = self->mRotation.y;
        yaw.z = 0;
        TransformMake(&lbl_7F493220, &yaw);
        TransformGet2(&turned);
        self->mMotionStep.x = self->mPlayer.mBody->mStep->x;
        self->mMotionStep.y = 0.0f;
        self->mMotionStep.z = self->mPlayer.mBody->mStep->z;
        self->mMotionStep.w = 1.0f;
        MatrixApply(&turned, &self->mMotionStep, &step);
        step.y = 0.0f;
        PSVEC4Add(&self->mNext, &step, &self->mNext);
        self->mNext.y = self->mGround
            + self->mPlayer.mMotions->mHeights[(s32)self->mPlayer.mFrame + self->mPlayer.mMotions->mStarts[self->mPlayer.mMotion]];
    }
    before = self->mPosition;
    self->mPosition = self->mNext;
    PSVEC4Subtract(&self->mPosition, &before, &self->mStep);
    TransformMake(&self->mPosition, &self->mRotation);
}
