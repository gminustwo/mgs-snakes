#include "Engine/GameState.h"
#include "Engine/Pad.h"
#include "Engine/System.h"
#include "Engine/Vector.h"
#include "Game/Effects.h"
#include "Game/GameTask.h"
#include "Game/Ground.h"
#include "Game/HudFlags.h"
#include "Game/Items.h"
#include "Game/Ninja.h"
#include "Game/Status.h"
#include "Game/StatusSet.h"
#include "Game/StreamPlayer.h"
#include "Game/TankCamera.h"
#include "Game/Walls.h"
#include "Sound/Voice.h"

/* The steps of the ninja's fight: what he does until NinjaPhases.c picks the next step. Most of them say in mAction what his body shall
 * do, count mStepTime and return 0 while they go on, 1 (or 2) when they are over. The first part of the file finds places to go to. */

/* Kinds of weapons in mHit and mLastHit, as in NinjaPhases.c. */
#define HIT_BLOWS 0x0000030310000000LL
#define HIT_HOLD 0x0000000400000000LL
#define HIT_OTHERS 0x203E0LL                /* not known */
#define HIT_BULLETS 0x000800000004801CLL

/* Snake lies, crouches or the like (a guess): bits of gSnakeStatus. */
#define SNAKE_LOW 0x4030

#define IS_QUIET() (fn_80051BB0(self->mVoice, 0, 0) == 0)
#define PLAY_GOES_ON() (gPlayStopWait == 0 && gState->mLife > 0)
#define MOTION_IS_OVER() (self->mBody.mMotion->mLayers->mFlags & 4)

#define SPEAK(sound) self->mVoice = fn_800501FC(sound, 100, &self->mControl.mPosition, 0, 0, 0, 11, 0, 0, 0x20)

#define SAY(text, sound)                                               \
    self->mStream = StreamPlayVoice(self->mTexts[text], 0, 0x10);      \
    SPEAK(sound)

/* A number by the game's difficulty: normal, hard or extreme, the easier ones. */
#define BY_DIFFICULTY(n, normal, hard, easy) \
    switch (gState->mDifficulty) {           \
    case 30:                                 \
        n = normal;                          \
        break;                               \
    case 40:                                 \
    case 50:                                 \
        n = hard;                            \
        break;                               \
    default:                                 \
        n = easy;                            \
        break;                               \
    }

static s32 sAmmoTalk;               /* 805618F0  0 to 2: what he says next about a used weapon */
static s32 lbl_805618F4;            /* counts, never read here */
s32 lbl_805618F8;

static s32 NinjaMakeNothing(s32 name, s32 map, Control* control, s32 kind) {
    return 0;
}

void NinjaSay(Ninja* self, s32 text) {
    if (IS_QUIET() && PLAY_GOES_ON()) {
        self->mStream = StreamPlayVoice(text, 0, 0x10);
    }
}

static void NinjaTakeThings(Ninja* self) {
    self->mSnakeItem = gState->mItem;
    gState->mItem = 0;
    self->mSnakeWeapon = gState->mWeapon;
    gState->mWeapon = 0;
}

void NinjaGiveThings(Ninja* self) {
    gState->mItem = self->mSnakeItem;
    gState->mWeapon = self->mSnakeWeapon;
}

void fn_7F0C2CDC(Ninja* self) {
    if (self->mAmmo != -1) {
        if (IS_QUIET() && self->mAmmo != AmmoCount(21)) {
            if (!(gGameStatus & 0x10)) {
                switch (sAmmoTalk) {
                case 0:
                    NinjaSay(self, self->mTexts[19]);
                    SPEAK(0x1548);
                    break;
                case 1:
                    NinjaSay(self, self->mTexts[20]);
                    SPEAK(0x1549);
                    break;
                case 2:
                    NinjaSay(self, self->mTexts[21]);
                    SPEAK(0x155F);
                    break;
                }
                sAmmoTalk++;
                sAmmoTalk %= 3;
            }
            self->mAmmo = AmmoCount(21);
        }
    } else {
        self->mAmmo = AmmoCount(21);
    }
}

void NinjaTalk(Ninja* self) {
    s32 turn = self->x2a00_ % 12;

    if (turn == 1) {
        if (IS_QUIET()) {
            if (PLAY_GOES_ON()) {
                SAY(1, 0x1546);
            }
            self->x2a00_++;
        }
    } else if (turn == 5) {
        if (IS_QUIET()) {
            if (PLAY_GOES_ON()) {
                SAY(2, 0x1547);
            }
            self->x2a00_++;
        }
    }
    if (self->x2a10_ == 2) {
        if (IS_QUIET()) {
            if (PLAY_GOES_ON()) {
                SAY(15, 0x1561);
            }
            self->x2a10_++;
        }
    } else if (self->x2a10_ == 4) {
        if (IS_QUIET()) {
            if (PLAY_GOES_ON()) {
                SAY(16, 0x1563);
            }
            self->x2a10_++;
        }
    } else if (self->x2a10_ == 6) {
        if (IS_QUIET()) {
            if (PLAY_GOES_ON()) {
                SAY(14, 0x1560);
            }
            self->x2a10_ = 0;
        }
    }
    lbl_805618F4++;
}

/* Places. */

void NinjaGoalNextPoint(Ninja* self) {
    s32 point;
    NinjaRoute* route;

    route = &self->mRoutes[self->mRoute];
    point = self->mPoint + 1;
    if (point >= route->mCount) {
        point = 0;
    }
    self->mPoint = point;
    self->mGoal = route->mPoints[point];
    self->mGoalZone = fn_7F1025F8(self->mControl.mMapBit, &self->mGoal, -1);
}

void NinjaGoalAnyPoint(Ninja* self) {
    NinjaRoute* route;
    s32 number;

    number = gFrames % self->mRouteCount;
    self->mRoute = number;
    route = &self->mRoutes[number];
    number = gFrames % route->mCount;
    self->mPoint = number;
    self->mGoal = route->mPoints[number];
    self->mGoalZone = fn_7F1025F8(self->mControl.mMapBit, &self->mGoal, -1);
}

static void NinjaGoalSnake(Ninja* self) {
    self->mGoal = gSnakePosition;
    self->mGoalZone = lbl_80580B20;
}

