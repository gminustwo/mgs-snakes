#include "Game/Genome.h"

#include "Engine/GameState.h"
#include "Engine/Vector.h"
#include "Game/Effects.h"
#include "Game/Ground.h"
#include "Game/Walls.h"
#include "Game/Squad.h"
#include "Game/Status.h"

/* What a squad's guard wants (Game/Genome.h): where he goes and what he does there, by the state of the squad. GenomeActs.c obeys. Only
 * what the code shows is known; the names of the states and orders are guesses. */

enum {                              /* Genome.mThinkNow */
    kNowBegins = 0,
    kNowFollows = 1,                /* goes to where Snake was seen */
    kNowFights = 2,
    kNowTakesPost = 3,              /* goes to the zone he is to fight in */
    kNowStartles = 4,
    kNowIsHit1 = 5,                 /* these are begun by GenomeBeginReacting */
    kNowIsHit2 = 6,
    kNowIsHit3 = 7,
    kNowIsHit4 = 8,
    kNowIsHit5 = 9,
    kNowIsHit6 = 10,
    kNowDies = 11,
    kNowLies = 12
};

enum {                              /* Genome.mThinkStep */
    kStepBegins = 0,
    kStepStartles = 1,
    kStepCalls = 2,
    kStepCallsLast = 3,
    kStepFindsWay = 4,
    kStepRunsUp = 5,
    kStepShoots = 6,
    kStepSprays = 7,
    kStepHits = 9,
    kStepKicks = 10,
    kStepThrows = 11,
    kStepShootsOften = 12,
    kStepGoesNear = 13,
    kStepDecides = 14,
    kStepAims = 15,
    kStepTakesPost = 16,
    kStepIsHit = 17,
    kStepRecovers = 18,
    kStepFalls = 19
};

enum {                              /* GuardActs.mOrders, as in GenomeActs.c */
    kWantCall = 0x20,
    kWantThrow = 0x40,
    kWantAim = 0x10000,
    kWantAimWide = 0x20000,
    kWantShoot = 0x40000,
    kWantSpray = 0x80000,
    kWantHit = 0x100000,
    kWantKick = 0x200000,
    kWantShootOnce = 0x2000000
};

enum { kNoZone = 0xFF, kClose = 1000, kAlarmFull = 255, kCallTime = 40, kSaysAlarm = 0xF0 };

/* By the guard's number and gSquadState: how he attacks (see GenomeThinkAim), */
static s32 sAttacks[3][16] = {
    {2, 6, 1, 1, 6, 1, 1, 6, 1, 0, 1, 7, 0, 0, 0, 0},
    {1, 6, 1, 1, 6, 1, 1, 6, 1, 0, 1, 0, 7, 0, 0, 0},
    {1, 6, 1, 1, 6, 1, 1, 6, 1, 0, 1, 0, 0, 7, 0, 0},
};

/* and the zone he goes to. */
static s32 sPosts[3][16] = {
    {38, 38, 14, 36, 36, 14, 36, 36, kNoZone, kNoZone, 38, kNoZone, 38, 38, 0, 0},
    {36, 36, 14, 40, 40, 14, 36, 36, kNoZone, kNoZone, 36, 36, kNoZone, 36, 0, 0},
    {40, 40, 14, 41, 41, 14, 36, 36, kNoZone, kNoZone, 40, 40, 40, kNoZone, 0, 0},
};

static void GenomeCheckDeath(Genome* self) {
    if (self->mActs.mLife <= 0 && self->x1c08_ == 0) {
        SquadGuardDied();
        self->x1c08_ = 1;
        fn_7F2C5DC0(self->mBreath);
    }
}

static void GenomeGoalSnake(Genome* self) {
    self->x1ba0_ = gSnakeSeenPlace;
    ShortsToFloats(&gSnakeSeenAt.x, &self->x1b84_.x);
    self->x1ba4_ = gSnakeSeenMap;
}

