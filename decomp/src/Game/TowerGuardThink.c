#include "Engine/GameState.h"
#include "Engine/Vector.h"
#include "Game/Effects.h"
#include "Game/Ground.h"
#include "Game/PlaceWatch.h"
#include "Game/Status.h"
#include "Game/Tower.h"

/* What a guard of the tower wants, by the state of the chase; see Game/AmbusherThink.c, whose copy this is. TowerGuardActs.c obeys. Only
 * what the code shows is known; the names of the states and orders are guesses. */

enum {                              /* TowerGuard.mThinkNow */
    kNowBegins = 0,
    kNowFollows = 1,                /* goes to where Snake was seen */
    kNowFights = 2,
    kNowTakesPost = 3,              /* goes to the zone he is to fight in */
    kNowStartles = 4,
    kNowHides = 5,                  /* isn't there */
    kNowIsHit1 = 6,                 /* these are begun by TowerGuardBeginReacting */
    kNowIsHit2 = 7,
    kNowIsHit3 = 8,
    kNowIsHit4 = 9,
    kNowIsHit5 = 10,
    kNowIsHit6 = 11,
    kNowDies = 12,
    kNowLies = 13
};

enum {                              /* TowerGuard.mThinkStep */
    kStepBegins = 0,
    kStepComesOut = 1,
    kStepStartles = 2,
    kStepCalls = 3,
    kStepCallsLast = 4,
    kStepFindsWay = 5,
    kStepRunsUp = 6,
    kStepShoots = 7,
    kStepSprays = 8,
    kStepThrows = 10,
    kStepKicks = 11,
    kStepShootsOften = 12,
    kStepStepsBack = 13,
    kStepWaitsNear = 14,
    kStepDecides = 15,
    kStepAims = 16,
    kStepTakesPost = 17,
    kStepRecovers = 18,             /* or, with kNowHides: he waits */
    kStepHides = 19,
    kStepIsHit = 20,
    kStepFalls = 21
};

enum {                              /* GuardActs.mOrders, as in TowerGuardActs.c */
    kWantCall = 0x20,
    kWantAim = 0x10000,
    kWantAimWide = 0x20000,
    kWantShoot = 0x40000,
    kWantSpray = 0x80000,
    kWantThrow = 0x100000,
    kWantKick = 0x200000
};

enum { kNoPost = 0xFF, kClose = 800, kNear = 1300, kFar = 8000, kAlarmFull = 255, kSaysAlarm = 0xF0, kSaysReturn = 0xF6 };

/* What a guard does in one state of the chase */
typedef struct TowerPost {
    s16 mAttack;                    /* 0x0  see TowerGuardThinkAim */
    s16 mEntry;                     /* 0x2  0: he hides, 1: comes out at mPlace, 2: near Snake */
    s16 mWaits;                     /* 0x4  1: he doesn't come out at the start */
    s16 mPlace;                     /* 0x6  map << 8 | zone, kNoPost: none, he follows Snake */
} TowerPost;

#define PLACE(map, zone) ((map) << 8 | (zone))

/* By the guard's number: where he throws, */
static Vec4 sThrowAt[3] = {{5750.0f, 0.0f, -1000.0f, 0.0f}, {6250.0f, 0.0f, 500.0f, 0.0f}, {5750.0f, 0.0f, 2000.0f, 0.0f}};

static s32 sLastZone = 87;

