#include "Engine/GameState.h"
#include "Engine/Vector.h"
#include "Game/Ambush.h"
#include "Game/Effects.h"
#include "Game/Ground.h"
#include "Game/SoundPlace.h"
#include "Game/Spots.h"
#include "Game/Status.h"

/* What an ambush's guard wants, by the state of the ambush; see Game/GenomeThink.c. AmbusherActs.c obeys. Only what the code shows is
 * known; the names of the states and orders are guesses. */

enum {                              /* Ambusher.mThinkNow */
    kNowBegins = 0,
    kNowFollows = 1,                /* goes to where Snake was seen */
    kNowFights = 2,
    kNowTakesPost = 3,              /* goes to the zone he is to fight in */
    kNowStartles = 4,
    kNowIsHit1 = 5,                 /* these are begun by AmbusherBeginReacting */
    kNowIsHit2 = 6,
    kNowIsHit3 = 7,
    kNowIsHit4 = 8,
    kNowIsHit5 = 9,
    kNowIsHit6 = 10,
    kNowDies = 11,
    kNowLies = 12
};

enum {                              /* Ambusher.mThinkStep */
    kStepBegins = 0,
    kStepStartles = 1,
    kStepCalls = 2,
    kStepCallsLast = 3,
    kStepFindsWay = 4,
    kStepRunsUp = 5,
    kStepShoots = 6,
    kStepSprays = 7,
    kStepThrows = 9,
    kStepKicks = 10,
    kStepShootsOften = 11,
    kStepNone12 = 12,               /* these two: for attacks that sAttacks doesn't have, and nothing handles them */
    kStepNone13 = 13,
    kStepDecides = 14,
    kStepAims = 15,
    kStepTakesPost = 16,
    kStepIsHit = 17,
    kStepRecovers = 18,
    kStepFalls = 19,
    kStepFindsSpot = 20
};

enum {                              /* GuardActs.mOrders, as in AmbusherActs.c */
    kWantCall = 0x20,
    kWantAim = 0x10000,
    kWantAimWide = 0x20000,
    kWantShoot = 0x40000,
    kWantSpray = 0x80000,
    kWantThrow = 0x100000,
    kWantKick = 0x200000
};

enum { kNoZone = 0xFF, kClose = 800, kAlarmFull = 255, kCallTime = 40, kSaysAlarm = 0xF0, kSaysReturn = 0xF6 };

/* By the guard's number: where he throws, */
static Angles sThrowAt[3] = {{5750, 0, -1000, 0}, {6250, 0, 500, 0}, {5750, 0, 2000, 0}};

/* and with gAmbushState: how he attacks (see AmbusherThinkAim), */
static s32 sAttacks[4][16] = {
    {0, 0, 1, 0, 0, 1, 0, 0, 1, 0, 0, 1, 0, 0, 0, 0},
    {0, 0, 1, 0, 1, 2, 0, 1, 2, 0, 0, 1, 0, 0, 0, 0},
    {0, 1, 2, 0, 0, 1, 0, 0, 1, 0, 1, 2, 0, 0, 0, 0},
    {0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0},
};

/* and the zone he goes to. */
static s32 sPosts[4][16] = {
    {0, 0, 3, 3, 3, 2, 2, 2, 3, 3, 3, 0, 0, 0, 0, 0},
    {1, 1, 2, 2, 32, 32, 3, 9, 9, 2, 2, 1, 0, 0, 0, 0},
    {3, 23, 23, 0, 0, 1, 1, 1, 0, 0, 6, 6, 0, 0, 0, 0},
    {2, 2, 2, 2, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0},
};