static void GenomeGoalPost(Genome* self) {
    s32 zone = self->mSetup.x4_[self->mSetup.mPatrol];
    MapZone* box = fn_7F033764(self->mControl.mMap, zone);

    zone |= zone << 8;
    self->x1ba0_ = zone;
    self->x1b84_.x = box->x;
    self->x1b84_.y = box->y;
    self->x1b84_.z = box->z;
    self->x1ba4_ = self->mStartMap;
}

/* Sets out for his post, or for Snake if he has none. */
static void GenomeSetOut(Genome* self) {
    if (self->mSetup.x4_[self->mSetup.mPatrol] == kNoZone) {
        self->mThink = 0;
        self->mThinkNow = kNowFollows;
        self->mThinkStep = kStepFindsWay;
    } else {
        self->mThink = 0;
        self->mThinkNow = kNowTakesPost;
        self->mThinkStep = kStepTakesPost;
        GenomeGoalPost(self);
    }
    self->mThinkTime = 0;
    self->x1b04_ = 1;
}

static void GenomeStartle(Genome* self) {
    self->mThink = 0;
    self->mThinkNow = kNowStartles;
    self->mThinkStep = kStepStartles;
    self->mThinkTime = 0;
}

/* The direction of the next zone on the way to his goal; -1: he is in the goal's, or next to it. */
static s32 GenomeFindWay(Genome* self) {
    Vec4 last;
    Vec4 way;
    Angles between;
    Angles from;
    Angles to;
    Vec4* goal;
    s32 here;
    s32 place;
    MapZone* box;
    s32 zone;
    s32 door;
    s32 distance;

    fn_7F039A44();
    if (self->x1ba4_ == self->mControl.mMapBit) {
        place = self->x1ba0_;
        goal = &self->x1b84_;
    } else {
        zone = SquadTableFind(self->mControl.mMapBit, self->x1ba4_);
        place = zone | zone << 8;
        box = fn_7F033764(self->mControl.mMap, zone);
        goal = &self->x1b84_;
        self->x1b84_.x = box->x;
        self->x1b84_.y = box->y;
        self->x1b84_.z = box->z;
    }
    here = fn_7F1025F8(self->mControl.mMap, &self->mControl.mPosition, self->x1bb4_);
    self->x1bb4_ = here;
    distance = fn_7F1027E8(here, self->x1bb8_);
    if (place != self->x1b9c_ || distance <= 0) {
        self->x1b9c_ = place;
        if (fn_7F1027E8(here, place) <= 1) {
            if (self->x1ba4_ == self->mControl.mMapBit) {
                self->x1bc4_ = *goal;
                self->x1bb8_ = place;
                FloatsToShorts(&self->mControl.mPosition.x, &from.x);
                FloatsToShorts(&self->x1bc4_.x, &to.x);
                ShortsSubtract(&to.x, &from.x, &between.x);
                ShortsToFloats(&between.x, &last.x);
                self->mActs.mWantedYaw = VecYaw(&last);
                return -1;
            }
            door = SquadTableFind(self->x1ba4_, self->mControl.mMapBit);
            self->mControl.mMapBit = self->x1ba4_;
            fn_7F039A44();
            box = fn_7F033764(self->mControl.mMap, door);
            self->mControl.mPosition.x = box->x;
            self->mControl.mPosition.y = box->y;
            self->mControl.mPosition.z = box->z;
            self->x1bb4_ = -1;
            self->x1b9c_ = -1;
            return self->mControl.mRotation.y;
        }
        zone = PlaceZone(fn_7F1029CC(here, place, &self->mControl.mPosition));
        box = fn_7F033764(self->mControl.mMap, zone);
        if (self->x1ba8_ == 4000) {
            self->x1bc4_.x = box->x + 250.0f;
            self->x1bc4_.y = box->y;
            self->x1bc4_.z = box->z + 250.0f;
        } else {
            self->x1bc4_.x = box->x;
            self->x1bc4_.y = box->y;
            self->x1bc4_.z = box->z;
        }
        self->x1bc4_.x = box->x;        /* so the 250 are lost */
        self->x1bc4_.y = box->y;
        self->x1bc4_.z = box->z;
        self->x1bb8_ = fn_7F0337D4(self->mControl.mMap, zone, zone);
    }
    VecSubtract(&self->x1bc4_, &self->mControl.mPosition, &way);
    way.y = 0.0f;
    return VecYaw(&way);
}