void NinjaGoalNextZone(Ninja* self) {
    self->mKeptGoal = self->mGoal;
    self->mKeptZone = self->mGoalZone;
    self->mGoal = self->mNext;
    self->mGoalZone = self->mNextZone;
}

void NinjaGoalKept(Ninja* self) {
    self->mGoal = self->mKeptGoal;
    self->mGoalZone = self->mKeptZone;
}

/* Where he goes when a phase begins (a guess). */
static Vec4 sMiddlePlace = {-2000.0f, 2000.0f, -1250.0f, 0.0f};
static s32 sMiddleZone = 74;

void NinjaGoalMiddle(Ninja* self) {
    self->mGoal = sMiddlePlace;
    self->mGoalZone = sMiddleZone | sMiddleZone << 8;
}

static Vec4 sHidePlaces[6] = {
    {4000.0f, 1000.0f, 6000.0f}, {-8000.0f, 1000.0f, -4000.0f}, {6200.0f, 1000.0f, 0.0f},
    {2000.0f, 1000.0f, 0.0f}, {-2500.0f, 1000.0f, 0.0f}, {-11000.0f, 1000.0f, -2250.0f}
};

void NinjaGoalHide(Ninja* self) {
    s32 n = gFrames % 6;

    if ((s32)VecDistance(&sHidePlaces[n], &gSnakePosition) < 3000) {
        n++;
        if (n >= 6) {
            n = 0;
        }
    }
    self->mGoal = sHidePlaces[n];
    self->mGoalZone = fn_7F1025F8(self->mControl.mMapBit, &self->mGoal, -1);
}

static Vec4 sCopyPlaces[4] = {
    {-7000.0f, 1000.0f, 500.0f}, {3500.0f, 1000.0f, -500.0f}, {3500.0f, 1000.0f, 6000.0f}, {-7000.0f, 1000.0f, 6000.0f}
};

void NinjaGoalCopy(Ninja* self) {
    s32 n = gFrames % 4;

    n += self->x4ec_;
    if (n >= 4) {
        n -= 4;
    }
    self->mGoal = sCopyPlaces[n];
    self->mGoalZone = fn_7F1025F8(self->mControl.mMapBit, &self->mGoal, -1);
}

static Vec4 sFarPlaces[4] = {
    {-1000.0f, 1000.0f, 2000.0f}, {4000.0f, 1000.0f, 6500.0f}, {-5500.0f, 1000.0f, -1500.0f}, {3000.0f, 1000.0f, -2500.0f}
};

/* There are only four: after the last one comes the first of sPlaces. The game's mistake. */
void NinjaGoalFar(Ninja* self) {
    s32 n = gFrames % 4;

    if ((s32)VecDistance(&sFarPlaces[n], &gSnakePosition) < 3000) {
        n++;
        if (n >= 6) {
            n = 0;
        }
    }
    self->mGoal = sFarPlaces[n];
    self->mGoalZone = fn_7F1025F8(self->mControl.mMapBit, &self->mGoal, -1);
}

void NinjaGoalFarther(Ninja* self) {
    s32 distance = VecDistance(&sFarPlaces[2], &gSnakePosition);
    s32 distance2 = VecDistance(&sFarPlaces[3], &gSnakePosition);
    s32 n;

    n = 2;
    if (distance < distance2) {
        n = 3;
    }
    self->mGoal = sFarPlaces[n];
    self->mGoalZone = fn_7F1025F8(self->mControl.mMapBit, &self->mGoal, -1);
}

/* A place a meter from Snake, on one of his four sides, that no wall parts from him. The sides: 0: z + 1 m, 1: x + 1 m, 2: z - 1 m,
 * 3: x - 1 m. */
static void NinjaGoalBySnake(Ninja* self) {
    s32 i, side;
    s32 facing;

    facing = gSnakeControl->mRotation.y / 512;
    side = gFrames % 4;
    if (side > 2) {
        side = (facing + 5) / 2;
    } else if (side > 0) {
        side = (facing + 3) / 2;
    }
    if (side > 3) {
        side -= 4;
    }
    self->mGoal.y = gSnakePosition.y;
    for (i = 0; i < 4; i++) {
        if (side % 2 != 0) {
            self->mGoal.x = 1000.0f + gSnakePosition.x - side / 2 * 2000;
            self->mGoal.z = gSnakePosition.z;
        } else {
            self->mGoal.x = gSnakePosition.x;
            self->mGoal.z = 1000.0f + gSnakePosition.z - side / 2 * 2000;
        }
        if (fn_7F10B744(self->mControl.mMap, &gSnakePosition, &self->mGoal, 15, 32, 0) == 0
            && fn_7F1081A8(self->mControl.mMap, &self->mGoal, 300, 15, 32, 300) == 0) {
            break;
        }
        side++;
        if (side >= 4) {
            side = 0;
        }
        if (i == 3) {
            self->mGoal = self->mControl.mPosition;
            break;
        }
    }
    self->mGoalZone = fn_7F1025F8(self->mControl.mMapBit, &self->mGoal, -1);
}

/* The same about himself, for a jump: returns the side. */
static s32 NinjaGoalAside(Ninja* self) {
    s32 i, side;
    Vec4 from = lbl_7F493220;
    Vec4 to = lbl_7F493220;
    Vec4 unused = lbl_7F493220;

    side = gFrames % 4;
    self->mGoal.y = 0.0f;
    for (i = 0; i < 4; i++) {
        if (side % 2 != 0) {
            self->mGoal.x = 3000.0f + self->mControl.mPosition.x - side / 2 * 6000;
            self->mGoal.z = self->mControl.mPosition.z;
        } else {
            self->mGoal.x = self->mControl.mPosition.x;
            self->mGoal.z = 3000.0f + self->mControl.mPosition.z - side / 2 * 6000;
        }
        from.x = self->mControl.mPosition.x;
        from.y = 1000.0f;
        from.z = self->mControl.mPosition.z;
        to.x = self->mGoal.x;
        to.y = 1000.0f;
        to.z = self->mGoal.z;
        if (fn_7F10B744(self->mControl.mMap, &from, &to, 15, 32, 0) == 0) {
            if (side % 2 != 0) {
                self->mGoal.x = 2800.0f + self->mControl.mPosition.x - side / 2 * 5600;
            } else {
                self->mGoal.z = 2800.0f + self->mControl.mPosition.z - side / 2 * 5600;
            }
            break;
        }
        side++;
        if (i == 3) {
            self->mGoal = self->mControl.mPosition;
            break;
        }
        if (side >= 4) {
            side = 0;
        }
    }
    self->mGoalZone = fn_7F1025F8(self->mControl.mMapBit, &self->mGoal, -1);
    if (PlaceZone(lbl_80580B20) == 70) {
        MapZone* zone = PlaceZoneAt(self->mGoalZone);

        self->mGoal.x = zone->x;
        self->mGoal.y = zone->y;
        self->mGoal.z = zone->z;
    }
    return side;
}