/* 1: he sees one of the common spots that he hasn't looked at before. */
static s32 AmbusherFindSpot(Ambusher* self) {
    Spot* next;
    Spot* spot;
    Vec4 way;
    s32 i;
    s32 isKnown;
    s32 distance;
    s32 yaw;

    if (gCommonSpots.mFirst == NULL) {
        return 0;
    }
    next = gCommonSpots.mFirst;
    while (next != NULL) {
        spot = next;
        next = spot->mNext;
        isKnown = 0;
        if (!(spot->mValue & 0x20)) {
            continue;
        }
        for (i = 0; i < kSeenSpots; i++) {
            if (spot->mNumber == self->mSeen[i]) {
                isKnown = 1;
            }
        }
        if (isKnown) {
            continue;
        }
        VecSubtract(&spot->mPosition, &self->mControl.mPosition, &way);
        way.y = 0.0f;
        distance = VecLength(&way);
        yaw = VecYaw(&way);
        if (distance < self->mLookLength - 3500 && AngleBetween(self->mControl.mRotation.y, yaw) < self->mLookWidth) {
            self->mSeen[self->mSeenNext] = spot->mNumber;
            if (self->mSeenNext < kSeenSpots - 1) {
                self->mSeenNext++;
            } else {
                self->mSeenNext = 0;
            }
            self->mThinkNow = kNowStartles;
            self->mThinkStep = kStepFindsSpot;
            self->mThinkTime = 0;
            return 1;
        }
    }
    return 0;
}

static void AmbusherGoalSnake(Ambusher* self) {
    self->mGoalPlace = gAmbushSeenPlace;
    ShortsToFloats(&gAmbushSeenAt.x, &self->mGoal.x);
    self->mGoalMap = gAmbushSeenMap;
}

static void AmbusherGoalPost(Ambusher* self) {
    s32 zone = self->mSetup.x4_[self->mSetup.mPatrol];
    MapZone* box = fn_7F033764(self->mControl.mMap, zone);

    zone |= zone << 8;
    self->mGoalPlace = zone;
    self->mGoal.x = box->x;
    self->mGoal.y = box->y;
    self->mGoal.z = box->z;
    self->mGoalMap = self->mStartMap;
}

/* Sets out for his post, or for Snake if he has none. */
static void AmbusherSetOut(Ambusher* self) {
    if (self->mSetup.x4_[self->mSetup.mPatrol] == kNoZone) {
        self->mThink = 0;
        self->mThinkNow = kNowFollows;
        self->mThinkStep = kStepFindsWay;
    } else {
        self->mThink = 0;
        self->mThinkNow = kNowTakesPost;
        self->mThinkStep = kStepTakesPost;
        AmbusherGoalPost(self);
    }
    self->mThinkTime = 0;
    self->x1b04_ = 1;
}

static void AmbusherBegin(Ambusher* self) {
    self->mThink = 0;
    self->mThinkNow = kNowBegins;
    self->mThinkStep = kStepBegins;
    self->mThinkTime = 0;
    self->x1b04_ = 1;
}