static s32 GenomeStartles(Genome* self) {
    if (self->mThinkTime == 0 && !(self->mDoes & 8)) {
        fn_7F0EB8FC(&self->mActs, 0, 0x20008000);
    }
    if (self->mThinkTime < kCallTime) {
        self->mActs.mOrders |= kWantCall;
    } else {
        return 1;
    }
    self->mThinkTime++;
    return 0;
}

static s32 GenomeCalls(Genome* self) {
    if (self->mThinkTime == 0) {
        fn_7F0EB8FC(&self->mActs, 0, 0x20008000);
    }
    if (self->mThinkTime > kCallTime) {
        return 1;
    }
    self->mThinkTime++;
    return 0;
}

/* 1: he is there. */
static s32 GenomeGoes(Genome* self) {
    if (self->mThinkTime % 64 == 0) {
        self->x1bb4_ = -1;
        self->x1b9c_ = -1;
        GenomeFindWay(self);
    }
    self->mActs.mWantedYaw = GenomeFindWay(self);
    if (self->mActs.mWantedYaw < 0) {
        return 1;
    }
    self->mThinkTime++;
    return 0;
}

/* How far from him the wall is that hides Snake, -1: none does. */
static s32 GenomeWallBefore(Genome* self) {
    Vec4 at;
    Vec4 snake;
    Vec4* to;

    MapSetCurrent(self->mControl.mMapBit);
    MapOfBits(self->mControl.mMapBit);
    to = &at;
    snake = gSnakePosition;
    at = self->mControl.mPosition;
    if (fn_7F10B744(self->mControl.mMap, &snake, to, 12, 0, 0)) {
        fn_7F10B7C4(to);
        VecSubtract(to, &snake, &snake);
        return VecLength(&snake);
    }
    return -1;
}

/* 1: his goal is nearer than that. Else turns to it. */
static s32 GenomeIsNear(Genome* self, s32 range) {
    Vec4 way;
    s32 x, z;

    x = self->x1b84_.x - self->mControl.mPosition.x;
    way.x = x;
    z = self->x1b84_.z - self->mControl.mPosition.z;
    way.z = z;
    if (x > -range && x < range && z > -range && z < range) {
        return 1;
    }
    self->mActs.mWantedYaw = VecYaw(&way);
    self->mThinkTime++;
    return 0;
}

/* 1: he is there, -1: he must look for another way. */
static s32 GenomeRunsUp(Genome* self) {
    GenomeGoalSnake(self);
    if (self->mControl.mMapBit != self->x1ba4_) {
        return -1;
    }
    if (self->mThinkTime & 0x20) {
        self->x1bb4_ = fn_7F1025F8(self->mControl.mMap, &self->mControl.mPosition, -1);
        if (fn_7F1027E8(self->x1bb4_, self->x1ba0_) > 1) {
            return -1;
        }
    }
    return GenomeIsNear(self, 1500);
}

static s32 GenomeThinkShoot(Genome* self) {
    self->mActs.mWantedYaw = self->mSnakeYaw;
    self->mActs.mOrders |= kWantAim;
    if (self->mThinkTime == 0) {
        self->mActs.mOrders |= kWantShoot;
    } else if (self->mThinkTime == 8) {
        return 1;
    }
    self->mThinkTime++;
    return 0;
}

static s32 GenomeThinkSpray(Genome* self) {
    self->mActs.mOrders |= kWantAimWide;
    if (self->mThinkTime == 0) {
        self->mActs.mOrders |= kWantSpray;
    }
    if (self->mThinkTime > 160) {
        return 1;
    }
    self->mActs.mWantedYaw = 0xA00;
    self->mThinkTime++;
    return 0;
}