/* A jump to that side: which one it is for him, as he stands. */
static void NinjaJumpToSide(Ninja* self, s32 side) {
    s32 facing = self->mControl.mRotation.y / 1024;

    side = side + 4 - facing;
    self->mControl.mTurn.y = facing * 1024;
    if (side > 3) {
        side -= 4;
    }
    switch (side) {
    case 0:
        self->mWayOut = self->mControl.mTurn.y;
        self->mAction = kNinjaJump;
        break;
    case 1:
        self->mAction = kNinjaJump2;
        break;
    case 2:
        self->mAction = kNinjaJump4;
        break;
    case 3:
        self->mAction = kNinjaJump3;
        break;
    }
}

static Vec4 sPlaces[5] = {
    {-6000.0f, 1000.0f, -1500.0f}, {2000.0f, 1000.0f, -1500.0f}, {-1500.0f, 1000.0f, 3000.0f}, {-7000.0f, 1000.0f, 5500.0f},
    {4000.0f, 1000.0f, 4500.0f}
};

s32 NinjaGoalPlace(Ninja* self) {
    s32 n;
    s32 count;

    self->mPlaces++;
    count = self->mPlaces;
    if ((count + 1) % 6 != 0) {
        n = (gFrames + (s32)gSnakePosition.y) % 5;
    } else {
        n = (count + 1) / 6 - 1;
    }
    self->mGoal = sPlaces[n];
    self->mGoalZone = fn_7F1025F8(self->mControl.mMapBit, &self->mGoal, -1);
    if (count % 6 == 0) {
        return 1;
    } else {
        return 0;
    }
}

s32 NinjaGoalToward(Ninja* self, s32 zone) {
    s32 steps;
    s32 from, to, next;
    MapZone* at;

    from = fn_7F1025F8(self->mControl.mMapBit, &self->mGoal, -1) & 0xFF;
    to = zone & 0xFF;
    next = fn_7F1037F8(self->mControl.mMapBit, from, to, &steps);
    if (fn_7F103A48(self->mControl.mMapBit, from, to) > steps) {
        return -1;
    }
    at = fn_7F033764(self->mControl.mMapBit, PlaceZone(next));
    self->mGoal.x = at->x;
    self->mGoal.y = at->y;
    self->mGoal.z = at->z;
    self->mGoalZone = next | next << 8;
    self->mKeptGoal = self->mGoal;
    self->mKeptZone = self->mGoalZone;
    return steps;
}

/* mGoal: the middle of zone 4 */
static void NinjaGoalZone4(Ninja* self) {
    MapZone* at;

    fn_7F1025F8(self->mControl.mMapBit, &self->mControl.mPosition, -1);
    at = fn_7F033764(self->mControl.mMap, PlaceZone(4));
    self->mGoal.x = at->x;
    self->mGoal.y = at->y;
    self->mGoal.z = at->z;
    self->mGoalZone = 0x404;
    self->mKeptGoal = self->mGoal;
    self->mKeptZone = self->mGoalZone;
}

/* The way to mGoal, from zone to zone: returns the yaw to go to, -1: he is near enough to go straight there. */
static s32 NinjaFindWay(Ninja* self) {
    Vec4 way;
    s32 zone;
    s32 goal;
    s32 steps;
    MapZone* at;

    goal = self->mGoalZone;
    zone = fn_7F1025F8(self->mControl.mMapBit, &self->mControl.mPosition, self->mZone);
    self->mZone = zone;
    steps = fn_7F1027E8(zone, self->mNextZone);
    if (goal != self->mWayZone || steps <= 0) {
        s32 next;

        self->mWayZone = goal;
        if (fn_7F1027E8(zone, goal) <= 1) {
            self->mNext = self->mGoal;
            self->mNextZone = goal;
            VecSubtract(&self->mNext, &self->mControl.mPosition, &way);
            self->mTurnTo = VecYaw(&way);
            return -1;
        }
        next = fn_7F1029CC(zone, goal, &self->mControl.mPosition);
        at = fn_7F033764(self->mControl.mMapBit, PlaceZone(next));
        self->mNext.x = at->x;
        self->mNext.y = at->y;
        self->mNext.z = at->z;
        self->mNextZone = fn_7F0337D4(self->mControl.mMap, next, next);
    }
    VecSubtract(&self->mNext, &self->mControl.mPosition, &way);
    return VecYaw(&way);
}

/* Turns to the next place on the way. 1: he can go straight to mGoal */
static s32 NinjaFollowWay(Ninja* self) {
    if (self->mStepTime % 32 == 0) {
        self->mZone = -1;
        self->mWayZone = -1;
        NinjaFindWay(self);
    }
    self->mTurnTo = NinjaFindWay(self);
    if (self->mTurnTo < 0) {
        return 1;
    }
    return 0;
}

/* the same again */
static s32 NinjaFollowWay2(Ninja* self) {
    if (self->mStepTime % 32 == 0) {
        self->mZone = -1;
        self->mWayZone = -1;
        NinjaFindWay(self);
    }
    self->mTurnTo = NinjaFindWay(self);
    if (self->mTurnTo < 0) {
        return 1;
    }
    return 0;
}

/* 1: mGoal is that near, else he turns to it. */
s32 NinjaTurnToGoal(Ninja* self, s32 distance) {
    Vec4 way;                       /* its y isn't set */
    s32 x, z;

    x = self->mGoal.x - self->mControl.mPosition.x;
    way.x = x;
    z = self->mGoal.z - self->mControl.mPosition.z;
    way.z = z;
    if (x > -distance && x < distance && z > -distance && z < distance) {
        return 1;
    }
    self->mTurnTo = VecYaw(&way);
    return 0;
}