/* and with gTowerState: what he does. */
static TowerPost sPosts[32][4] = {
    {{1, 0, 1, kNoPost}, {1, 0, 1, kNoPost}, {1, 0, 1, kNoPost}, {1, 0, 1, kNoPost}},
    {{0, 2, 0, kNoPost}, {0, 2, 0, kNoPost}, {1, 0, 1, kNoPost}, {1, 0, 1, kNoPost}},
    {{0, 2, 0, kNoPost}, {0, 2, 0, kNoPost}, {3, 1, 1, PLACE(6, 11)}, {1, 0, 1, kNoPost}},
    {{0, 2, 0, kNoPost}, {0, 2, 0, kNoPost}, {1, 0, 1, kNoPost}, {1, 0, 1, kNoPost}},
    {{0, 2, 0, kNoPost}, {0, 2, 0, kNoPost}, {3, 1, 1, PLACE(1, 11)}, {3, 1, 1, PLACE(1, 5)}},
    {{0, 2, 0, kNoPost}, {0, 2, 0, kNoPost}, {3, 1, 1, PLACE(8, 3)}, {3, 1, 1, PLACE(8, 10)}},
    {{0, 2, 0, kNoPost}, {0, 2, 0, kNoPost}, {1, 0, 1, kNoPost}, {3, 1, 1, PLACE(10, 3)}},
    {{0, 2, 0, kNoPost}, {0, 2, 0, kNoPost}, {3, 1, 1, PLACE(12, 0)}, {3, 1, 1, PLACE(12, 2)}},
    {{0, 2, 0, kNoPost}, {0, 2, 0, kNoPost}, {1, 0, 1, kNoPost}, {1, 0, 1, kNoPost}},
    {{0, 2, 0, kNoPost}, {0, 2, 0, kNoPost}, {1, 0, 1, kNoPost}, {3, 0, 1, kNoPost}},
    {{0, 2, 1, kNoPost}, {0, 2, 1, kNoPost}, {0, 2, 1, kNoPost}, {0, 2, 1, kNoPost}},
};

/* From Snake's map to that where they come out: the first two guards, the others. */
static s8 sEntryMaps[16][2] = {
    {-1, 3}, {5, 9}, {0, 5}, {0, 6}, {14, -1}, {2, 7}, {3, 1}, {5, 9},
    {6, 10}, {7, 11}, {8, 12}, {9, 13}, {10, 14}, {11, 15}, {12, 4}, {13, 4},
};

static void TowerGuardGoalSnake(TowerGuard* self) {
    self->mGoalPlace = gTowerSeenPlace;
    self->mGoal = gTowerSeenAt;
    self->mGoalMap = gTowerSeenMap;
}

static void TowerGuardGoalPost(TowerGuard* self) {
    s32 map = (self->mPost & 0xFF00) >> 8;
    s32 zone = self->mPost & 0xFF;
    s32 place;
    MapZone* box = fn_7F033764(self->mControl.mMap, zone);

    place = zone | map << 16;
    place |= zone << 8;
    self->mGoalPlace = place;
    self->mGoal.x = box->x;
    self->mGoal.y = box->y;
    self->mGoal.z = box->z;
    self->mGoalMap = self->mStartMap;
}

/* Sets out for his post, or for Snake if he has none. */
static void TowerGuardSetOut(TowerGuard* self) {
    if (self->mPost == kNoPost) {
        self->mThink = 0;
        self->mThinkNow = kNowFollows;
        self->mThinkStep = kStepFindsWay;
    } else {
        self->mThink = 0;
        self->mThinkNow = kNowTakesPost;
        self->mThinkStep = kStepTakesPost;
        TowerGuardGoalPost(self);
    }
    self->mThinkTime = 0;
    self->x1c38_ = 1;
}

static void TowerGuardBegin(TowerGuard* self) {
    self->mThink = 0;
    self->mThinkNow = kNowBegins;
    self->mThinkStep = kStepBegins;
    self->mThinkTime = 0;
    self->x1c38_ = 1;
}

static void TowerGuardNothing(TowerGuard* self) {
}

/* The zone next to Snake's where he comes out, on map 0: the first two behind him, the others before him (a guess). */
static s32 TowerGuardEntryBelow(TowerGuard* self, s32* map) {
    s32 zone;
    s32 to;

    zone = PlaceZone(lbl_80580B20);
    to = zone;
    if (PlaceMap(lbl_80580B20) != 0) {
        zone = 81;
    }
    if (self->mNumber < 2 || self->mState == kTowerTop) {
        if (zone >= 30 && zone <= 31 || zone >= 37 && zone <= 81) {
            to = 17;
        }
        if (zone <= 14) {
            if (zone >= 0 && zone <= 2) {
                to = 15;
            } else if (zone >= 3 && zone <= 5) {
                to = 16;
            } else if (zone == 6) {
                to = 17;
            } else if (zone == 7) {
                to = 35;
            } else if (zone >= 8 && zone <= 14) {
                to = 36;
            }
        } else if (zone == 15 || zone == 36 || zone >= 20 && zone <= 25) {
            to = 0;
        } else if (zone == 16) {
            to = 1;
        } else if (zone == 17) {
            to = 2;
        } else if (zone >= 18 && zone <= 19 || zone == 35) {
            to = 3;
        } else if (zone == 26) {
            to = 14;
        } else if (zone >= 32 && zone <= 34) {
            to = 15;
        } else if (zone == 27) {
            to = 16;
        } else if (zone >= 28 && zone <= 29) {
            to = 17;
        } else if (zone == 30) {
            to = 35;
        }
    } else {
        to += 8;
        if (to > sLastZone) {
            to -= 12;
        }
    }
    return to;
}