static s32 GenomeThinkHit(Genome* self) {
    self->mActs.mOrders |= kWantAim;
    if (self->mThinkTime == 0) {
        self->mActs.mOrders |= kWantHit;
    } else if (self->mBody.mMotion->mLayers->mFlags & 4) {
        return 1;
    }
    self->mThinkTime++;
    return 0;
}

static s32 GenomeThinkKick(Genome* self) {
    self->mActs.mOrders |= kWantAim;
    self->mActs.mWantedYaw = self->mSnakeYaw;
    if (self->mThinkTime == 0) {
        self->mActs.mOrders |= kWantKick;
    } else if (self->mBody.mMotion->mLayers->mFlags & 4) {
        return 1;
    }
    self->mThinkTime++;
    return 0;
}

static s32 GenomeThinkThrow(Genome* self) {
    s32 time = self->mThinkTime;

    self->mActs.mOrders |= kWantAim;
    if (time == 0) {
        if (!(time & 1)) {
            self->mActs.mOrders |= kWantThrow;
        }
    } else if (time >= 120) {
        return 1;
    }
    self->mThinkTime++;
    return 0;
}

static s32 GenomeThinkBurst(Genome* self) {
    s32 time = self->mThinkTime;

    self->mActs.mOrders |= kWantAim;
    if (time < 20) {
        if (time % 5 == 0) {
            self->mActs.mOrders |= kWantShootOnce;
        }
    } else if (time >= 40) {
        return 1;
    }
    if (gSnakePosition.z > 10500.0f && (gSnakePosition.x > 7500.0f || gSnakePosition.x < 5500.0f)) {
        self->mActs.mWantedYaw &= 0xFFF;
        if (self->mActs.mWantedYaw > 38 && self->mActs.mWantedYaw < 0x400) {
            self->mActs.mWantedYaw = 38;
        }
        if (self->mActs.mWantedYaw < 6 || self->mActs.mWantedYaw > 0xC00) {
            self->mActs.mWantedYaw = 6;
        }
    }
    self->mThinkTime++;
    return 0;
}

static s32 GenomeGoesNear(Genome* self) {
    if (self->mSnakeDistance < kClose) {
        self->mActs.mOrders |= kWantAim;
        return 1;
    }
    self->mActs.mWantedYaw = self->mSnakeYaw;
    self->mThinkTime++;
    return 0;
}

/* He aims for a while. Returns the next step, 0: none yet. */
static s32 GenomeThinkAim(Genome* self) {
    self->mActs.mOrders |= kWantAim;
    if (self->mThinkTime == 16) {
        self->mThinkTime += RandomUnsigned(16);
    }
    self->mActs.mWantedYaw = self->mSnakeYaw;
    self->mActs.mWantedYaw &= 0xFFF;
    if (gSnakePosition.z > 10500.0f && (gSnakePosition.x > 7500.0f || gSnakePosition.x < 5500.0f)) {
        if (self->mActs.mWantedYaw > 38 && self->mActs.mWantedYaw < 0x400) {
            self->mActs.mWantedYaw = 38;
        }
        if (self->mActs.mWantedYaw < 5 || self->mActs.mWantedYaw > 0xC00) {
            self->mActs.mWantedYaw = 5;
        }
    }
    if (self->mThinkTime > 36) {
        switch (sAttacks[self->mSetup.mNumber][self->x1c04_]) {
        case 0:
            if (self->x1b5a_ == 2) {
                if (self->mSnakeDistance < 1500 && !(gSnakeStatus & 0x10) && !(gSnakeStatus & 0x20) && !(gSnakeStatus & 0x4000)) {
                    return kStepKicks;
                }
                return kStepShoots;
            }
            return kStepDecides;
        case 3:
            return kStepSprays;
        case 6:
            self->mActs.mWantedYaw += 47;
            return kStepShootsOften;
        case 5:
            return kStepGoesNear;
        case 1:
            return kStepDecides;
        case 2:
            return RandomUnsigned(8) ? kStepDecides : kStepThrows;
        case 7:
            return kStepHits;
        }
    }
    if (self->x1c04_ != gSquadState) {
        return kStepDecides;
    }
    self->mThinkTime++;
    return 0;
}