static s16 sGaps[2][2] = {{10, 16}, {13, 45}};

/* 1: he has to jump to get from the one zone to the other (a guess). */
static s32 ZonesHaveGap(s32 zone, s32 zone2) {
    s32 i;
    s16* gap;

    if (zone > zone2) {
        s32 other = zone;

        zone = zone2;
        zone2 = other;
    }
    gap = sGaps[0];
    for (i = 0; i < 2; i++, gap += 2) {
        if (zone == gap[0] && zone2 == gap[1]) {
            return 1;
        }
    }
    return 0;
}

/* The routes' points counted through, and back. */
static s32 RoutePointNumber(NinjaRoute* routes, s32 route, s32 point) {
    s32 i;
    s32 sum = 0;

    for (i = 0; i < route; i++) {
        sum += routes->mCount;
        routes++;
    }
    sum += point;
    return sum;
}

static void RoutePointFind(NinjaRoute* routes, s32 number, s16* route, s16* point) {
    s32 i = -1;
    s32 left = number;

    while (left >= 0) {
        number = left;
        left -= routes++->mCount;
        i++;
    }
    *route = i;
    *point = number;
}

/* From a point, counted through, he may go on to one of up to three others. */
static s8 sLeaps[20][4] = {
    {0, 10, 23, 30}, {2, 5, 34, -1}, {4, 6, 14, -1}, {5, 2, 34, -1}, {6, 4, 14, -1}, {8, 12, 33, 35}, {10, 0, 23, 30},
    {12, 8, 33, 35}, {14, 4, 6, -1}, {16, 18, 28, -1}, {18, 16, 28, -1}, {23, 0, 10, 30}, {28, 16, 18, -1}, {29, 31, 32, -1},
    {30, 0, 10, 23}, {31, 29, 32, -1}, {32, 29, 31, -1}, {33, 8, 12, 35}, {34, 2, 5, -1}, {35, 8, 12, 33}
};

void NinjaChangeRoute(Ninja* self) {
    s32 number = RoutePointNumber(self->mRoutes, self->mRoute, self->mPoint);
    s32 i, count;
    s8* leap;
    s32 to;

    for (i = 0; i < 20; i++) {
        leap = sLeaps[i];
        if (number == leap[0]) {
            count = 0;
            do {
                if (leap[count++ + 1] < 0) {
                    break;
                }
            } while (count < 3);
            to = sLeaps[i][(gFrames + RandomUnsigned(8)) % (count - 1) + 1];
            RoutePointFind(self->mRoutes, to, &self->mRoute, &self->mPoint);
            self->mGoal = self->mRoutes[self->mRoute].mPoints[self->mPoint];
            break;
        }
    }
}

s32 NinjaPickAttack(Ninja* self) {
    Control* control = &self->mControl;

    if (self->mSnakeDistance < 1000 && AngleBetween(control->mRotation.y, self->mSnakeYaw) < 0x400) {
        if (fn_7F10B744(control->mMap, &gSnakePosition, &control->mPosition, 15, 32, 0)) {
            return 0;
        }
        return gFrames & 1 ? kNinjaStrike2 : kNinjaStrike5;
    }
    if (self->mSnakeDistance < 2000 && AngleBetween(control->mRotation.y, self->mSnakeYaw) < 0x200) {
        return fn_7F10B744(control->mMap, &gSnakePosition, &control->mPosition, 15, 32, 0) ? kNinjaStrikeJump : kNinjaStrike;
    }
    return 0;
}

/* He was hit: state 7 is how he falls or stands it. */
#define HURT(step, kind)     \
    self->mState = 7;        \
    self->mStep = step;      \
    self->mLastHit = kind

/* Or gas and the like (a guess). */
#define STUNNED()                                                              \
    if (self->mStep != 3 && self->mStep != 4 && (gGameStatus & 0x10)) {        \
        self->mState = 9;                                                      \
        self->mStep = 0x1D;                                                    \
        return 1;                                                              \
    }                                                                          \
    return 0

s32 NinjaIsHit(Ninja* self) {
    if (self->mHit != 0) {
        if (self->mHit & HIT_OTHERS) {
            NinjaGoalFar(self);
            HURT(5, HIT_OTHERS);
        } else if (self->mHit & HIT_BULLETS) {
            HURT(0x17, HIT_BULLETS);
        } else if (self->mHit & HIT_BLOWS) {
            HURT(0x17, HIT_BLOWS);
        }
        return 1;
    }
    STUNNED();
}

s32 NinjaIsHit2(Ninja* self) {
    if (self->mHit != 0) {
        if (self->mHit & HIT_OTHERS) {
            NinjaGoalAnyPoint(self);
            HURT(5, HIT_OTHERS);
        } else if (self->mHit & HIT_BULLETS) {
            HURT(0x17, HIT_BULLETS);
        } else if (self->mHit & HIT_BLOWS) {
            HURT(0x17, HIT_BLOWS);
        } else if (self->mHit & HIT_HOLD) {
            HURT(0x22, HIT_HOLD);
        }
        return 1;
    }
    STUNNED();
}

s32 NinjaIsHit3(Ninja* self) {
    if (self->mHit != 0) {
        if (self->mHit & HIT_OTHERS) {
            self->mState = 4;
            self->mStep = 10;
            self->mLastHit = HIT_OTHERS;
        } else if (self->mHit & HIT_BULLETS) {
            HURT(0x17, HIT_BULLETS);
        } else if (self->mHit & HIT_BLOWS) {
            HURT(0x17, HIT_BLOWS);
        } else if (self->mHit & HIT_HOLD) {
            HURT(0x22, HIT_HOLD);
        }
        return 1;
    }
    STUNNED();
}

s32 NinjaIsHit4(Ninja* self) {
    if (self->mHit != 0) {
        if (self->mHit & HIT_OTHERS) {
            self->mFalls = 0;
            NinjaGoalFarther(self);
            self->mState = 7;
            self->mStep = 5;
        } else if (self->mHit & HIT_BULLETS) {
            self->mFalls = 0;
            self->mState = 7;
            self->mStep = 0x17;
        } else if (self->mHit & HIT_BLOWS) {
            self->mFalls++;
            self->mState = 7;
            self->mStep = 0x17;
        } else if (self->mHit & HIT_HOLD) {
            self->mState = 7;
            self->mStep = 0x22;
        }
        return 1;
    }
    STUNNED();
}