/* The direction of the next zone on the way to his goal; -1: he is in the goal's, or next to it. */
static s32 AmbusherFindWay(Ambusher* self) {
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
    if (self->mGoalMap == self->mControl.mMapBit) {
        place = self->mGoalPlace;
        goal = &self->mGoal;
    } else {
        zone = AmbushTableFind(self->mControl.mMapBit, self->mGoalMap);
        place = zone | zone << 8;
        box = fn_7F033764(self->mControl.mMap, zone);
        goal = &self->mGoal;
        self->mGoal.x = box->x;
        self->mGoal.y = box->y;
        self->mGoal.z = box->z;
    }
    here = fn_7F1025F8(self->mControl.mMap, &self->mControl.mPosition, self->mPlace);
    self->mPlace = here;
    distance = fn_7F1027E8(here, self->mWayPlace);
    if (place != self->mWayGoal || distance <= 0) {
        self->mWayGoal = place;
        if (fn_7F1027E8(here, place) <= 1) {
            if (self->mGoalMap == self->mControl.mMapBit) {
                self->mWayPoint = *goal;
                self->mWayPlace = place;
                FloatsToShorts(&self->mControl.mPosition.x, &from.x);
                FloatsToShorts(&self->mWayPoint.x, &to.x);
                ShortsSubtract(&to.x, &from.x, &between.x);
                ShortsToFloats(&between.x, &last.x);
                self->mActs.mWantedYaw = VecYaw(&last);
                return -1;
            }
            door = AmbushTableFind(self->mGoalMap, self->mControl.mMapBit);
            self->mControl.mMapBit = self->mGoalMap;
            fn_7F039A44();
            box = fn_7F033764(self->mControl.mMap, door);
            self->mControl.mPosition.x = box->x;
            self->mControl.mPosition.y = box->y;
            self->mControl.mPosition.z = box->z;
            self->mPlace = -1;
            self->mWayGoal = -1;
            return self->mControl.mRotation.y;
        }
        zone = PlaceZone(fn_7F1029CC(here, place, &self->mControl.mPosition));
        box = fn_7F033764(self->mControl.mMap, zone);
        if (self->mKeepsAway == 4000) {
            self->mWayPoint.x = box->x + 250.0f;
            self->mWayPoint.y = box->y;
            self->mWayPoint.z = box->z + 250.0f;
        } else {
            self->mWayPoint.x = box->x;
            self->mWayPoint.y = box->y;
            self->mWayPoint.z = box->z;
        }
        self->mWayPoint.x = box->x;        /* so the 250 are lost */
        self->mWayPoint.y = box->y;
        self->mWayPoint.z = box->z;
        self->mWayPlace = fn_7F0337D4(self->mControl.mMap, zone, zone);
    }
    VecSubtract(&self->mWayPoint, &self->mControl.mPosition, &way);
    way.y = 0.0f;
    return VecYaw(&way);
}