static s32 GenomeDecides(Genome* self) {
    self->mActs.mWantedYaw = self->mSnakeYaw;
    self->mActs.mOrders |= kWantAim;
    self->x1c04_ = gSquadState;
    self->mSetup.x4_[self->mSetup.mPatrol] = sPosts[self->mSetup.mNumber][self->x1c04_];
    return kStepAims;
}

static void GenomeHit1(Genome* self) {
    GenomeCheckDeath(self);
    if (self->mActs.xf44_) {
        if (self->mActs.mLife <= 0) {
            self->mThinkNow = kNowDies;
            self->mThinkStep = kStepFalls;
        } else if ((self->mActs.xf0c_ & 0xC) == 0xC) {
            self->mThinkNow = kNowLies;
            self->mThinkStep = kStepRecovers;
        } else {
            self->mWork.xec_ |= 0x20;
            self->mThinkStep = kStepRecovers;
        }
        self->mThinkTime = 0;
    } else {
        self->mThinkTime++;
    }
}

static void GenomeHit2(Genome* self) {
    if (self->mActs.xf44_) {
        if (self->mActs.mLife <= 0) {
            self->mThinkNow = kNowDies;
            self->mThinkStep = kStepFalls;
        } else {
            self->mWork.xec_ |= 0x20;
            self->mThinkStep = kStepRecovers;
        }
        self->mThinkTime = 0;
    } else {
        self->mThinkTime++;
    }
}

static void GenomeHit3(Genome* self) {
    if (self->mActs.xf44_) {
        if (self->mActs.mLife <= 0) {
            self->mThinkNow = kNowDies;
            self->mThinkStep = kStepFalls;
        } else {
            self->mWork.xec_ |= 0x20;
            self->mThinkStep = kStepRecovers;
        }
        self->mThinkTime = 0;
    } else {
        self->mThinkTime++;
    }
}

static void GenomeHit4(Genome* self) {
    if (self->mActs.xf44_) {
        if (self->mActs.mLife <= 0) {
            self->mThinkNow = kNowDies;
            self->mThinkStep = kStepFalls;
        } else {
            self->mWork.xec_ |= 0x20;
            self->mThinkStep = kStepRecovers;
        }
        self->mThinkTime = 0;
    } else {
        self->mThinkTime++;
    }
}

static void GenomeHit5(Genome* self) {
    if (self->mActs.xf44_) {
        if (self->mActs.mLife <= 0) {
            self->mThinkNow = kNowDies;
            self->mThinkStep = kStepFalls;
        } else {
            self->mWork.xec_ |= 0x20;
            self->mThinkStep = kStepRecovers;
        }
        self->mThinkTime = 0;
    } else {
        self->mThinkTime++;
    }
}

static void GenomeFalls(Genome* self) {
    if (self->mThinkTime == 0) {
        fn_7F09FC94(self, 0);
        gSquad.mSlots[self->mSetup.mNumber].mState = kSlotOut;
        self->mThinkTime++;
    }
}

static void GenomeIsDead(Genome* self) {
    if (self->mThinkTime == 0) {
        self->mWork.xec_ |= 0x80000000;
    }
    self->mThinkTime++;
}

static void GenomeLies(Genome* self) {
    if (self->mActs.xf44_) {
        self->mThinkNow = kNowDies;
        self->mThinkStep = kStepFalls;
        self->mThinkTime = -1;
    }
    self->mThinkTime++;
}