/* The steps. */

/* The first scene: Snake stands still. */
void NinjaStepScene(Ninja* self) {
    s32 time = self->mStepTime;

    HudFlagsSet(0xB);
    GameStatusSet(0x20000000);
    gPads[0].mFlags |= kPadOffInPause | kPadOffByScript | kPadOff;
    if (time == 0) {
        self->x2a00_ = 0;
        self->mTaunts = 0;
        self->mFalls = 0;
        self->mTeases = 0;
        self->x2a10_ = 0;
        fn_7F02D178(0);
        gGameStatus |= 0x40;
        SAY(0, 0x1545);
        NinjaSetFilm(0);
        self->mTurnTo = self->mSnakeYaw;
    }
    if (time > 20 && IS_QUIET()) {
        NinjaSetFilm(2);
        fn_7F02D178(1);
        gGameStatus &= ~0x40;
        GameStatusClear(0x20000000);
        gPads[0].mFlags &= ~(kPadOffInPause | kPadOffByScript | kPadOff);
        NinjaGiveThings(self);
        self->mRoute = 0;
        self->mPoint = -1;
        self->mStateTime = 0;
        NinjaGoalZone4(self);
        self->mPhase = 3;
        self->mState = 0;
        self->mStep = 0x18;
        self->mStateTime = 0;
        self->mStepTime = 0;
        return;
    }
    if (time < 160) {
        self->mAction = 9;
        self->mTurnTo = self->mSnakeYaw;
    } else if (time == 160) {
        self->mAction = 21;
    } else if (time > 412) {
        self->mAction = 9;
    }
    self->mStepTime++;
}

void NinjaStepScene2(Ninja* self) {
    if (self->mStepTime == 0) {
        SAY(1, 0x1546);
        self->mTurnTo = self->mSnakeYaw;
    }
    if (self->mStepTime > 20 && IS_QUIET()) {
        gGameStatus &= ~0x40;
        self->mRoute = 0;
        self->mPoint = -1;
        self->mStateTime = 0;
        NinjaGoalZone4(self);
        self->mPhase = 1;
        self->mState = 0;
        self->mStep = 0x17;
        self->mStateTime = 0;
        self->mStepTime = 0;
        return;
    }
    self->mAction = 7;
    self->mStepTime++;
}

s32 NinjaStepNone(Ninja* self) {
    return 1;
}

s32 NinjaStepNone2(Ninja* self) {
    return 1;
}

s32 NinjaStepCopies(Ninja* self) {
    Control* control = &self->mControl;

    if (self->mStepTime == 10) {
        self->mActors[1] = (void*)NinjaMakeNothing(control->mName, gCurrentMap, control, 2);
    } else if (self->mStepTime == 8) {
        self->mActors[0] = (void*)NinjaMakeNothing(control->mName, gCurrentMap, control, 1);
    }
    if (self->mStepTime > 10) {
        self->mFlags |= 4;
    } else {
        self->mTurnTo = self->mSnakeYaw;
    }
    if (self->mStepTime > 40) {
        return 1;
    }
    self->mAction = 7;
    self->mStepTime++;
    return 0;
}

s32 fn_7F0C4E18(Ninja* self) {
    self->mStepTime++;
    if (self->mStepTime == 2) {
        self->mAction = 25;
        return 0;
    }
    if (self->mStepTime > 140) {
        self->mAction = 28;
    }
    if (self->mStepTime > 240) {
        return 1;
    }
    return 0;
}

/* That far in a direction, on the ground. */
void fn_7F0C4E6C(s32 yaw, s32 length, Angles* to) {
    to->x = length * AngleSin(yaw) / 4096;
    to->y = 0;
    to->z = length * AngleCos(yaw) / 4096;
}

/* The copies step out of him, to the left and to the right (a guess). */
s32 NinjaStepAside(Ninja* self) {
    if (self->mStepTime < 20) {
        Angles way;
        s32 yaw;

        if (self->x4ec_ == 1) {
            yaw = self->mControl.mRotation.y + 0x400;
        } else {
            yaw = self->mControl.mRotation.y - 0x400;
        }
        fn_7F0C4E6C(yaw & 0xFFF, 100, &way);
        self->mControl.mPosition.x += way.x;
        self->mControl.mPosition.z += way.z;
    }
    if (lbl_805618CC == 1) {
        return 1;
    }
    self->mAction = 7;
    self->mStepTime++;
    return 0;
}

s32 NinjaStepWalk(Ninja* self) {
    self->mStepTime++;
    return NinjaTurnToGoal(self, 500);
}

s32 NinjaStepJump(Ninja* self) {
    NinjaTurnToGoal(self, 100);
    if (self->mStepTime == 0) {
        self->mAction = kNinjaJump;
        self->mStepTime++;
        return 0;
    }
    self->mStepTime++;
    if (self->mStepTime > 600) {
        return 1;
    }
    return self->mIsDone;
}

s32 NinjaStepJumpAside(Ninja* self) {
    if (self->mStepTime == 0) {
        s32 side;

        self->mWayOut = -1;
        side = NinjaGoalAside(self);
        NinjaJumpToSide(self, side);
        self->mStepTime++;
        return 0;
    }
    if (self->mStepTime == 2) {
        self->mTurnTo = self->mWayOut;
    }
    self->mStepTime++;
    if (self->mStepTime > 600) {
        return 1;
    }
    return self->mIsDone;
}

s32 NinjaStepVanish(Ninja* self) {
    if (self->mStepTime == 0) {
        self->mAction = kNinjaVanish;
    }
    if (self->mStepTime > 120 && MOTION_IS_OVER()) {
        return 1;
    }
    self->mStepTime++;
    return 0;
}

s32 NinjaStepVanish2(Ninja* self) {
    if (self->mStepTime == 0) {
        self->mAction = kNinjaVanish2;
    }
    if (self->mStepTime > 120) {
        return 1;
    }
    if (MOTION_IS_OVER()) {
        return 1;
    }
    self->mStepTime++;
    return 0;
}