static s32 AmbusherStartles(Ambusher* self) {
    if (self->mThinkTime == 0) {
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

static s32 AmbusherCalls(Ambusher* self) {
    if (self->mThinkTime == 0) {
        fn_7F0EB8FC(&self->mActs, 0, 0x2000800C);
        SoundPlayAt(0x53, &self->mControl.mPosition, 1);
    }
    if (self->mThinkTime > 210) {
        fn_7F0EB8FC(&self->mActs, 0, 0x2000800A);
        return 1;
    }
    self->mThinkTime++;
    return 0;
}

/* 1: he is there. */
static s32 AmbusherGoes(Ambusher* self) {
    if (self->mThinkTime % 64 == 0) {
        self->mPlace = -1;
        self->mWayGoal = -1;
        AmbusherFindWay(self);
    }
    self->mActs.mWantedYaw = AmbusherFindWay(self);
    if (self->mActs.mWantedYaw < 0) {
        return 1;
    }
    self->mThinkTime++;
    return 0;
}

/* 1: his goal is nearer than that. Else turns to it. */
static s32 AmbusherIsNear(Ambusher* self, s32 range) {
    Vec4 way;
    s32 x, z;

    x = self->mGoal.x - self->mControl.mPosition.x;
    way.x = x;
    z = self->mGoal.z - self->mControl.mPosition.z;
    way.z = z;
    if (x > -range && x < range && z > -range && z < range) {
        return 1;
    }
    self->mActs.mWantedYaw = VecYaw(&way);
    self->mThinkTime++;
    return 0;
}

/* 1: he is there, -1: he must look for another way. */
static s32 AmbusherRunsUp(Ambusher* self) {
    AmbusherGoalSnake(self);
    if (self->mControl.mMapBit != self->mGoalMap) {
        return -1;
    }
    if (self->mThinkTime & 0x20) {
        self->mPlace = fn_7F1025F8(self->mControl.mMap, &self->mControl.mPosition, -1);
        if (fn_7F1027E8(self->mPlace, self->mGoalPlace) > 1) {
            return -1;
        }
    }
    return AmbusherIsNear(self, 1500);
}

static s32 AmbusherThinkShoot(Ambusher* self) {
    s32 time;

    self->mActs.mOrders |= kWantAim;
    self->mActs.mWantedYaw = self->mSnakeYaw;
    time = self->mThinkTime;
    if (time == 0) {
        self->mThinkTime = RandomUnsigned(8);
    }
    if (time < 18 && time % 4 == 0) {
        self->mActs.mOrders |= kWantShoot;
    }
    if (time >= 12) {
        return 1;
    }
    self->mThinkTime++;
    return 0;
}

/* He shoots from the zone he is in to where one can come from. */
static s32 AmbusherThinkSpray(Ambusher* self) {
    self->mActs.mOrders |= kWantAimWide;
    if (self->mThinkTime == 0) {
        self->mActs.mOrders |= kWantSpray;
    }
    if (self->mThinkTime > 160) {
        return 1;
    }
    switch (self->mSetup.x4_[self->mSetup.mPatrol]) {
    case 0:
        self->mActs.mWantedYaw = 0x600;
        break;
    case 9:
        self->mActs.mWantedYaw = 0x800;
        break;
    case 3:
        self->mActs.mWantedYaw = 0xA00;
        break;
    case 23:
        self->mActs.mWantedYaw = 0xC00;
        break;
    case 2:
        self->mActs.mWantedYaw = 0xE00;
        break;
    case 32:
        self->mActs.mWantedYaw = 0;
        break;
    case 1:
        self->mActs.mWantedYaw = 0x200;
        break;
    case 6:
        self->mActs.mWantedYaw = 0x400;
        break;
    }
    self->mThinkTime++;
    return 0;
}

static s32 AmbusherThinkThrow(Ambusher* self) {
    Angles at;

    self->mActs.mOrders |= kWantAim;
    if (self->mThinkTime == 60) {
        self->mActs.mOrders |= kWantThrow;
        self->x1bac_ = sThrowAt[self->mSetup.mNumber];
    } else if (self->mBody.mMotion->mLayers->mFlags & 4) {
        return 1;
    }
    FloatsToShorts(&self->mControl.mPosition.x, &at.x);
    self->mThinkTime++;
    return 0;
}

static s32 AmbusherThinkKick(Ambusher* self) {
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

static s32 AmbusherThinkBurst(Ambusher* self) {
    s32 time = self->mThinkTime;

    self->mActs.mOrders |= kWantAim;
    self->mActs.mWantedYaw = self->mSnakeYaw;
    if (time < 20) {
        if (!(time & 1)) {
            self->mActs.mOrders |= kWantShoot;
        }
    } else if (time >= 40) {
        return 1;
    }
    self->mThinkTime++;
    return 0;
}

/* He aims for a while. Returns the next step, 0: none yet. */
static s32 AmbusherThinkAim(Ambusher* self) {
    self->mActs.mOrders |= kWantAim;
    self->mActs.mWantedYaw = self->mSnakeYaw;
    if (self->mThinkTime == 32) {
        self->mThinkTime += RandomUnsigned(28);
    }
    if (self->mThinkTime > 64) {
        switch (sAttacks[self->mSetup.mNumber][gAmbushState]) {
        case 0:
            if (self->mSnakeDistance < kClose && !(gSnakeStatus & 0x10) && !(gSnakeStatus & 0x20) && !(gSnakeStatus & 0x4000)) {
                return kStepKicks;
            }
            return kStepShoots;
        case 2:
            return kStepSprays;
        case 3:
            return kStepNone12;
        case 4:
            return kStepNone13;
        case 1:
            return kStepDecides;
        }
    }
    self->mThinkTime++;
    return 0;
}

static s32 AmbusherDecides(Ambusher* self) {
    self->mActs.mOrders |= kWantAim;
    self->mActs.mWantedYaw = self->mSnakeYaw;
    self->mSetup.x4_[self->mSetup.mPatrol] = sPosts[self->mSetup.mNumber][gAmbushState];
    return kStepAims;
}

static void AmbusherHit1(Ambusher* self) {
    GuardActs* acts = &self->mActs;

    if (acts->xf44_) {
        if (acts->mLife <= 0) {
            self->mThinkNow = kNowDies;
            self->mThinkStep = kStepFalls;
        } else if ((acts->xf0c_ & 0xC) == 0xC) {
            self->mThinkNow = kNowLies;
            self->mThinkStep = kStepRecovers;
        } else {
            self->mWork.xec_ |= 0x20;
            self->mThinkStep = kStepRecovers;
        }
        self->mThinkTime = 0;
    } else {
        if (self->mThinkTime == 0) {
            fn_7F0EB8FC(acts, 0, 0x40000000);
        }
        self->mThinkTime++;
    }
}

static void AmbusherHit2(Ambusher* self) {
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

static void AmbusherHit3(Ambusher* self) {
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

static void AmbusherHit4(Ambusher* self) {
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

static void AmbusherHit5(Ambusher* self) {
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

static void AmbusherFalls(Ambusher* self) {
    if (self->mThinkTime == 0) {
        fn_7F0DFD98(self, 0);
        gAmbush.mSlots[self->mSetup.mNumber].mState = kSlotOut;
        self->mThinkTime++;
    }
}

static void AmbusherIsDead(Ambusher* self) {
    if (self->mThinkTime == 0) {
        self->mWork.xec_ |= 0x80000000;
    }
    self->mThinkTime++;
}

static void AmbusherLies(Ambusher* self) {
    if (self->mActs.xf44_) {
        self->mThinkNow = kNowDies;
        self->mThinkStep = kStepFalls;
        self->mThinkTime = -1;
    }
    self->mThinkTime++;
}

static void AmbusherHit6(Ambusher* self) {
    if (self->mActs.xf44_) {
        self->mThinkNow = kNowDies;
        self->mThinkStep = kStepFalls;
    }
    self->mThinkTime++;
}

static void AmbusherCounts(Ambusher* self) {
    self->mThinkTime++;
}

static void AmbusherTakeOrders(Ambusher* self) {
    self->mSetup.x4_[self->mSetup.mPatrol] = sPosts[self->mSetup.mNumber][gAmbushState];
    AmbusherSetOut(self);
}

static void AmbusherNowBegins(Ambusher* self) {
    switch (self->mThinkStep) {
    case kStepBegins:
        AmbusherTakeOrders(self);
        break;
    }
}

static void AmbusherNowStartles(Ambusher* self) {
    switch (self->mThinkStep) {
    case kStepStartles:
        if (AmbusherStartles(self)) {
            AmbusherSetOut(self);
            if (gAmbush.mReturn == 0) {
                self->x1b10_ = kSaysAlarm;
            } else {
                self->x1b10_ = kSaysReturn;
            }
            self->mAlarm = kAlarmFull;
        }
        break;
    case kStepCalls:
        if (AmbusherCalls(self)) {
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
        if (AmbusherCalls(self)) {
            AmbusherSetOut(self);
            self->x1b10_ = kSaysAlarm;
            self->mAlarm = kAlarmFull;
        }
        break;
    case kStepFindsSpot:
        if (AmbusherCalls(self)) {
            self->mThink = 0;
            self->mThinkNow = kNowTakesPost;
            self->mThinkStep = kStepTakesPost;
            self->x1b04_ = 1;
            self->mThinkTime = 0;
            self->x1b10_ = kSaysAlarm;
            self->mAlarm = kAlarmFull;
        }
        break;
    }
}

static void AmbusherNowFights(Ambusher* self) {
    s32 next;

    switch (self->mThinkStep) {
    case kStepShoots:
        if (AmbusherThinkShoot(self)) {
            self->mThinkStep = kStepDecides;
            self->mThinkTime = 0;
        }
        break;
    case kStepSprays:
        if (AmbusherThinkSpray(self)) {
            self->mThinkStep = kStepDecides;
            self->mThinkTime = 0;
        }
        break;
    case kStepThrows:
        if (AmbusherThinkThrow(self)) {
            AmbusherBegin(self);
            self->mThinkTime = 0;
        }
        break;
    case kStepKicks:
        if (AmbusherThinkKick(self)) {
            self->mThinkStep = kStepDecides;
            self->mThinkTime = 0;
        }
        break;
    case kStepShootsOften:
        if (AmbusherThinkBurst(self)) {
            self->mThinkStep = kStepDecides;
            self->mThinkTime = 0;
        }
        break;
    case kStepAims:
        next = AmbusherThinkAim(self);
        if (next) {
            self->mThinkStep = next;
            self->mThinkTime = 0;
        }
        break;
    case kStepDecides:
        next = AmbusherDecides(self);
        if (next) {
            self->mThinkStep = next;
            self->mThinkTime = 0;
        }
        if (!fn_7F10377C(self->mControl.mMap, &self->mControl.mPosition, self->mSetup.x4_[self->mSetup.mPatrol])) {
            AmbusherSetOut(self);
        }
        break;
    }
    if (self->x1b5a_ == 2) {
        AmbushTellPlace();
        self->mAlarm = kAlarmFull;
    }
}

static void AmbusherNowFollows(Ambusher* self) {
    s32 result;

    switch (self->mThinkStep) {
    case kStepFindsWay:
        AmbusherGoalSnake(self);
        if (AmbusherGoes(self)) {
            self->mThinkStep = kStepRunsUp;
            self->mThinkTime = 0;
        }
        break;
    case kStepRunsUp:
        result = AmbusherRunsUp(self);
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
    if (self->mSnakeDistance < kClose && gState->x126_ == 0) {
        self->mActs.mOrders |= kWantAim;
        self->mActs.mWantedYaw = self->mSnakeYaw;
        self->mThinkNow = kNowFights;
        self->mThinkStep = kStepKicks;
        self->mThinkTime = 0;
    }
    if (self->x1b5a_ == 2) {
        self->mAlarm = kAlarmFull;
    }
    AmbushTellPlace();
}

static void AmbusherNowTakesPost(Ambusher* self) {
    switch (self->mThinkStep) {
    case kStepTakesPost:
        if (AmbusherGoes(self)) {
            self->mThinkNow = kNowFights;
            self->mThinkStep = kStepDecides;
            self->mThinkTime = 0;
        }
        break;
    }
    if (self->mSnakeDistance < kClose && gState->x126_ == 0) {
        self->x1b04_ = 1;
        self->x1b10_ = kSaysAlarm;
        self->mThinkNow = kNowFights;
        self->mThinkStep = kStepKicks;
        self->mThinkTime = 0;
        GuardSetFunc(&self->mActs, AmbusherWalk);
    }
}

static void AmbusherReacts1(Ambusher* self) {
    switch (self->mThinkStep) {
    case kStepIsHit:
        AmbusherHit1(self);
        break;
    case kStepRecovers:
        AmbusherCounts(self);
        break;
    }
}

static void AmbusherReacts2(Ambusher* self) {
    switch (self->mThinkStep) {
    case kStepIsHit:
        AmbusherHit2(self);
        break;
    case kStepRecovers:
        AmbusherCounts(self);
        break;
    }
}

static void AmbusherReacts3(Ambusher* self) {
    switch (self->mThinkStep) {
    case kStepIsHit:
        AmbusherHit3(self);
        break;
    case kStepRecovers:
        AmbusherCounts(self);
        break;
    }
}

static void AmbusherReacts4(Ambusher* self) {
    switch (self->mThinkStep) {
    case kStepIsHit:
        AmbusherHit4(self);
        break;
    case kStepRecovers:
        AmbusherCounts(self);
        break;
    }
}

static void AmbusherReacts5(Ambusher* self) {
    switch (self->mThinkStep) {
    case kStepIsHit:
        AmbusherHit5(self);
        break;
    case kStepRecovers:
        AmbusherCounts(self);
        break;
    }
}

static void AmbusherNowDies(Ambusher* self) {
    switch (self->mThinkStep) {
    case kStepFalls:
        AmbusherFalls(self);
        break;
    case kStepRecovers:
        AmbusherIsDead(self);
        break;
    }
}

static void AmbusherNowLies(Ambusher* self) {
    switch (self->mThinkStep) {
    case kStepRecovers:
        AmbusherLies(self);
        break;
    }
}

static void AmbusherReacts6(Ambusher* self) {
    switch (self->mThinkStep) {
    case kStepIsHit:
        AmbusherHit6(self);
        break;
    }
}

static void AmbusherWants(Ambusher* self) {
    AmbusherFindSpot(self);
    switch (self->mThinkNow) {
    case kNowBegins:
        AmbusherNowBegins(self);
        break;
    case kNowFollows:
        AmbusherNowFollows(self);
        break;
    case kNowFights:
        AmbusherNowFights(self);
        break;
    case kNowTakesPost:
        AmbusherNowTakesPost(self);
        break;
    case kNowStartles:
        AmbusherNowStartles(self);
        break;
    }
}

static void AmbusherReacts(Ambusher* self) {
    switch (self->mThinkNow) {
    case kNowIsHit1:
        AmbusherReacts1(self);
        break;
    case kNowIsHit2:
        AmbusherReacts2(self);
        break;
    case kNowIsHit3:
        AmbusherReacts3(self);
        break;
    case kNowIsHit4:
        AmbusherReacts4(self);
        break;
    case kNowIsHit5:
        AmbusherReacts5(self);
        break;
    case kNowDies:
        AmbusherNowDies(self);
        break;
    case kNowLies:
        AmbusherNowLies(self);
        break;
    case kNowIsHit6:
        AmbusherReacts6(self);
        break;
    }
}

/* He was hit: from now on he only reacts, by what the hit did to him. */
static void AmbusherBeginReacting(GuardWork* work) {
    GuardActs* acts = work->mActs;
    Ambusher* self = acts->mActor;

    acts->mObey = AmbusherNothingNew;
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

static void AmbusherEndReacting(Ambusher* self) {
    GuardActs* acts = self->mWork.mActs;

    acts->mObey = AmbusherIsReady;
    acts->xfc8_ = -1;
    acts->mOrders = 0;
    acts->mWantedYaw = -1;
    self->mThink = 0;
    self->mThinkNow = kNowFollows;
    self->mThinkStep = kStepFindsWay;
    self->mThinkTime = 0;
    acts->xf46_ = 9;
}

static void AmbusherCheckHit(Ambusher* self) {
    if (fn_7F0E9788(&self->mWork)) {
        AmbusherBeginReacting(&self->mWork);
    }
}

static void AmbusherCheckRecovered(Ambusher* self) {
    GuardWork* work = &self->mWork;

    if (self->mWork.xec_ & 0x20) {
        work->mGunFlags &= ~4;
        AmbusherEndReacting(self);
        if (fn_7F0E9788(work)) {
            AmbusherBeginReacting(work);
        }
    }
}

void AmbusherThink(Ambusher* self) {
    self->mActs.mWantedYaw = -1;
    self->mActs.mOrders = 0;
    self->x1af4_ = self->x1af4_ <= 0 ? 0 : self->x1af4_ - 1;
    self->mAlarm = kAlarmFull;
    switch (self->mThink) {
    case 0:
        AmbusherWants(self);
        AmbusherCheckHit(self);
        break;
    case 1:
        AmbusherReacts(self);
        AmbusherCheckRecovered(self);
        break;
    }
}