static void GenomeHit6(Genome* self) {
    if (self->mActs.xf44_) {
        self->mThinkNow = kNowDies;
        self->mThinkStep = kStepFalls;
    }
    self->mThinkTime++;
}

static void GenomeCounts(Genome* self) {
    self->mThinkTime++;
}

static void GenomeTakeOrders(Genome* self) {
    self->x1c04_ = gSquadState;
    self->mSetup.x4_[self->mSetup.mPatrol] = sPosts[self->mSetup.mNumber][self->x1c04_];
    GenomeSetOut(self);
}

static void GenomeNowBegins(Genome* self) {
    switch (self->mThinkStep) {
    case kStepBegins:
        GenomeTakeOrders(self);
        break;
    }
}

static void GenomeNowStartles(Genome* self) {
    switch (self->mThinkStep) {
    case kStepStartles:
        if (GenomeStartles(self)) {
            self->mThinkNow = kNowFights;
            self->mThinkStep = kStepDecides;
            self->mThinkTime = 0;
        }
        break;
    case kStepCalls:
        if (GenomeCalls(self)) {
            self->mThink = 0;
            self->mThinkNow = kNowTakesPost;
            self->mThinkStep = kStepTakesPost;
            self->x1b04_ = 1;
            self->mThinkTime = 0;
            self->x1b10_ = kSaysAlarm;
            self->mAlarm = kAlarmFull;
        }
        break;
    case kStepCallsLast:
        if (GenomeCalls(self)) {
            GenomeSetOut(self);
            self->x1b10_ = kSaysAlarm;
            self->mAlarm = kAlarmFull;
        }
        break;
    }
}

static void GenomeNowFights(Genome* self) {
    s32 next;

    switch (self->mThinkStep) {
    case kStepShoots:
        if (GenomeThinkShoot(self)) {
            self->mThinkStep = kStepDecides;
            self->mThinkTime = 0;
        }
        break;
    case kStepSprays:
        if (GenomeThinkSpray(self)) {
            self->mThinkStep = kStepDecides;
            self->mThinkTime = 0;
        }
        break;
    case kStepHits:
        if (GenomeGoesNear(self)) {
            self->mThinkStep = kStepDecides;
            self->mThinkTime = 0;
            if (self->mSnakeDistance < kClose && GenomeThinkHit(self)) {
                self->mThinkStep = kStepDecides;
                self->mThinkTime = 0;
            }
        }
        break;
    case kStepKicks:
        if (GenomeThinkKick(self)) {
            self->mThinkStep = kStepDecides;
            self->mThinkTime = 0;
        }
        break;
    case kStepThrows:
        if (GenomeThinkThrow(self)) {
            self->mThinkStep = kStepDecides;
            self->mThinkTime = 0;
        }
        if (SquadIsAlarmed() && self->mSnakeDistance > gGenomeLookLength + 2000) {
            GenomeStartle(self);
        }
        break;
    case kStepShootsOften:
        if (GenomeThinkBurst(self)) {
            self->mThinkStep = kStepDecides;
            self->mThinkTime = 0;
        }
        if (SquadIsAlarmed() && self->mSnakeDistance > gGenomeLookLength + 2000) {
            GenomeStartle(self);
        }
        break;
    case kStepGoesNear:
        if (GenomeGoesNear(self)) {
            self->mThinkStep = kStepKicks;
            self->mThinkTime = 0;
        }
        break;
    case kStepAims:
        next = GenomeThinkAim(self);
        if (next) {
            self->mThinkStep = next;
            self->mThinkTime = 0;
        }
        if (SquadIsAlarmed() && self->mSnakeDistance > gGenomeLookLength + 2000) {
            GenomeStartle(self);
        }
        break;
    case kStepDecides:
        next = GenomeDecides(self);
        if (next) {
            self->mThinkStep = next;
            self->mThinkTime = 0;
        }
        if (self->mSetup.x4_[self->mSetup.mPatrol] == kNoZone) {
            if (self->x1bb4_ != gSnakeSeenPlace && gSnakePosition.z < -15000.0f && self->mSnakeDistance > self->x1ba8_) {
                GenomeSetOut(self);
            }
        } else if (!fn_7F10377C(self->mControl.mMap, &self->mControl.mPosition, self->mSetup.x4_[self->mSetup.mPatrol])) {
            GenomeSetOut(self);
        }
        break;
    }
    if (self->x1b5a_ == 2) {
        SquadTellPlace();
        self->mAlarm = kAlarmFull;
    }
}