/* He vanishes and stands next to Snake. */
void NinjaStepAppear(Ninja* self) {
    s32 time;

    if (self->mStepTime < 6) {
        self->mAction = 7;
    }
    if (self->mStepTime > 3 && self->mStepTime < 8) {
        self->mFlags |= 2;
    }
    if (self->mStepTime == 12) {
        NinjaGoalBySnake(self);
        self->mControl.mPosition = self->mGoal;
    } else if (self->mStepTime == 6) {
        self->mControl.mRotation.y = self->mSnakeYaw;
        self->mControl.mTurn.y = self->mSnakeYaw;
    }
    switch (gState->mDifficulty) {
    case 30:
    case 40:
    case 50:
        time = 15;
        break;
    default:
        time = 20;
        break;
    }
    if (self->mStepTime > time * 2) {
        if (self->mCount) {
            self->mStep = 0x20;
            self->mCount = 0;
            self->mStepTime = 0;
            return;
        }
        if (gSnakeStatus & SNAKE_LOW) {
            self->mStep = 0x13;
        } else {
            self->mStep = 0x14;
        }
        if (gState->mDifficulty >= 30) {
            if (self->mLife <= 40) {
                self->mCount = gFrames % 2;
            }
        } else {
            self->mCount = 0;
        }
        self->mStepTime = 0;
    }
    self->mStepTime++;
}

s32 NinjaStepVanishToSnake(Ninja* self) {
    if (self->mStepTime == 0) {
        NinjaGoalBySnake(self);
        self->mAction = kNinjaVanish2;
    }
    if (self->mStepTime > 60 && MOTION_IS_OVER()) {
        return 1;
    }
    self->mStepTime++;
    return 0;
}

s32 NinjaStepVanishScene(Ninja* self) {
    if (self->mStepTime == 0) {
        self->mAction = kNinjaVanish;
        gGameStatus |= 0x40;
    }
    if (self->mStepTime == 30) {
        NinjaTakeThings(self);
        if (PLAY_GOES_ON()) {
            NinjaSetFilm(5);
        }
        fn_7F02D178(0);
    }
    if (self->mStepTime == 49) {
        return 1;
    }
    self->mStepTime++;
    return 0;
}

s32 NinjaStepVanishFar(Ninja* self) {
    if (self->mStepTime == 0) {
        NinjaGoalFar(self);
        self->mAction = kNinjaVanish;
    }
    if (self->mStepTime > 120 && MOTION_IS_OVER()) {
        return 1;
    }
    self->mStepTime++;
    return 0;
}

s32 NinjaStepJumpAway(Ninja* self) {
    if (self->mStepTime == 0) {
        NinjaGoalAnyPoint(self);
    }
    NinjaTurnToGoal(self, 100);
    if (self->mStepTime == 0) {
        self->mAction = kNinjaJump;
        self->mStepTime++;
        return 0;
    }
    self->mStepTime++;
    return self->mBody.mMotion->mLayers->mFlags >> 2 & 1;
}

s32 NinjaStepAwaitEnd(Ninja* self) {
    if (self->mStepTime > 240) {
        return 1;
    }
    return self->mIsDone;
}

s32 fn_7F0C55A8(Ninja* self) {
    self->mStepTime++;
    if (self->mStepTime == 2) {
        self->mAction = 25;
        return 0;
    }
    if (self->mStepTime > 600) {
        return 1;
    }
    return self->mIsDone;
}

s32 fn_7F0C55EC(Ninja* self) {
    self->mStepTime++;
    if (self->mStepTime == 2) {
        self->mAction = 25;
        return 0;
    }
    if (self->mStepTime > 600) {
        return 1;
    }
    return self->mIsDone;
}

s32 NinjaStepStunned(Ninja* self) {
    if (self->mHit != 0) {
        self->mStep = 0x17;
        return 2;
    }
    if (lbl_805618F8 < 180) {
        self->mStep = 0x1C;
        return 1;
    }
    if (self->mStepTime == 0 && IS_QUIET() && PLAY_GOES_ON()) {
        SAY(17, 0x1565);
    }
    self->mAction = 26;
    self->mStepTime++;
    return 0;
}

s32 NinjaStepRecover(Ninja* self) {
    if (!(gGameStatus & 0x10)) {
        return 1;
    }
    self->mAction = 27;
    self->mStepTime++;
    return 0;
}

s32 fn_7F0C5788(Ninja* self) {
    self->mStepTime++;
    if (self->mStepTime == 2) {
        self->mAction = 25;
        return 0;
    }
    if (self->mStepTime > 600) {
        return 1;
    }
    return self->mIsDone;
}

/* He says something about how Snake fights; every time something else, then two in turn. */
s32 NinjaStepTease(Ninja* self) {
    s32 text = 7;

    if (self->mStepTime == 0 && IS_QUIET()) {
        switch (self->mTeases) {
        case 0:
            text = 7;
            SPEAK(0x1550);
            break;
        case 1:
            text = 8;
            SPEAK(0x1551);
            break;
        case 2:
            text = 9;
            SPEAK(0x1552);
            break;
        case 3:
            text = 4;
            SPEAK(0x154B);
            break;
        case 4:
            text = 12;
            SPEAK(0x155C);
            break;
        case 5:
            text = 7;
            SPEAK(0x1550);
            break;
        case 6:
            text = 8;
            SPEAK(0x1551);
            break;
        }
        if (PLAY_GOES_ON()) {
            self->mStream = StreamPlayVoice(self->mTexts[text], 0, 0x10);
        }
        self->mTeases++;
        if (self->mTeases >= 6) {
            self->mTeases = 4;
        }
        self->mStepTime++;
        return 0;
    }
    if (self->mStepTime > 120 && IS_QUIET()) {
        return 1;
    }
    self->mStepTime++;
    return 0;
}

s32 NinjaStepWait(Ninja* self) {
    return self->mStepTime++;
}

s32 NinjaStepHurt(Ninja* self) {
    if (self->mStepTime == 0) {
        if (StreamState(self->mStream) != 3) {
            StreamStop(self->mStream);
            self->mStream = -1;
        }
        if (fn_80051BB0(self->mVoice, 0, 0)) {
            fn_80050B54(self->mVoice, 0);
        }
        self->mStepTime++;
        return 0;
    }
    self->mStepTime++;
    if (self->mStepTime > 600) {
        return 1;
    }
    if (self->mStepTime > 240 && self->mMotion == 0) {
        return 1;
    }
    return self->mIsDone;
}