static s32 TowerGuardEntryAbove(TowerGuard* self, s32* map) {
    Ground* ground;
    Maps* maps = fn_7F039A44();
    s32 zone = lbl_80580B20 & 0xFF;
    s32 isLast = 0;

    *map = (lbl_80580B20 & 0xFF0000) >> 16;
    if ((u32)zone == maps->mWays->mGrounds[*map].mZoneCount - 1) {
        isLast = 1;
    }
    if (self->mNumber < 2) {
        *map = sEntryMaps[*map][0];
    } else {
        *map = sEntryMaps[*map][1];
    }
    ground = &maps->mWays->mGrounds[*map];
    if (isLast) {
        zone = ground->mZoneCount - 1;
    }
    if ((u32)zone >= ground->mZoneCount) {
        zone = ground->mZoneCount - 1;
    }
    if (zone == 81 && *map == 0) {
        zone = 36;
    }
    return zone;
}

/* how: 1: near Snake, 2: at his post */
static void TowerGuardAppear(TowerGuard* self, s32 how) {
    Control* control = &self->mControl;
    s32 zone = 0;
    s32 map = 0;
    MapZone* box;

    if (how == 1) {
        switch (lbl_80555F7C) {
        case 0:
            zone = TowerGuardEntryBelow(self, &map);
            break;
        case 1:
            zone = TowerGuardEntryAbove(self, &map);
            break;
        case 2:
            zone = TowerGuardEntryAbove(self, &map);
            break;
        }
    } else if (how == 2) {
        s32 place = sPosts[self->mState][self->mNumber].mPlace;

        map = (place & 0xFF00) >> 8;
        zone = place & 0xFF;
    }
    ControlSetGround(control, MapBit(map));
    box = ZoneAt(map, zone);
    control->mPosition.x = box->x;
    control->mPosition.y = 1000.0f + box->y;
    control->mPosition.z = box->z;
    self->mPlace = -1;
    self->mWayGoal = -1;
    control->x38_[0] = 750.0f;
    control->mHeight = 1049.0f;
    control->mFlags |= 0x80;
    if (sPosts[self->mState][self->mNumber].mAttack == 3) {
        self->mSpeed = 0x10E3;
    } else {
        self->mSpeed = 0x1000;
    }
    fn_7F0E986C(&self->mWork);
}

static void TowerGuardShow(TowerGuard* self, s32 how) {
    self->mIsShown = 1;
    fn_7F024060(&self->mControl, 3);
    TowerGuardNothing(self);
    TowerGuardAppear(self, how);
}

static void TowerGuardHide(TowerGuard* self) {
    Control* control = &self->mControl;

    self->mIsShown = 0;
    fn_7F024060(control, 0);
    control->mPosition.x = 30000.0f;
    control->mPosition.y = 30000.0f;
    control->mPosition.z = 30000.0f;
    self->mDoing.x4_ = 0;
}

/* The direction of the next zone on the way to his goal; -1: he is in the goal's, or next to it. */
static s32 TowerGuardFindWay(TowerGuard* self) {
    Vec4 last;
    Vec4 way;
    Angles between;
    Angles from;
    Angles to;
    s32 here;
    s32 place;
    MapZone* box;
    s32 next;
    s32 distance;

    fn_7F039A44();
    place = self->mGoalPlace;
    here = fn_7F1025F8(self->mControl.mMap, &self->mControl.mPosition, self->mPlace);
    self->mPlace = here;
    distance = fn_7F1027E8(here, self->mWayPlace);
    if (place != self->mWayGoal || distance <= 0) {
        self->mWayGoal = place;
        if (fn_7F1027E8(here, place) <= 1) {
            self->mWayPoint = self->mGoal;
            self->mWayPlace = place;
            FloatsToShorts(&self->mControl.mPosition.x, &from.x);
            FloatsToShorts(&self->mWayPoint.x, &to.x);
            ShortsSubtract(&to.x, &from.x, &between.x);
            ShortsToFloats(&between.x, &last.x);
            self->mActs.mWantedYaw = VecYaw(&last);
            return -1;
        }
        next = fn_7F1029CC(here, place, &self->mControl.mPosition);
        here = PlaceZone(next);
        box = ZoneAt(PlaceMap(next), here);
        if (self->mKeepsAway == 5000) {
            self->mWayPoint.x = 250.0f + box->x;
            self->mWayPoint.y = box->y;
            self->mWayPoint.z = 250.0f + box->z;
        } else {
            self->mWayPoint.x = box->x;
            self->mWayPoint.y = box->y;
            self->mWayPoint.z = box->z;
        }
        self->mWayPoint.x = box->x;        /* so the 250 are lost */
        self->mWayPoint.y = box->y;
        self->mWayPoint.z = box->z;
        self->mWayPlace = next;
    }
    VecSubtract(&self->mWayPoint, &self->mControl.mPosition, &way);
    way.y = 0.0f;
    return VecYaw(&way);
}