static void GenomeNowFollows(Genome* self) {
    s32 result;

    switch (self->mThinkStep) {
    case kStepFindsWay:
        GenomeGoalSnake(self);
        if (GenomeGoes(self)) {
            self->mThinkStep = kStepRunsUp;
            self->mThinkTime = 0;
        }
        break;
    case kStepRunsUp:
        result = GenomeRunsUp(self);
        if (result < 0) {
            self->mThinkStep = kStepFindsWay;
            self->mThinkTime = 0;
        } else if (result > 0) {
            self->mThinkNow = kNowFights;
            self->mThinkStep = kStepDecides;
            self->mThinkTime = 0;
        }
        break;
    }
    if ((self->mSnakeDistance < self->x1ba8_ && gState->x126_ == 0) || gSnakePosition.z > -15000.0f) {
        if (GenomeWallBefore(self) == -1) {
            self->mActs.mOrders |= kWantAim;
            self->mActs.mWantedYaw = self->mSnakeYaw;
            self->mThinkNow = kNowFights;
            self->mThinkStep = kStepDecides;
            self->mThinkTime = 0;
        }
    }
    if (self->x1b5a_ == 2) {
        self->mAlarm = kAlarmFull;
    }
    SquadTellPlace();
}

static void GenomeNowTakesPost(Genome* self) {
    switch (self->mThinkStep) {
    case kStepTakesPost:
        if (GenomeGoes(self)) {
            self->mThinkNow = kNowFights;
            self->mThinkStep = kStepDecides;
            self->mThinkTime = 0;
        }
        break;
    }
    if (self->mSnakeDistance < kClose && gState->x126_ == 0) {
        self->mActs.mOrders |= kWantAim;
        self->mThinkNow = kNowFights;
        self->mThinkStep = kStepKicks;
        self->mThinkTime = 0;
    }
}

static void GenomeReacts1(Genome* self) {
    switch (self->mThinkStep) {
    case kStepIsHit:
        GenomeHit1(self);
        break;
    case kStepRecovers:
        GenomeCounts(self);
        break;
    }
}

static void GenomeReacts2(Genome* self) {
    switch (self->mThinkStep) {
    case kStepIsHit:
        GenomeHit2(self);
        break;
    case kStepRecovers:
        GenomeCounts(self);
        break;
    }
}

static void GenomeReacts3(Genome* self) {
    switch (self->mThinkStep) {
    case kStepIsHit:
        GenomeHit3(self);
        break;
    case kStepRecovers:
        GenomeCounts(self);
        break;
    }
}

static void GenomeReacts4(Genome* self) {
    switch (self->mThinkStep) {
    case kStepIsHit:
        GenomeHit4(self);
        break;
    case kStepRecovers:
        GenomeCounts(self);
        break;
    }
}

static void GenomeReacts5(Genome* self) {
    switch (self->mThinkStep) {
    case kStepIsHit:
        GenomeHit5(self);
        break;
    case kStepRecovers:
        GenomeCounts(self);
        break;
    }
}

static void GenomeNowDies(Genome* self) {
    GenomeCheckDeath(self);
    switch (self->mThinkStep) {
    case kStepFalls:
        GenomeFalls(self);
        break;
    case kStepRecovers:
        GenomeIsDead(self);
        break;
    }
}

static void GenomeNowLies(Genome* self) {
    GenomeCheckDeath(self);
    switch (self->mThinkStep) {
    case kStepRecovers:
        GenomeLies(self);
        break;
    }
}