s32 NinjaPointCommand(Ninja* self) {
    return (s32)self->mGoal.w & 0x1F;
}

s32 NinjaStepChase(Ninja* self) {
    s32 isNear;
    u8 zone, next;

    NinjaGoalSnake(self);
    isNear = NinjaFollowWay(self);
    zone = self->mZone;
    next = self->mNextZone;
    self->mStepTime++;
    return ZonesHaveGap(zone, next) ? 2 : isNear;
}

s32 NinjaStepRunAtSnake(Ninja* self) {
    NinjaGoalSnake(self);
    if (self->mStepTime & 0x10) {
        self->mZone = fn_7F1025F8(self->mControl.mMapBit, &self->mControl.mPosition, -1);
        if (fn_7F1027E8(self->mZone, self->mGoalZone) > 1) {
            return 1;
        }
    }
    self->mTurnTo = self->mSnakeYaw;
    self->mStepTime++;
    return 0;
}

s32 NinjaStepGo(Ninja* self) {
    s32 isNear = NinjaFollowWay2(self);
    u8 zone = self->mZone;
    u8 next = self->mNextZone;

    self->mStepTime++;
    return ZonesHaveGap(zone, next) ? 2 : isNear;
}

s32 NinjaStepGoStraight(Ninja* self) {
    Vec4 way;

    VecSubtract(&self->mGoal, &self->mControl.mPosition, &way);
    way.y = 0.0f;
    self->mTurnTo = VecYaw(&way);
    if ((s32)VecLength(&way) < 300) {
        return 1;
    }
    self->mStepTime++;
    return 0;
}

s32 NinjaStepGoToward(Ninja* self) {
    s32 isNear = NinjaFollowWay2(self);
    u8 zone = self->mZone;
    u8 next = self->mNextZone;

    self->mStepTime++;
    if (ZonesHaveGap(zone, next)) {
        return 2;
    }
    if (isNear) {
        s32 steps = NinjaGoalToward(self, lbl_80580B20);

        if (steps > 2 || steps < 0) {
            return 1;
        }
    }
    return 0;
}

s32 NinjaStepHide(Ninja* self) {
    if (self->mStepTime == 0) {
        NinjaGoalHide(self);
        self->mAction = kNinjaVanish;
    }
    if (self->mStepTime > 20) {
        self->mFlags |= 2;
    }
    if (self->mStepTime > 120) {
        return 1;
    }
    self->mStepTime++;
    return 0;
}

s32 NinjaStepHidden(Ninja* self) {
    s32 time;

    if (self->mStepTime == 0) {
        self->mTurnTo = self->mSnakeYaw;
        self->x2a10_++;
    }
    self->mFlags |= 2;
    BY_DIFFICULTY(time, 150, 90, 450);
    if (self->mStepTime > time * 2) {
        return 1;
    }
    self->mStepTime++;
    return 0;
}

s32 NinjaStepAwaitSnake(Ninja* self) {
    self->mAction = 8;
    self->mTurnTo = self->mSnakeYaw;
    if (self->mSnakeDistance < 2000) {
        return 1;
    }
    self->mStepTime++;
    return 0;
}

/* The next ones pick what follows themselves. */

void NinjaStepPause(Ninja* self) {
    s32 time;

    self->mAction = 8;
    self->mTurnTo = self->mSnakeYaw;
    if (self->mStepTime == 0) {
        self->mCount++;
    }
    BY_DIFFICULTY(time, 15, 1, 60);
    if (self->mStepTime > time * 2) {
        self->mState = 3;
        self->mStep = 8;
        self->mStepTime = 0;
        return;
    }
    self->mStepTime++;
}

void NinjaStepStand(Ninja* self) {
    self->mAction = 7;
    if (self->mStepTime > 20) {
        self->mStep = 5;
        self->mStepTime = 0;
        return;
    }
    self->mStepTime++;
}

/* He waits for Snake to come near: mPlaces counts how long he is. */
#define COUNT_NEAR()                                  \
    if (distance < 1000) {                            \
        if (gSnakeStatus & SNAKE_LOW) {               \
            if (gFrames % 8 == 0) {                   \
                self->mPlaces++;                      \
            }                                         \
        } else {                                      \
            self->mPlaces++;                          \
        }                                             \
    }                                                 \
    if (distance < 500 || self->mPlaces > 15) {       \
        self->mState = 6;                             \
        self->mStep = 15;                             \
        self->mStepTime = 0;                          \
        return;                                       \
    }

#define ATTACK()                                      \
    self->mState = 6;                                 \
    if (distance < 1000) {                            \
        self->mStep = 15;                             \
    } else {                                          \
        self->mStep = 16;                             \
    }                                                 \
    self->mStepTime = 0

void NinjaStepWaitNear(Ninja* self) {
    s32 distance = self->mSnakeDistance;
    s32 time;

    self->mTurnTo = self->mSnakeYaw;
    if (self->mStepTime == 0) {
        self->mPlaces = 0;
        self->x2828_ = 0;
    }
    if (gState->mWeapon != 0) {
        self->mStep = 0x20;
        self->mStepTime = 0;
        self->x2828_ = 1;
        return;
    }
    if (NinjaIsHit2(self)) {
        self->mStepTime = 0;
        self->mStateTime = 0;
        self->x27d4_ = 1;
        return;
    }
    if (distance > 4000) {
        self->mState = 2;
        self->mStep = 8;
        self->mStepTime = 0;
        return;
    }
    COUNT_NEAR();
    BY_DIFFICULTY(time, 15, 2, 30);
    if (self->mStepTime > time * 2) {
        ATTACK();
        return;
    }
    self->mAction = 9;
    self->mStepTime++;
}

void NinjaStepSeesWeapon(Ninja* self) {
    self->mTurnTo = self->mSnakeYaw;
    if (NinjaIsHit2(self)) {
        self->mStepTime = 0;
        self->mStateTime = 0;
        self->x27d4_ = 1;
        return;
    }
    if (self->mStepTime == 0) {
        fn_7F219808(&self->mBody.mObject->mParts[12].mMatrix, 0);
    }
    if (self->mStepTime > 60) {
        NinjaGoalAnyPoint(self);
        self->mState = 1;
        self->mStep = 0x1A;
        self->mStepTime = 0;
        return;
    }
    self->mAction = 9;
    self->mStepTime++;
}