static s32 TowerGuardStartles(TowerGuard* self) {
    if (self->mThinkTime < 20) {
        self->mActs.mOrders |= kWantCall;
    } else {
        return 1;
    }
    self->mThinkTime++;
    return 0;
}

static s32 TowerGuardCalls(TowerGuard* self) {
    if (self->mThinkTime > 20) {
        return 1;
    }
    self->mThinkTime++;
    return 0;
}

/* 1: he is there. */
static s32 TowerGuardGoes(TowerGuard* self) {
    self->mActs.mWantedYaw = TowerGuardFindWay(self);
    if (self->mActs.mWantedYaw < 0) {
        return 1;
    }
    if (self->mPlace == self->mPlaceBefore) {
        self->mThinkTime++;
        if (self->mThinkTime > 300) {
            self->mPlace = -1;
            self->mWayGoal = -1;
            TowerGuardFindWay(self);
            self->mThinkTime = 0;
        }
    } else {
        self->mThinkTime = 1;
    }
    self->mPlaceBefore = self->mPlace;
    return 0;
}

/* 1: his goal is nearer than that. Else turns to it. */
static s32 TowerGuardIsNear(TowerGuard* self, s32 range) {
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
static s32 TowerGuardRunsUp(TowerGuard* self) {
    TowerGuardGoalSnake(self);
    if (self->mControl.mMapBit != self->mGoalMap) {
        return -1;
    }
    if (self->mThinkTime & 0x10) {
        self->mPlace = fn_7F1025F8(self->mControl.mMap, &self->mControl.mPosition, -1);
        if (fn_7F1027E8(self->mPlace, self->mGoalPlace) > 1) {
            return -1;
        }
    }
    return TowerGuardIsNear(self, 500);
}

static s32 TowerGuardThinkShoot(TowerGuard* self) {
    s32 time;

    time = self->mThinkTime;
    self->mActs.mOrders |= kWantAim;
    self->mActs.mWantedYaw = 0;
    if (time == 0) {
        self->mThinkTime = RandomUnsigned(4) + 4;
    }
    if (time < 9 && time % 2 == 0) {
        self->mActs.mOrders |= kWantShoot;
    }
    if (time >= 12) {
        return 1;
    }
    self->mThinkTime++;
    return 0;
}

/* He shoots from the zone he is in to where one can come from. The zones are still those of Game/AmbusherThink.c. */
static s32 TowerGuardThinkSpray(TowerGuard* self) {
    self->mActs.mOrders |= kWantAimWide;
    if (self->mThinkTime == 0) {
        self->mActs.mOrders |= kWantSpray;
    }
    if (self->mThinkTime > 80) {
        return 1;
    }
    switch (self->mPost) {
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

static s32 TowerGuardThinkThrow(TowerGuard* self) {
    self->mActs.mOrders |= kWantAim;
    if (self->mThinkTime == 60) {
        self->mActs.mOrders |= kWantThrow;
        self->x1d20_ = sThrowAt[self->mNumber];
    } else if (self->mBody.mMotion->mLayers->mFlags & 4) {
        return 1;
    }
    self->mActs.mWantedYaw = YawTo(&self->mControl.mPosition, &sThrowAt[self->mNumber]);
    self->mThinkTime++;
    return 0;
}

static s32 TowerGuardThinkKick(TowerGuard* self) {
    self->mActs.mOrders |= kWantAim;
    if (self->mThinkTime == 0) {
        self->mActs.mOrders |= kWantKick;
    } else if (self->mBody.mMotion->mLayers->mFlags & 4) {
        return 1;
    }
    self->mActs.mWantedYaw = self->mSnakeYaw;
    self->mThinkTime++;
    return 0;
}

static s32 TowerGuardThinkBurst(TowerGuard* self) {
    s32 time = self->mThinkTime;

    self->mActs.mWantedYaw = self->mSnakeYaw;
    self->mActs.mOrders |= kWantAim;
    if (time < 10) {
        if (!(time & 2)) {
            self->mActs.mOrders |= kWantShoot;
        }
    } else if (time >= 20) {
        return 1;
    }
    self->mThinkTime++;
    return 0;
}

static s32 TowerGuardStepsBack(TowerGuard* self) {
    self->mActs.mOrders |= kWantAim;
    self->mActs.mWantedYaw = self->mSnakeYaw;
    if (self->mSnakeDistance < kNear) {
        self->mThinkStep = kStepKicks;
        self->mThinkTime = 0;
        return 0;
    }
    return 1;
}

static s32 TowerGuardWaitsNear(TowerGuard* self) {
    if (self->mSnakeDistance < kClose) {
        self->mActs.mOrders |= kWantAim;
        return 1;
    }
    self->mActs.mWantedYaw = self->mSnakeYaw;
    self->mThinkTime++;
    return 0;
}

/* He aims for a while. Returns the next step, 0: none yet. */
static s32 TowerGuardThinkAim(TowerGuard* self) {
    self->mActs.mOrders |= kWantAim;
    self->mActs.mWantedYaw = self->mSnakeYaw;
    if (self->mThinkTime == 16) {
        self->mThinkTime += RandomUnsigned(14);
    }
    if (self->mThinkTime > 32) {
        switch (sPosts[self->mState][self->mNumber].mAttack) {
        case 0:
            if (self->mSnakeDistance < kFar) {
                if (self->mSnakeDistance < kClose && (gSnakeStatus & 0x80000000000LL)) {
                    return kStepKicks;
                }
                return kStepShoots;
            }
            return kStepDecides;
        case 2:
            return kStepSprays;
        case 4:
            return kStepWaitsNear;
        case 3:
            if (self->mSnakeDistance >= kNear && self->mSnakeDistance < kFar) {
                return kStepShootsOften;
            }
            if (self->mSnakeDistance < kNear) {
                return kStepStepsBack;
            }
            break;
        case 1:
            return kStepDecides;
        }
    }
    self->mThinkTime++;
    return 0;
}

static s32 TowerGuardDecides(TowerGuard* self) {
    self->mActs.mOrders |= kWantAim;
    self->mActs.mWantedYaw = self->mSnakeYaw;
    self->mPost = sPosts[self->mState][self->mNumber].mPlace;
    self->mSpeed = 0x1000;
    if (self->mPost != kNoPost) {
        self->mSpeed = 0x10C8;
    }
    return kStepAims;
}

static void TowerGuardTakeOrders(TowerGuard* self) {
    self->mPost = sPosts[self->mState][self->mNumber].mPlace;
    if (sPosts[0][self->mNumber].mEntry == 0) {        /* always the first state's */
        TowerGuardHide(self);
        self->mThinkNow = kNowHides;
        self->mThinkStep = kStepRecovers;
        self->mThinkTime = 0;
    } else {
        TowerGuardSetOut(self);
    }
}

static void TowerGuardComesOut(TowerGuard* self) {
    if (sPosts[self->mState][self->mNumber].mWaits == 0) {
        if (self->mState != gTowerState) {
            self->mState = gTowerState;
        }
        TowerGuardShow(self, 1);
        TowerGuardSetOut(self);
        if (self->mActs.mScars != NULL) {
            fn_7F2D8754(self->mActs.mScars, 0.0f);
        }
    } else if (self->mState == kTowerTop && lbl_80555F7C == 0) {
        TowerGuardShow(self, 1);
        TowerGuardSetOut(self);
    } else {
        self->mThinkNow = kNowHides;
        self->mThinkStep = kStepRecovers;
        self->mThinkTime = 0;
    }
}

static void TowerGuardNowBegins(TowerGuard* self) {
    switch (self->mThinkStep) {
    case kStepBegins:
        TowerGuardTakeOrders(self);
        break;
    case kStepComesOut:
        TowerGuardComesOut(self);
        break;
    }
}

static void TowerGuardNowStartles(TowerGuard* self) {
    switch (self->mThinkStep) {
    case kStepStartles:
        if (TowerGuardStartles(self)) {
            TowerGuardSetOut(self);
            if (gTower.mReturn == 0) {
                self->x1c44_ = kSaysAlarm;
            } else {
                self->x1c44_ = kSaysReturn;
            }
            self->mAlarm = kAlarmFull;
        }
        break;
    case kStepCalls:
        if (TowerGuardCalls(self)) {
            self->mThink = 0;
            self->mThinkNow = kNowTakesPost;
            self->mThinkStep = kStepTakesPost;
            self->x1c38_ = 1;
            self->mThinkTime = 0;
            self->x1c44_ = kSaysAlarm;
            self->mAlarm = kAlarmFull;
        }
        break;
    case kStepCallsLast:
        if (TowerGuardCalls(self)) {
            TowerGuardSetOut(self);
            self->x1c44_ = kSaysAlarm;
            self->mAlarm = kAlarmFull;
        }
        break;
    }
}

/* The chase goes on: he comes out at his next post, or hides. */
#define GO_ON_WITH_CHASE()                                          \
    if (self->mState != gTowerState) {                              \
        s32 entry = sPosts[gTowerState][self->mNumber].mEntry;      \
                                                                    \
        self->mState = gTowerState;                                 \
        if (entry != 0) {                                           \
            if (entry == 1) {                                       \
                TowerGuardAppear(self, 2);                          \
            }                                                       \
            self->mThinkNow = kNowFights;                           \
            self->mThinkStep = kStepDecides;                        \
            self->mThinkTime = 0;                                   \
        } else {                                                    \
            self->mThinkNow = kNowHides;                            \
            self->mThinkStep = kStepHides;                          \
            self->mThinkTime = 0;                                   \
        }                                                           \
    }

static void TowerGuardNowFights(TowerGuard* self) {
    s32 next;

    switch (self->mThinkStep) {
    case kStepShoots:
        if (TowerGuardThinkShoot(self)) {
            self->mThinkStep = kStepDecides;
            self->mThinkTime = 0;
        }
        break;
    case kStepSprays:
        if (TowerGuardThinkSpray(self)) {
            self->mThinkStep = kStepDecides;
            self->mThinkTime = 0;
        }
        break;
    case kStepThrows:
        if (TowerGuardThinkThrow(self)) {
            TowerGuardBegin(self);
            self->mThinkTime = 0;
        }
        break;
    case kStepKicks:
        if (TowerGuardThinkKick(self)) {
            self->mThinkStep = kStepDecides;
            self->mThinkTime = 0;
        }
        break;
    case kStepShootsOften:
        if (TowerGuardThinkBurst(self)) {
            self->mThinkStep = kStepDecides;
            self->mThinkTime = 0;
        }
        break;
    case kStepStepsBack:
        if (TowerGuardStepsBack(self)) {
            self->mThinkStep = kStepDecides;
            self->mThinkTime = 0;
        }
        break;
    case kStepWaitsNear:
        if (TowerGuardWaitsNear(self)) {
            self->mThinkStep = kStepKicks;
            self->mThinkTime = 0;
        }
        break;
    case kStepAims:
        next = TowerGuardThinkAim(self);
        if (next) {
            self->mThinkStep = next;
            self->mThinkTime = 0;
        }
        GO_ON_WITH_CHASE();
        break;
    case kStepDecides:
        next = TowerGuardDecides(self);
        if (next) {
            self->mThinkStep = next;
            self->mThinkTime = 0;
        }
        if (self->mPost == kNoPost) {
            if (self->mSnakeDistance > self->mKeepsAway + 100 || self->mSees != 2) {
                TowerGuardSetOut(self);
            }
        } else if (!fn_7F10377C(self->mControl.mMap, &self->mControl.mPosition, self->mPost & 0xFF)) {
            TowerGuardSetOut(self);
        }
        GO_ON_WITH_CHASE();
        break;
    }
    if (self->mSees == 2) {
        TowerTellPlace();
        self->mAlarm = kAlarmFull;
    }
}

static void TowerGuardNowFollows(TowerGuard* self) {
    s32 result;

    switch (self->mThinkStep) {
    case kStepFindsWay:
        TowerGuardGoalSnake(self);
        if (TowerGuardGoes(self)) {
            self->mThinkStep = kStepRunsUp;
            self->mThinkTime = 0;
        }
        break;
    case kStepRunsUp:
        result = TowerGuardRunsUp(self);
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
    if (self->mSnakeDistance < self->mKeepsAway) {
        self->mActs.mOrders |= kWantAim;
        self->mThinkNow = kNowFights;
        self->mThinkStep = kStepAims;
        self->mThinkTime = 33;
    }
    if (self->mSees == 2) {
        self->mAlarm = kAlarmFull;
    }
    TowerTellPlace();
}

static void TowerGuardNowTakesPost(TowerGuard* self) {
    switch (self->mThinkStep) {
    case kStepTakesPost:
        if (TowerGuardGoes(self)) {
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

static void TowerGuardNowHides(TowerGuard* self) {
    s32 entry;

    switch (self->mThinkStep) {
    case kStepRecovers:
        if (self->mState != gTowerState) {
            self->mState = gTowerState;
            entry = sPosts[gTowerState][self->mNumber].mEntry;
            if (entry != 0) {
                if (entry == 1) {
                    TowerGuardShow(self, 2);
                }
                if (entry == 2) {
                    TowerGuardShow(self, 1);
                }
                self->mThinkNow = kNowFights;
                self->mThinkStep = kStepDecides;
                self->mThinkTime = 0;
            } else {
                TowerGuardHide(self);
            }
        } else {
            TowerGuardHide(self);
        }
        break;
    case kStepHides:
        TowerGuardHide(self);
        self->mThinkStep = kStepRecovers;
        self->mThinkTime = 0;
        break;
    }
}

static void TowerGuardWants(TowerGuard* self) {
    switch (self->mThinkNow) {
    case kNowBegins:
        TowerGuardNowBegins(self);
        break;
    case kNowFollows:
        TowerGuardNowFollows(self);
        break;
    case kNowFights:
        TowerGuardNowFights(self);
        break;
    case kNowTakesPost:
        TowerGuardNowTakesPost(self);
        break;
    case kNowStartles:
        TowerGuardNowStartles(self);
        break;
    case kNowHides:
        TowerGuardNowHides(self);
        break;
    }
}

static void TowerGuardHit1(TowerGuard* self) {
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

static void TowerGuardHit2(TowerGuard* self) {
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

static void TowerGuardHit3(TowerGuard* self) {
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

static void TowerGuardHit4(TowerGuard* self) {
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

static void TowerGuardHit5(TowerGuard* self) {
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

static void TowerGuardFalls(TowerGuard* self) {
    if (self->mThinkTime == 0) {
        gTower.mSlots[self->mNumber].mState = kSlotOut;
        self->mThinkTime++;
    }
    if ((self->mActs.mFlags & 0x40000000) && gTower.mSlots[self->mNumber].mState == kSlotLives) {
        TowerGuardReturn(self, 1);
    }
}

static void TowerGuardIsDead(TowerGuard* self) {
    if (self->mThinkTime == 0) {
        self->mWork.xec_ |= 0x80000000;
    }
    self->mThinkTime++;
}

static void TowerGuardLies(TowerGuard* self) {
    if (self->mActs.xf44_) {
        self->mThinkNow = kNowDies;
        self->mThinkStep = kStepFalls;
        self->mThinkTime = -1;
    }
    self->mThinkTime++;
}

static void TowerGuardHit6(TowerGuard* self) {
    if (self->mActs.xf44_) {
        self->mThinkNow = kNowDies;
        self->mThinkStep = kStepFalls;
    }
    self->mThinkTime++;
}

static void TowerGuardCounts(TowerGuard* self) {
    self->mThinkTime++;
}

static void TowerGuardReacts1(TowerGuard* self) {
    switch (self->mThinkStep) {
    case kStepIsHit:
        TowerGuardHit1(self);
        break;
    case kStepRecovers:
        TowerGuardCounts(self);
        break;
    }
}

static void TowerGuardReacts2(TowerGuard* self) {
    switch (self->mThinkStep) {
    case kStepIsHit:
        TowerGuardHit2(self);
        break;
    case kStepRecovers:
        TowerGuardCounts(self);
        break;
    }
}

static void TowerGuardReacts3(TowerGuard* self) {
    switch (self->mThinkStep) {
    case kStepIsHit:
        TowerGuardHit3(self);
        break;
    case kStepRecovers:
        TowerGuardCounts(self);
        break;
    }
}

static void TowerGuardReacts4(TowerGuard* self) {
    switch (self->mThinkStep) {
    case kStepIsHit:
        TowerGuardHit4(self);
        break;
    case kStepRecovers:
        TowerGuardCounts(self);
        break;
    }
}

static void TowerGuardReacts5(TowerGuard* self) {
    switch (self->mThinkStep) {
    case kStepIsHit:
        TowerGuardHit5(self);
        break;
    case kStepRecovers:
        TowerGuardCounts(self);
        break;
    }
}

static void TowerGuardNowDies(TowerGuard* self) {
    switch (self->mThinkStep) {
    case kStepFalls:
        TowerGuardFalls(self);
        break;
    case kStepRecovers:
        TowerGuardIsDead(self);
        break;
    }
}

static void TowerGuardNowLies(TowerGuard* self) {
    switch (self->mThinkStep) {
    case kStepRecovers:
        TowerGuardLies(self);
        break;
    }
}

static void TowerGuardReacts6(TowerGuard* self) {
    switch (self->mThinkStep) {
    case kStepIsHit:
        TowerGuardHit6(self);
        break;
    }
}

static void TowerGuardReacts(TowerGuard* self) {
    switch (self->mThinkNow) {
    case kNowIsHit1:
        TowerGuardReacts1(self);
        break;
    case kNowIsHit2:
        TowerGuardReacts2(self);
        break;
    case kNowIsHit3:
        TowerGuardReacts3(self);
        break;
    case kNowIsHit4:
        TowerGuardReacts4(self);
        break;
    case kNowIsHit5:
        TowerGuardReacts5(self);
        break;
    case kNowDies:
        TowerGuardNowDies(self);
        break;
    case kNowLies:
        TowerGuardNowLies(self);
        break;
    case kNowIsHit6:
        TowerGuardReacts6(self);
        break;
    }
}

/* He was hit: from now on he only reacts, by what the hit did to him. */
static void TowerGuardBeginReacting(GuardWork* work) {
    GuardActs* acts = work->mActs;
    TowerGuard* self = acts->mActor;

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

static void TowerGuardCheckHit(TowerGuard* self) {
    if (fn_7F0E9788(&self->mWork)) {
        TowerGuardBeginReacting(&self->mWork);
    }
}

static void TowerGuardEndReacting(TowerGuard* self) {
    GuardActs* acts = self->mWork.mActs;

    acts->mObey = TowerGuardIsReady;
    acts->xfc8_ = -1;
    acts->mOrders = 0;
    acts->mWantedYaw = -1;
    if (self->mPost == kNoPost) {
        self->mThink = 0;
        self->mThinkNow = kNowFollows;
        self->mThinkStep = kStepFindsWay;
    } else {
        self->mThink = 0;
        self->mThinkNow = kNowTakesPost;
        self->mThinkStep = kStepTakesPost;
        TowerGuardGoalPost(self);
    }
    self->mThinkTime = 0;
    acts->xf46_ = 9;
}

static void TowerGuardCheckRecovered(TowerGuard* self) {
    GuardWork* work = &self->mWork;

    if (self->mWork.xec_ & 0x20) {
        work->mGunFlags &= ~4;
        TowerGuardEndReacting(self);
        if (fn_7F0E9788(work)) {
            TowerGuardBeginReacting(work);
        }
    }
}

void TowerGuardThink(TowerGuard* self) {
    self->mActs.mWantedYaw = -1;
    self->mActs.mOrders = 0;
    if (gTowerState > 0 && gTowerState < kTowerTop) {
        self->mAlarm = kAlarmFull;
    } else if (self->mThinkStep != kStepRecovers && gTowerState == kTowerTop) {
        self->mAlarm = kAlarmFull;
    }
    switch (self->mThink) {
    case 0:
        TowerGuardWants(self);
        TowerGuardCheckHit(self);
        break;
    case 1:
        TowerGuardReacts(self);
        TowerGuardCheckRecovered(self);
        break;
    }
    fn_7F0B9990(2, 8, 130, 0);
}