static void GenomeReacts6(Genome* self) {
    switch (self->mThinkStep) {
    case kStepIsHit:
        GenomeHit6(self);
        break;
    }
}

static void GenomeWants(Genome* self) {
    switch (self->mThinkNow) {
    case kNowBegins:
        GenomeNowBegins(self);
        break;
    case kNowFollows:
        GenomeNowFollows(self);
        break;
    case kNowFights:
        GenomeNowFights(self);
        break;
    case kNowTakesPost:
        GenomeNowTakesPost(self);
        break;
    case kNowStartles:
        GenomeNowStartles(self);
        break;
    }
}

static void GenomeReacts(Genome* self) {
    switch (self->mThinkNow) {
    case kNowIsHit1:
        GenomeReacts1(self);
        break;
    case kNowIsHit2:
        GenomeReacts2(self);
        break;
    case kNowIsHit3:
        GenomeReacts3(self);
        break;
    case kNowIsHit4:
        GenomeReacts4(self);
        break;
    case kNowIsHit5:
        GenomeReacts5(self);
        break;
    case kNowDies:
        GenomeNowDies(self);
        break;
    case kNowLies:
        GenomeNowLies(self);
        break;
    case kNowIsHit6:
        GenomeReacts6(self);
        break;
    }
}

/* He was hit: from now on he only reacts, by what the hit did to him. */
static void GenomeBeginReacting(GuardWork* work) {
    GuardActs* acts = work->mActs;
    Genome* self = acts->mActor;

    acts->mObey = fn_7F09F2E4;
    acts->mWantedYaw = -1;
    acts->mOrders = 0;
    acts->xfc8_ = -1;
    self->mThink = 1;
    switch (acts->xef8_) {
    case 1:
        self->mThinkNow = kNowIsHit1;
        break;
    case 3:
        self->mThinkNow = kNowIsHit2;
        break;
    case 5:
        self->mThinkNow = kNowIsHit3;
        break;
    case 6:
        self->mThinkNow = kNowIsHit4;
        break;
    case 7:
        self->mThinkNow = kNowIsHit5;
        break;
    case 9:
        self->mThinkNow = kNowIsHit5;
        break;
    case 11:
        self->mThinkNow = kNowIsHit6;
        break;
    default:
        self->mThinkNow = kNowIsHit1;
        break;
    }
    self->mThinkStep = kStepIsHit;
    self->mThinkTime = 0;
}

static void GenomeEndReacting(Genome* self) {
    GuardActs* acts = self->mWork.mActs;

    acts->mObey = GenomeIsReady;
    acts->xfc8_ = -1;
    acts->mOrders = 0;
    acts->mWantedYaw = -1;
    self->mThink = 0;
    self->mThinkNow = kNowFights;
    self->mThinkStep = kStepAims;
    self->mThinkTime = 0;
    acts->xf46_ = 9;
}

static void GenomeCheckHit(Genome* self) {
    if (fn_7F0E9788(&self->mWork)) {
        GenomeBeginReacting(&self->mWork);
    }
}

static void GenomeCheckRecovered(Genome* self) {
    GuardWork* work = &self->mWork;

    if (self->mWork.xec_ & 0x20) {
        work->mGunFlags &= ~4;
        GenomeEndReacting(self);
        if (fn_7F0E9788(work)) {
            GenomeBeginReacting(work);
        }
    }
    SquadRaiseAlarm();
}

void fn_7F09E590(Genome* self) {
    self->mActs.mWantedYaw = -1;
    self->mActs.mOrders = 0;
    self->x1af4_ = self->x1af4_ <= 0 ? 0 : self->x1af4_ - 1;
    self->mAlarm = kAlarmFull;
    switch (self->mThink) {
    case 0:
        GenomeWants(self);
        GenomeCheckHit(self);
        break;
    case 1:
        GenomeReacts(self);
        GenomeCheckRecovered(self);
        break;
    }
}