void NinjaStepWaitNear2(Ninja* self) {
    s32 distance = self->mSnakeDistance;

    self->mTurnTo = self->mSnakeYaw;
    if (self->mStepTime == 0) {
        self->mPlaces = 0;
    }
    if (NinjaIsHit4(self)) {
        self->mStepTime = 0;
        self->mStateTime = 0;
        self->x27d4_ = 1;
        return;
    }
    if (distance > 3000) {
        self->mState = 3;
        self->mStep = 8;
        self->mStepTime = 0;
        return;
    }
    COUNT_NEAR();
    if (self->mStepTime > 60) {
        ATTACK();
        return;
    }
    self->mAction = 9;
    self->mStepTime++;
}

void NinjaStepReady(Ninja* self) {
    s32 time;

    self->mAction = 8;
    self->mTurnTo = self->mSnakeYaw;
    BY_DIFFICULTY(time, 15, 5, 30);
    if (self->mStepTime > time * 2 && !(gSnakeStatus & 0x400)) {
        self->mState = 5;
        self->mStep = 0x18;
        self->mStepTime = 0;
        return;
    }
    if (self->mStepTime > 120) {
        self->mStep = 0x13;
        self->mStepTime = 0;
        return;
    }
    self->mStepTime++;
}

s32 NinjaStepStand2(Ninja* self) {
    self->mAction = 7;
    self->mTurnTo = self->mSnakeYaw;
    if (self->mStepTime > 20) {
        return 1;
    }
    self->mStepTime++;
    return 0;
}

s32 NinjaStepFace(Ninja* self) {
    s32 time;

    if (self->mStepTime == 0) {
        self->mTurnTo = self->mSnakeYaw;
    }
    switch (gState->mDifficulty) {
    case 30:
        self->mFlags |= 2;
        time = 5;
        break;
    case 40:
    case 50:
        self->mFlags |= 2;
        time = 1;
        break;
    default:
        time = 10;
        break;
    }
    if (self->mStepTime > time * 2) {
        return 1;
    }
    self->mStepTime++;
    return 0;
}

/* The attacks. kNinjaStrikeJump: down at Snake, if he lies or crouches */

s32 NinjaStepStrike(Ninja* self) {
    s32 time;

    BY_DIFFICULTY(time, 4, 1, 10);
    if (self->mStepTime > time * 2) {
        if (gSnakeStatus & SNAKE_LOW) {
            self->mAction = kNinjaStrikeJump;
        } else if (gState->mWeapon == 0) {
            self->mAction = kNinjaStrike6;
        } else {
            self->mAction = kNinjaStrike;
        }
    } else {
        self->mAction = 7;
    }
    self->mStepTime++;
    if (self->mStepTime > 600) {
        return 1;
    }
    if (self->mStepTime > 16) {
        return self->mIsDone;
    }
    return 0;
}

s32 NinjaStepStrike2(Ninja* self) {
    if (gSnakeStatus & SNAKE_LOW) {
        self->mAction = kNinjaStrikeJump;
    } else if (gState->mWeapon == 0) {
        self->mAction = kNinjaStrike5;
    } else {
        self->mAction = kNinjaStrike2;
    }
    self->mStepTime++;
    if (self->mStepTime == 2) {
        return 0;
    }
    if (self->mStepTime > 600) {
        return 1;
    }
    return self->mIsDone;
}

s32 NinjaStepStrike3(Ninja* self) {
    if (self->mStepTime == 0) {
        if (gSnakeStatus & SNAKE_LOW) {
            self->mAction = kNinjaStrikeJump;
        } else {
            self->mAction = kNinjaStrike3;
        }
    }
    self->mStepTime++;
    if (self->mStepTime == 2) {
        return 0;
    }
    if (self->mStepTime > 600) {
        return 1;
    }
    return self->mIsDone;
}

s32 NinjaStepStrike4(Ninja* self) {
    if (self->mStepTime == 0) {
        if (gSnakeStatus & SNAKE_LOW) {
            self->mAction = kNinjaStrikeJump;
        } else {
            self->mAction = kNinjaStrike4;
        }
    }
    self->mStepTime++;
    if (self->mStepTime == 2) {
        return 0;
    }
    if (self->mStepTime > 600) {
        return 1;
    }
    return self->mIsDone;
}

s32 NinjaStepStrike5(Ninja* self) {
    self->mAction = kNinjaStrike5;
    self->mStepTime++;
    if (self->mStepTime == 2) {
        return 0;
    }
    if (self->mStepTime > 600) {
        return 1;
    }
    return self->mIsDone;
}

s32 NinjaStepStrike6(Ninja* self) {
    self->mAction = kNinjaStrike6;
    self->mStepTime++;
    if (self->mStepTime == 2) {
        return 0;
    }
    if (self->mStepTime > 600) {
        return 1;
    }
    return self->mIsDone;
}

s32 NinjaStepStrikeJump(Ninja* self) {
    self->mAction = kNinjaStrikeJump;
    if (self->mStepTime == 0) {
        self->mAction = kNinjaStrikeJump;
        self->mStepTime++;
        return 0;
    }
    self->mStepTime++;
    if (self->mStepTime > 600) {
        return 1;
    }
    return self->mIsDone;
}

s32 NinjaStepStrike7(Ninja* self) {
    self->mAction = kNinjaStrike7;
    if (self->mStepTime == 0) {
        self->mStepTime++;
        self->mTurnTo = self->mSnakeYaw;
        NinjaGoalSnake(self);
        return 0;
    }
    self->mStepTime++;
    if (self->mStepTime > 600) {
        return 1;
    }
    return self->mIsDone;
}

s32 NinjaStepSpin(Ninja* self) {
    self->mAction = kNinjaSpin;
    self->mStepTime++;
    if (self->mStepTime == 2) {
        return 0;
    }
    if (self->mStepTime > 600) {
        return 1;
    }
    return self->mIsDone;
}

s32 NinjaStepSay(Ninja* self) {
    s32 time = self->mStepTime;

    if (time == 0 && IS_QUIET() && PLAY_GOES_ON()) {
        SAY(6, 0x154F);
    }
    if (time == 2) {
        return 1;
    }
    self->mTurnTo = self->mSnakeYaw;
    self->mAction = 8;
    self->mStepTime++;
    return 0;
}
