#include "Game/StormWork.h"

#include "Engine/GameState.h"
#include "Engine/Math.h"
#include "Engine/Transform.h"
#include "Engine/Vector.h"
#include "Game/Effects.h"
#include "Game/Ground.h"
#include "Game/JailGuard.h"
#include "Game/SquadCommand.h"
#include "Game/Status.h"
#include "Game/Storm.h"
#include "Game/StormTools.h"
#include "Game/Walls.h"
#include "Sdk/MTX.h"

/* What the guards who hunt Snake as a group (Game/StormSquad.h) think, first half: the ways into each step, what they decide with, and the
 * steps in which they go for him, wait, load and get out of his sight. StormThink.c has the rest. What a step is for is mostly a guess. */

enum { kNoZone = 0xFF };

enum {                              /* WatcherActs.mOrders, see StormObey (guesses) */
    kOrderStand = 2,
    kOrderShoot = 3,
    kOrderLoad = 6,
    kOrderLoadLow = 7,
    kOrderGo = 10,
    kOrderAim = 14,
    kOrderThrow = 16,
    kOrderThrowOther = 17,
    kOrderTurnLeft = 0x15,          /* the first two: he rolls or the like */
    kOrderTurnRight = 0x16,
    kOrderStepLeft = 0x17,
    kOrderStepRight = 0x18,
    kOrderFollow = 0x19
};

enum {                              /* StormMember.mFlags */
    kMemberLow = 1,                 /* a guess */
    kMemberInBox = 0x200
};

enum { kSideLeft = 1, kSideRight = 2 };

/* What he is about, and its first step. */
#define STEP(work, state, step) ((work)->x308_ = (state), (work)->x30c_ = (step), (work)->x314_ = 0)

/* Snake can't be found where he is (a guess); not for those with this flag. */
#define SNAKE_IS_AWAY(work) (!((work)->x32c_ & 0x10000000) && gSnakeStatus & 0x4000000000000000LL)

/* A whole zone as a place. */
#define ZONE_PLACE(zone, map) ((zone) | (zone) << 8 | (map) << 16)

/* Where they all go now: for Snake, for the one in x194_, or to the squad's point. */
#define FIND_GOAL(work)                                                     \
    if (fn_7F16E37C() & 1) {                                                \
        fn_7F12D90C((work)->mState, &(work)->mGoal, (work)->mSquad);        \
    } else if (fn_7F16E37C() & 2) {                                         \
        fn_7F12DB14(&(work)->x194_, &(work)->mGoal);                        \
    } else {                                                                \
        fn_7F37AE88(&(work)->mGoal, (work)->mSquad);                        \
    }

static s32 SnakeIsGone(void) {
    if (gSnakeStatus & 0x10000000000LL && gSnakeStatus & 0x2000) {
        return 1;
    }
    return 0;
}

static s32 IsInBox(const Vec4* min, const Vec4* max, const Vec4* at) {
    if (min->x <= at->x && at->x <= max->x && min->y <= at->y && at->y <= max->y && min->z <= at->z && at->z <= max->z) {
        return 1;
    }
    return 0;
}

s32 PlaceOnMapOf(s32 zone, s32 place) {
    s32 number = PlaceZone(zone);
    s32 result;

    result = ZONE_PLACE(number, PlaceMap(place));
    return result;
}

void fn_7F38A31C(WatcherWork* work) {
    StormMember* member = work->mStorm;
    StormSquad* squad = work->mStormSquad;

    if (squad->mFlags & 0x80) {
        StormBox* box = &squad->mBoxes[squad->mBox];

        if (IsInBox(&box->mMin, &box->mMax, &work->mControl->mPosition)) {
            member->mFlags |= kMemberInBox;
        } else {
            member->mFlags &= ~kMemberInBox;
        }
    } else {
        member->mFlags &= ~kMemberInBox;
    }
}

s32 fn_7F38A3A4(u32 from, u32 to) {
    if (from == to) {
        return 0;
    }
    if (PlaceMap(from) != PlaceMap(to)) {
        return 1;
    }
    return ZoneFlaggedOnWay(from, to, 0x10) != -1;
}

/* He may roll to the side (a guess). */
static s32 MayRoll(WatcherWork* work) {
    if (SNAKE_IS_AWAY(work)) {
        return 0;
    }
    if (work->mActs->mTraits & 0x4000) {
        return 0;
    }
    return work->mStormSquad->x220_ == 0;
}

s32 fn_7F38A490(WatcherWork* work) {
    return work->mStormSquad->mFlags >> 6 & 1;
}

static void ClearFlag40(WatcherWork* work) {
    work->mStormSquad->mFlags &= ~0x40;
}

s32 fn_7F38A4B4(WatcherWork* work) {
    StormMember* member = work->mStorm;
    WatcherGroup* group = work->mSquad->mTeams[work->x130_]->mGroups[work->x132_];
    s32 i;

    if (!(member->mFlags & 2) || !(member->mFlags & 0x20)) {
        return 0;
    }
    for (i = 0; i < group->mCount; i++) {
        if (i != work->mNumber) {
            WatcherWork* other = group->mMembers[i];

            if (!(other->mStorm->mFlags & 2) && VecDistance(&work->x294_, &other->mState->mAt) < 2000.0f) {
                return 1;
            }
        }
    }
    return 0;
}

s32 fn_7F38A59C(WatcherWork* work) {
    StormMember* member = work->mStorm;
    s32 snakes, his;

    if (fn_7F38A4B4(work)) {
        return 0;
    }
    if (!(member->mFlags & 2)) {
        return 0;
    }
    snakes = fn_7F1329C4(&gSnakePosition, &work->x294_, lbl_80580B20, member->x40_, work->mLookLength - 1000);
    if (snakes >= work->mLookLength - 1000) {
        return 0;
    }
    his = fn_7F1329C4(&work->mState->mAt, &work->x294_, work->mControl->mPlace, member->x40_, 12000);
    if (his >= 12000) {
        return 0;
    }
    if (snakes > his + 1000) {
        return 1;
    }
    return member->mWalk > his + 1000;
}

/* 1: he can't throw something over into the zone; to: where to. */
s32 fn_7F38A68C(WatcherWork* work, s32 place, Vec4* to) {
    Vec4 from;
    Vec4 middle;
    MapZone* zone;

    if (SNAKE_IS_AWAY(work)) {
        return 1;
    }
    from = work->mState->mAt;
    from.y += 1500.0f;
    zone = fn_7F033764(work->mControl->mMap, PlaceZone(place));
    fn_7F379A0C(zone, to);
    fn_7F379A0C(zone, &middle);
    middle.y += 1250.0f;
    if (fn_7F10B744(work->mControl->mMap, &from, &middle, 0xF, 0x10000, 0x20)) {
        return 1;
    }
    to->x = gSnakePosition.x;
    to->z = gSnakePosition.z;
    return 0;
}

/* The corner next to Snake of the zone by which he would come. */
void fn_7F38A7C4(WatcherWork* work, Vec4* to) {
    MapZone* zone = fn_7F033764(gSnakeControl->mMap, PlaceZone(fn_7F1029CC(lbl_80580B20, work->mControl->mPlace, &gSnakePosition)));
    Vec4 at;

    to->x = zone->x;
    to->y = gSnakeControl->mGround;
    to->z = zone->z;
    at = gSnakePosition;
    if (to->x < at.x) {
        to->x += zone->mHalfX;
    } else {
        to->x -= zone->mHalfX;
    }
    if (to->z < at.z) {
        to->z += zone->mHalfZ;
    } else {
        to->z -= zone->mHalfZ;
    }
}

void fn_7F38A8C4(s32 map, s32 place, const Vec4* at, Vec4* to) {
    MapZone* zone = fn_7F033764(map, PlaceZone(place));

    to->x = zone->x;
    to->y = zone->y;
    to->z = zone->z;
    if (to->x + zone->mHalfX <= at->x) {
        to->x = to->x + zone->mHalfX;
    } else if (to->x - zone->mHalfX >= at->x) {
        to->x = to->x - zone->mHalfX;
    } else {
        to->x = at->x;
    }
    if (to->z + zone->mHalfZ <= at->z) {
        to->z = to->z + zone->mHalfZ;
    } else if (to->z - zone->mHalfZ >= at->z) {
        to->z = to->z - zone->mHalfZ;
    } else {
        to->z = at->z;
    }
}

s32 fn_7F38A9A0(s32 zone) {
    s32 number = PlaceZone(zone);
    s32 result;

    result = ZONE_PLACE(number, PlaceMap(lbl_80580B20));
    return result;
}

void fn_7F38A9EC(WatcherWork* work) {
    StormMember* member = work->mStorm;

    work->x308_ = kStormFight;
    if (work->x30c_ != 0x41) {
        work->x314_ = 0;
    }
    if (member->mFlags & 8 && member->x3a_ < 12) {
        if (gState->x4ec_ != 0x400) {
            fn_7F37AFA8(work, 0x134, 300);
        }
        work->x308_ = kStormThrow;
        work->x30c_ = 0x41;
    } else {
        work->x30c_ = 0x19;
    }
    member->x20_ = 0;
}

void fn_7F38AA98(WatcherWork* work) {
    StormMember* member = work->mStorm;

    STEP(work, kStormThrow, 0x41);
    member->x20_ = 0;
}

void fn_7F38AABC(WatcherWork* work) {
    STEP(work, kStormGo, 0x2A);
}

void fn_7F38AAD8(WatcherWork* work) {
    STEP(work, kStormHold, 0x5A);
}

void fn_7F38AAF4(WatcherWork* work) {
    STEP(work, kStormHold, 0x19);
}

void fn_7F38AB10(WatcherWork* work) {
    STEP(work, kStormFight, 0x59);
}

void fn_7F38AB2C(WatcherWork* work, s8 way) {
    StormMember* member = work->mStorm;

    if (work->mActs->mTraits & 8 || work->mActs->mTraits & 0x10) {
        member->x3e_ = way;
        work->x28c_ = 0;
        STEP(work, kStormGo, 0x2D);
    } else {
        member->x3e_ = way;
        work->x28c_ = 0;
        STEP(work, kStormFight, 0x42);
    }
}

void fn_7F38AB90(WatcherWork* work) {
    StormMember* member;

    work->x308_ = kStormFight;
    work->x28c_ = 0;
    member = work->mStorm;
    work->x30c_ = 0x28;
    if (work->mActs->mTraits & 0x10) {
        member->mFlags &= ~kMemberLow;
        work->mActs->mOrders = kOrderLoad;
    } else if (member->mFlags & kMemberLow) {
        work->mActs->mOrders = kOrderLoadLow;
    } else {
        work->mActs->mOrders = kOrderLoad;
    }
    work->x314_ = 0;
}

void fn_7F38AC04(WatcherWork* work) {
    s32 orders = kOrderThrow;

    work->x308_ = kStormFight;
    work->x30c_ = 0x40;
    if (work->x330_ & 0x8000) {
        orders = kOrderThrowOther;
    }
    work->mActs->mOrders = orders;
    work->x314_ = 0;
}

static void BeginStep15(WatcherWork* work) {
    STEP(work, kStormAct, 0xF);
}

void fn_7F38AC58(WatcherWork* work, s32 time) {
    StormMember* member = work->mStorm;

    STEP(work, kStormFight, 0x3A);
    member->x20_ = time;
}

void fn_7F38AC7C(WatcherWork* work, s32 time) {
    StormMember* member = work->mStorm;

    STEP(work, kStormFight, 0x55);
    member->x20_ = time;
}

void fn_7F38ACA0(WatcherWork* work) {
    work->mStorm->x54_ = 10;
    STEP(work, kStormFight, 0x57);
}

void fn_7F38ACC8(WatcherWork* work, s32 time, s32 state, s32 step) {
    StormMember* member = work->mStorm;

    member->x3e_ = state;
    member->x3f_ = step;
    STEP(work, kStormBack, 0x3A);
    member->x20_ = time;
}

static void BeginStep5B(WatcherWork* work) {
    STEP(work, kStormAct, 0x5B);
}

void fn_7F38AD10(WatcherWork* work) {
    StormMember* member = work->mStorm;

    STEP(work, member->x3e_, member->x3f_);
}

void fn_7F38AD38(WatcherWork* work, Vec4* at) {
    StormMember* member = work->mStorm;
    PlaceControl control __attribute__((aligned(16)));

    work->mGoal.mAt = *at;
    control.mControl.mPosition = *at;
    fn_7F023EA8(&control.mControl);
    work->mGoal.mPlace = control.mControl.mPlace;
    work->mGoal.mMap = control.mControl.mMapBit;
    STEP(work, kStormGo, 0x37);
    member->x3e_ = -1;
    member->x3f_ = -1;
}

s32 fn_7F38ADF0(WatcherWork* work) {
    return 0;
}

void fn_7F38ADF8(WatcherWork* work) {
    STEP(work, kStormFight, 0x30);
}

static void BeginStepE(WatcherWork* work) {
    STEP(work, kStormAct, 0xE);
}

void fn_7F38AE30(WatcherWork* work) {
    STEP(work, kStormAct, 0x43);
}

static void BeginDodge(WatcherWork* work, s32 way) {
    StormMember* member = work->mStorm;

    member->x54_ = 90;
    work->x308_ = kStormAct;
    work->x30c_ = 0x56;
    member->x3f_ = way;
    work->x314_ = 0;
}

void fn_7F38AE78(WatcherWork* work) {
    StormMember* member = work->mStorm;

    fn_7F38AD38(work, &work->x294_);
    member->x3e_ = kStormFight;
    member->x3f_ = 0x46;
}

void fn_7F38AEB8(WatcherWork* work) {
    StormMember* member = work->mStorm;

    work->x308_ = kStormGo;
    member->mPlace = kNoZone;
    work->x30c_ = 0x35;
    work->x314_ = 0;
}

static void BeginStep3D(WatcherWork* work) {
    STEP(work, kStormGo, 0x3D);
}

void fn_7F38AEFC(WatcherWork* work) {
    StormMember* member = work->mStorm;

    if (fn_7F38BA28(work)) {
        STEP(work, kStormGo, 0x25);
    } else {
        member->mPlace = kNoZone;
        STEP(work, kStormGo, 0x45);
    }
}

static s32 GoesToWait(WatcherWork* work) {
    if (fn_7F38BA28(work)) {
        STEP(work, kStormGo, 0x25);
        return 1;
    }
    return 0;
}

static void KeepStep(WatcherWork* work) {
    StormMember* member = work->mStorm;

    member->x3e_ = work->x308_;
    member->x3f_ = work->x30c_;
}

void fn_7F38AFE0(WatcherWork* work) {
    work->mStorm->mAt = work->mState->mAt;
    work->x308_ = kStormBack;
    work->x30c_ = 0x2A;
    KeepStep(work);
    work->x314_ = 0;
}

ZoneDoor* fn_7F38B04C(Vec4* to, s32* yaw) {
    s32 zone = PlaceZone(fn_7F1328C4(lbl_80580B20)->mNext[0]);
    ZoneDoor* door = ZoneDoorBetween(lbl_80580B20, ZONE_PLACE(zone, PlaceMap(lbl_80580B20)));

    if (door != NULL) {
        fn_7F12981C(door, 0, to, yaw);
    }
    return door;
}

/* The first one goes to the door behind which Snake is. */
s32 fn_7F38B0E0(WatcherWork* work) {
    StormMember* member = work->mStorm;
    Vec4 at;
    s32 yaw;

    if (member->mOrder != 0) {
        return 0;
    }
    if (fn_7F38B04C(&at, &yaw) != NULL) {
        fn_7F38AD38(work, &at);
        member->x3e_ = kStormFight;
        member->x3f_ = 0x4A;
        work->x314_ = 0;
        return 1;
    }
    return 0;
}

s32 fn_7F38B164(WatcherWork* work, s32 r4) {
    if (__abs(fn_7F379FC0(work->mControl->mTurn.y, work->x184_)) < 400) {
        work->x334_ |= 0x4300;
        work->mActs->mAimAt = lbl_80580A90;
        return 0;
    }
    return -1;
}

void fn_7F38B1F4(WatcherWork* work) {
    work->x334_ |= 0x4300;
    work->mActs->mAimAt = lbl_80580A90;
}

void fn_7F38B22C(WatcherWork* work) {
    work->x334_ |= 0x400;
    work->mActs->mAimAt = *work->x194_.mAt;
}

void fn_7F38B264(WatcherWork* work) {
    work->x334_ |= 0x400;
    work->mActs->mAimAt = work->mGoal.mAt;
}

s32 fn_7F38B298(WatcherWork* work) {
    StormMember* member = work->mStorm;

    if (SNAKE_IS_AWAY(work)) {
        return 0;
    }
    if (SnakeStatus(0, 0x8000000000000002LL)) {
        return 0;
    }
    if (!(fn_7F16E37C() & 1)) {
        return 0;
    }
    if (lbl_80571118 >= 0 && work->x314_ > 12 && member->mOrder > 0 && fn_7F38C508(work) && GoesToWait(work)) {
        return 1;
    }
    return 0;
}

/* 1: he touches a wall that lies that way. */
static s32 WallIsThere(WatcherWork* work, s32 yaw, s32 range) {
    s32 i;

    if (work->mControl->mWallCount != 0) {
        for (i = 0; i < work->mControl->mWallCount; i++) {
            if (AngleBetween(yaw, VecYaw(&work->mControl->mToWalls[i])) < range) {
                return 1;
            }
        }
    }
    return 0;
}

/* Bits: the sides on which walls are near him. */
s32 fn_7F38B434(WatcherWork* work) {
    Control* control = work->mControl;
    s32 count;
    s32 i;
    s32 sides = 0;
    Vec4 ways[2];

    count = fn_7F1081A8(control->mMap, &control->mPosition, control->x42_, control->xc0_, control->x9c_, control->x42_);
    if (count != 0) {
        fn_7F1086D8(ways);
        for (i = 0; i < count; i++) {
            s32 turn = fn_7F379FC0(work->mControl->mTurn.y, VecYaw(&ways[i]));

            if (turn >= -0x600 && turn <= -0x40) {
                sides |= kSideRight;
            } else if (turn >= 0x40 && turn <= 0x600) {
                sides |= kSideLeft;
            }
        }
    }
    return sides;
}

s32 fn_7F38B4F4(WatcherWork* work, Vec4* to, f32 distance) {
    s32 yaw = (work->x184_ + 0x400) & 0xFFF;
    s32 left, right;

    to[0] = work->mState->mAt;
    to[0].x -= distance * fn_7F174330(yaw);
    to[0].z -= distance * fn_7F17438C(yaw);
    to[1] = work->mState->mAt;
    to[1].x += distance * fn_7F174330(yaw);
    to[1].z += distance * fn_7F17438C(yaw);
    left = fn_7F1025F8(work->mControl->mMap, &to[0], work->mControl->mPlace);
    right = fn_7F1025F8(work->mControl->mMap, &to[1], work->mControl->mPlace);
    return fn_7F0F7714(left) | fn_7F0F7714(right) << 8;
}

/* Bits: the sides to which he can go; 4, 8: no way there. */
s32 fn_7F38B618(WatcherWork* work, f32 distance) {
    s32 sides = 0;
    MapZone* zone = fn_7F1328C4(lbl_80580B20);
    s32 yaw = (work->x184_ + 0x400) & 0xFFF;
    Vec4 to[2];
    s32 i, j;

    to[0] = work->mControl->mPosition;
    to[0].x -= distance * fn_7F174330(yaw);
    to[0].z -= distance * fn_7F17438C(yaw);
    to[1] = work->mControl->mPosition;
    to[1].x += distance * fn_7F174330(yaw);
    to[1].z += distance * fn_7F17438C(yaw);
    for (i = 0; i < 2; i++) {
        s32 place = fn_7F1025F8(work->mControl->mMap, &to[i], work->mControl->mPlace);
        s32 length = fn_7F3795F0(work->mControl->mMap, place, work->mControl->mPlace);
        s32 there = PlaceZone(place);

        if (there == kNoZone || length > 1) {
            if (i == 0) {
                sides |= 8;
            } else {
                sides |= 4;
            }
        } else {
            for (j = 0; j < 4; j++) {
                s32 number = zone->mSeenFrom[j];

                if (number == kNoZone) {
                    break;
                }
                if (there == number) {
                    if (i == 0) {
                        sides |= kSideRight;
                    } else {
                        sides |= kSideLeft;
                    }
                }
            }
            fn_7F1328E4(PlaceOnMapOf(there, work->mControl->mPlace), lbl_80580B20);     /* what it says isn't used */
            if (i == 0) {
                sides |= kSideRight;
            } else {
                sides |= kSideLeft;
            }
        }
    }
    return sides;
}

/* 0: Snake is on the left of his way (a guess). */
static s32 SnakeIsRight(WatcherWork* work) {
    s32 yaw = work->x184_;
    s32 goal = work->mGoal.x10_;
    s32 yawBelow = yaw - 0x1000;
    s32 low = goal - 0x800;

    if ((low < yaw && yaw < goal) || (low < yawBelow && yawBelow < goal)) {
        return 0;
    }
    return 1;
}

/* -1: another one is there or goes there. */
static s32 PlaceIsTaken(WatcherWork* work, s32 place) {
    WatcherGroup* group = work->mSquad->mTeams[work->x130_]->mGroups[work->x132_];
    s32 i;

    for (i = 0; i < group->mCount; i++) {
        if (i != work->mNumber) {
            if (work->mStormSquad->x284_[work->x132_][i] == place) {
                return -1;
            }
            if (*work->mStormSquad->mPlaces[work->x132_][i] == place) {
                return -1;
            }
        }
    }
    return 0;
}

s32 fn_7F38B8D4(WatcherWork* work, f32 distance) {
    WatcherGroup* group = work->mSquad->mTeams[work->x130_]->mGroups[work->x132_];
    s32 i;
    s32 count = group->mCount;
    s32 sides = 0;
    WatcherWork** members = group->mMembers;
    Vec4 way;

    way.y = 0.0f;
    way.z = distance;
    for (i = 0; i < count; i++) {
        if (i != work->mNumber) {
            if (__abs(members[i]->mSnakeDistance - members[work->mNumber]->mSnakeDistance) <= 450) {
                s16 yaw;
                s32 range;
                s32 low, high, his;

                way.x = members[i]->mSnakeDistance;
                range = VecYaw(&way);
                yaw = work->x184_;
                his = members[i]->x184_;
                low = yaw - range;
                high = yaw + range;
                if (his < yaw) {
                    his += 0x1000;
                }
                if (yaw <= his && his < high) {
                    sides |= kSideLeft;
                }
                if (his > yaw) {
                    his -= 0x1000;
                }
                if (low < his && his <= yaw) {
                    sides |= kSideRight;
                }
                if (sides & kSideRight && sides & kSideLeft) {
                    break;
                }
            }
        }
    }
    return sides;
}

/* Finds a zone in which he can wait for Snake. */
s32 fn_7F38BA28(WatcherWork* work) {
    MapZone* zone;
    s32 there;
    s32 place = kNoZone;
    s32 i;
    s32 nearest = 127500;
    s32 flags = 0;
    StormMember* member = work->mStorm;

    zone = fn_7F1328C4(lbl_80580B20);
    for (i = 0; i < 4; i++) {
        there = zone->mSeenFrom[i];
        if (there != kNoZone) {
            there = fn_7F38A9A0(there);

            if (!PlaceIsTaken(work, there) && ZoneDoorOnWay(lbl_80580B20, there) == NULL && !fn_7F12D0BC(there)) {
                s32 length = fn_7F1329C4(&work->mState->mAt, NULL, work->mControl->mPlace, there, 10000);

                if (length <= 10000 && length < nearest && length < (zone->mSeenFromLengths[i] - 1) * 500) {
                    nearest = length;
                    flags = zone->mSeenFromFlags[i];
                    place = there;
                }
            }
        }
    }
    work->mStormSquad->x284_[work->x132_][work->mNumber] = place;
    member->x14_ = place;
    member->x18_ = flags;
    if (member->x14_ != kNoZone) {
        return 1;
    }
    return 0;
}

s32 fn_7F38BB70(const Vec4* at, s32 place) {
    f32 nearest = 30000.0f;
    MapZone* zone;
    s32 next;
    s32 i;
    s32 found = kNoZone;

    zone = fn_7F1328C4(place);
    for (i = 0; i < 6; i++) {
        s32 number = zone->mNext[i];

        if (number == kNoZone) {
            break;
        }
        next = PlaceOnMapOf(number, place);
        if (ZoneDoorOnWay(next, place) == NULL) {
            Vec4 middle;
            f32 distance;

            fn_7F379A0C(fn_7F1328C4(next), &middle);
            distance = VecDistance(at, &middle);
            if (nearest >= distance) {
                nearest = distance;
                found = next;
            }
        }
    }
    return found;
}

s32 fn_7F38BC34(WatcherWork* work, s32 isNear, s32 half) {
    s16 turn;

    if (gSnakeStatus & 0x8000) {
        return 0;
    }
    if (work->mStormSquad->x200_ == 0) {
        return 0;
    }
    if (work->mActs->mTraits & 8) {
        return 0;
    }
    if (isNear && (fn_7F1328E4(work->mState->x14_, lbl_80580B20) || work->mSnakeDistance > work->mLookLength)) {
        return 0;
    }
    turn = fn_7F379FC0(gSnakeControl->mTurn.y & 0xFFF, work->x184_ & 0xFFF);
    if (turn > 0x800 - half || turn < half - 0x800) {
        if (turn > 0) {
            return 1;
        }
        return 2;
    }
    return 0;
}

/* Not 0: something comes at him; 1: from Snake, 2: a Nikita missile. */
static s32 DangerFor(WatcherWork* work, s32 half) {
    if (gSnakeStatus & 0x8000) {
        return 0;
    }
    if (lbl_80580A24 == 7 && !fn_7F1328E4(work->mControl->mPlace, lbl_80580B20) && work->mSnakeDistance < work->mLookLength * 2) {
        s16 turn = fn_7F379FC0(gSnakeControl->mTurn.y & 0xFFF, work->x184_ & 0xFFF);

        if (turn > 0x800 - half || turn < half - 0x800) {
            return 1;
        }
    }
    return fn_7F37ADF4(work) ? 2 : 0;
}

s32 fn_7F38BE6C(WatcherWork* work) {
    s16 turn;

    if (work->mStormSquad->x200_ == 0) {
        return 0;
    }
    if (SnakeIsGone()) {
        return 0;
    }
    if (work->x186_ != 3) {
        return 0;
    }
    turn = fn_7F379FC0(gSnakeControl->mTurn.y & 0xFFF, work->x184_ & 0xFFF);
    if (turn > 1950 || turn < -2000) {
        return 1;
    }
    return 0;
}

static s32 IsBroken(WatcherWork* work) {
    return 0;
}

void fn_7F38BF1C(WatcherWork* work) {
    StormMember* member = work->mStorm;
    MapZone* zone = fn_7F1328C4(lbl_80580B20);
    s32 i;

    if (!(gSnakeStatus & 0x800)) {
        if (member->x2e_ > 0) {
            member->x2e_--;
        }
        return;
    }
    for (i = 0; i < 4; i++) {
        s32 number = zone->mSeenFrom[i];

        if (number == kNoZone) {
            break;
        }
        if (number == PlaceZone(work->mControl->mPlace) && !(zone->mSeenFromFlags[i] & 1)) {
            member->x2e_ = 0;
            return;
        }
    }
    if (fn_7F38BC34(work, 1, 0x40)) {
        member->x2e_ += member->mOrder + 1;
    } else if (member->x2e_ > 0) {
        member->x2e_--;
    }
}

/* He comes round the corner at Snake. */
static s32 ComesRound(WatcherWork* work) {
    s32 hidden = 0;
    StormMember* member = work->mStorm;
    s32 near, far, least;
    MapZone* zone;
    Vec4 at;
    Vec4 way;
    f32 x, z;

    if (!(fn_7F16E37C() & 1)) {
        return 0;
    }
    fn_7F1328C4(work->mStormSquad->mSnakePlace);
    if (work->x186_ >= 2) {
        return 0;
    }
    if (work->x314_ & 1) {
        return 0;
    }
    if (member->mWalk > work->mLookLength) {
        return 0;
    }
    if (work->mStormSquad->x220_ != 0 && member->mOrder == 1) {
        least = 2000;
    } else {
        least = 2500;
    }
    if (member->x24_ < least) {
        return 0;
    }
    near = PlaceZone(work->mControl->mPlace);
    far = fn_7F0F7714(work->mControl->mPlace);
    if (near != far || near == kNoZone || far == kNoZone) {
        return 0;
    }
    zone = fn_7F1328C4(work->mState->x14_);
    at = work->mControl->mPosition;
    x = zone->x;
    z = zone->z;
    if (fn_7F379734(zone, &at, 1000.0f)) {
        way.x = x - work->mControl->mPosition.x;
        way.z = z - work->mControl->mPosition.z;
        if (__abs(fn_7F379FC0(fn_7F174188(&way), work->x184_)) < 0x200) {
            return 0;
        }
        if (fn_7F1328E4(work->mControl->mPlace, lbl_80580B20)) {
            hidden = 1;
        }
        if (hidden && fn_7F1328E4(work->mState->x14_, lbl_80580B20)) {
            hidden = 2;
        }
        if (hidden == 1) {
            if (work->mSnakeDistance > work->mLookLength) {
                return 0;
            }
            work->x308_ = kStormGo;
            work->x314_ = 0;
            work->x30c_ = 0x2D;
            if (work->mActs->mTraits & 8 || work->mActs->mTraits & 0x4000 || member->mOrder > 1) {
                return 1;
            }
            if (work->mStormSquad->x228_ > 120) {
                work->x30c_ = 0x31;
                return 1;
            }
        }
    }
    return 0;
}

s32 fn_7F38C2DC(WatcherWork* work) {
    if (work->mControl->mGroundKinds[0] & 0xC000 || !(work->mControl->mGroundKinds[0] & 2)) {
        return 1;
    }
    return 0;
}

/* The place to go to on the way there: up to eight zones on, not farther than "most", and no door before it. */
s32 fn_7F38C304(s32 place, s32 most, WatcherWork* work) {
    s32 last;
    s32 i;
    s32 next;
    s32 length = 0;

    place = PlaceZone(place);
    if (place == PlaceZone(work->mControl->mPlace) || place == kNoZone || PlaceZone(work->mControl->mPlace) == kNoZone
        || ZoneDoorAt(place) != NULL) {
        return work->mControl->mPlace;
    }
    next = PlaceZone(work->mControl->mPlace);
    for (i = 0, last = next; i < 8; i++) {
        next = fn_7F1037F8(work->mControl->mMap, PlaceZone(last), PlaceZone(place), &length);
        next = fn_7F0337D4(work->mControl->mMap, next, next);
        if (fn_7F12D0BC(next) || ZoneDoorAt(next) != NULL || next == place || next == last) {
            break;
        }
        last = next;
        if (most <= fn_7F1329C4(&work->mState->mAt, NULL, work->mControl->mPlace, PlaceOnMapOf(next, work->mControl->mPlace), most)) {
            break;
        }
    }
    return PlaceOnMapOf(next, work->mControl->mPlace);
}

/* 1: Snake turns his back to him, and he says something. */
static s32 SnakeLooksAway(WatcherWork* work) {
    if (gSnakeStatus & 0x800000000LL && __abs(fn_7F379FC0(work->x184_, gSnakeControl->mTurn.y)) > 0x200) {
        fn_7F37AFA8(work, 0x13C, 480);
        return 1;
    }
    return 0;
}

/* 1: another one stands in his line of fire. */
s32 fn_7F38C508(WatcherWork* work) {
    StormMember* member = work->mStorm;
    WatcherGroup* group;
    s32 i;

    if (member->mWalk >= work->mStormSquad->x22c_ + 1000) {
        return 0;
    }
    if (member->mOrder > 0) {
        group = work->mSquad->mTeams[work->x130_]->mGroups[work->x132_];
        for (i = 0; i < group->mCount; i++) {
            if (i != work->mNumber) {
                WatcherWork* other = group->mMembers[i];

                if (work->mSnakeDistance >= other->mSnakeDistance && !(other->mActs->mFlags & 0x6004) && other->mActs->mWake != -1
                    && __abs(fn_7F379FC0(work->x184_, other->x184_)) < 0x80) {
                    return 1;
                }
            }
        }
    }
    return 0;
}

s32 fn_7F38C62C(WatcherWork* work) {
    if (work->mStormSquad->mFlags & 0x10 && work->x186_ == 3) {
        BeginStepE(work);
        return 1;
    }
    return 0;
}

s32 fn_7F38C674(WatcherWork* work) {
    s32 danger;

    if (work->mStorm->x54_ > 0) {
        return 0;
    }
    danger = DangerFor(work, 0x100);
    if (danger) {
        BeginDodge(work, danger);
        return 1;
    }
    return 0;
}

s32 fn_7F38C6D8(WatcherWork* work) {
    if (fn_7F16E37C() & 1) {
        return 0;
    }
    if (work->x186_ == 3) {
        BeginStep5B(work);
        return 1;
    }
    return 0;
}

s32 fn_7F38C734(WatcherWork* work) {
    StormSquad* squad = work->mStormSquad;
    Vec4 at;
    Vec4 from;
    f32 distance;

    if (!(squad->mFlags & 0x20)) {
        return 0;
    }
    if (squad->x20_.w > work->mSnakeDistance + 2000) {
        return 0;
    }
    at = squad->x20_;
    from = work->mControl->mPosition;
    PSVEC4Subtract(&at, &from, &distance);      /* the game's mistake: it writes four floats, over "from" too, and this is the way's x */
    if (distance > work->mLookLength) {
        return 0;
    }
    BeginStep15(work);
    return 1;
}

/* 1: one who isn't the first has just seen Snake move (a guess). */
static s32 LetsFirstShoot(WatcherWork* work) {
    StormMember* member = work->mStorm;

    if (member->mOrder > 0 && lbl_80571118 < 3 && work->mStormSquad->x228_ <= 120 && member->x3a_ <= work->mStormSquad->x21a_) {
        return 1;
    }
    return 0;
}

/* He strikes at Snake, or at the one in x194_. */
s32 fn_7F38C898(WatcherWork* work) {
    if (gSnakeStatus & 0x8000) {
        return 0;
    }
    if (work->x330_ & 0x100000) {
        return 0;
    }
    if (work->x314_ > 6 && work->mSnakeDistance <= 1500 && (work->x3d4_ == 0 || work->x186_ >= 2)
        && !(gSnakeStatus & 0x10000001002LL) && !(fn_7F1328C4(lbl_80580B20)->mFlags & 8)
        && fn_7F3795F0(work->mControl->mMap, *work->mSnake.mPlace, work->mControl->mPlace) <= 2) {
        STEP(work, kStormFight, 0x1A);
        return 1;
    }
    if (lbl_80571100 & 0x40 && work->x314_ > 6 && work->x194_.mDistance <= 1500 && work->x194_.mSeen >= 2
        && fn_7F3795F0(work->mControl->mMap, *work->x194_.mPlace, work->mControl->mPlace) <= 2 && fn_7F0A8C1C() != NULL
        && fn_7F0A8C6C()) {
        STEP(work, kStormFight, 0x1A);
        return 1;
    }
    return 0;
}

/* flags; 1: as if his magazine were never empty, 2: also when he isn't in sight, 4: not by chance (guesses) */
void fn_7F38CA50(WatcherWork* work, s32 flags) {
    StormMember* member = work->mStorm;
    StormSquad* squad = work->mStormSquad;
    s32 every;

    if (squad->mFlags & 0x400) {
        return;
    }
    if (gSnakeStatus & 0x8000) {
        return;
    }
    if (flags & 2 || gSnakeStatus & 0x20000000000000LL) {
        if ((lbl_80571118 < 3 && member->mOrder > 0) || work->mActs->mFlags & 0xC0000004LL || member->mOrder > squad->x21b_) {
            return;
        }
    } else {
        if ((work->x186_ <= 1 && !(squad->mFlags & 2)) || member->x3a_ <= squad->x21a_ || work->mActs->mFlags & 0xC0000004LL
            || member->mOrder > squad->x21b_) {
            return;
        }
    }
    if (SnakeIsGone()) {
        return;
    }
    if (SnakeLooksAway(work)) {
        return;
    }
    if (fn_7F38C508(work)) {
        return;
    }
    if (LetsFirstShoot(work)) {
        return;
    }
    if (!(flags & 1) && work->x28c_ >= work->mShots) {
        fn_7F38AB90(work);
        work->x314_ = 0;
        return;
    }
    if (work->mActs->mTraits & 8) {
        every = 4;
    } else if (work->mActs->mTraits & 0x10) {
        every = 1;
    } else {
        every = 2;
    }
    if (work->x330_ & 0x80000) {
        s32 time = work->x3dc_;

        if (time < 10 && time % every == 0) {
            work->mActs->mOrders = kOrderShoot;
        }
        return;
    }
    if (work->mStormSquad->x232_ % every != 0) {
        return;
    }
    if (!(flags & 4) && ((u32)Random() >> 8) % (member->mOrder + 4) != 0) {
        return;
    }
    if (member->mFlags & kMemberLow) {
        work->mActs->mOrders = kOrderAim;
    } else if (work->mActs->mTraits & 8) {
        if (member->mOrder == 0) {
            work->mActs->mOrders = kOrderShoot;
        } else {
            work->mActs->mOrders = 0x26;
        }
    } else if (work->mActs->mTraits & 0x10) {
        work->mActs->mOrders = kOrderShoot;
    } else {
        work->mActs->mOrders = kOrderShoot;
    }
}

/* He shoots at Snake while he goes. */
void fn_7F38CD54(WatcherWork* work) {
    if (work->mStormSquad->mFlags & 0x400) {
        return;
    }
    if (work->mControl->mMapBit != lbl_80580AA8) {
        return;
    }
    if (work->mActs->mTraits & 0x10) {
        return;
    }
    if (work->mActs->mFlags & 0xC0000004LL) {
        return;
    }
    if (SnakeIsGone()) {
        return;
    }
    if (SnakeLooksAway(work)) {
        return;
    }
    if (fn_7F38C508(work)) {
        return;
    }
    fn_7F37ABD8(work);
}

/* The same if he looks that way; far off he doesn't hit well. */
void fn_7F38CE14(WatcherWork* work) {
    s32 turn;
    Vec4 at;
    f32 distance;

    if (work->mStormSquad->mFlags & 0x400) {
        return;
    }
    if (work->mActs->mTraits & 0x10) {
        return;
    }
    if (work->mActs->mFlags & 0xC0000004LL) {
        return;
    }
    if (SnakeIsGone()) {
        return;
    }
    if (SnakeLooksAway(work)) {
        return;
    }
    turn = fn_7F379FC0(work->mLookYaw, work->x184_);
    if (turn < -90 || turn > 90) {
        return;
    }
    at = lbl_80580A90;
    distance = VecDistance(&at, &work->mControl->mPosition);
    work->x28c_ = 0;
    if (distance > 2000.0f) {
        fn_7F37A954(&at, distance / 10.0f);
        fn_7F37AAC0(work, &at, 0);
    } else {
        fn_7F37AAC0(work, NULL, 0);
    }
}

/* The same at any point. */
void fn_7F38CF54(WatcherWork* work, const Vec4* at) {
    StormMember* member = work->mStorm;

    if (work->mStormSquad->mFlags & 0x400) {
        return;
    }
    if (SnakeLooksAway(work)) {
        return;
    }
    if (SnakeIsGone()) {
        return;
    }
    if (fn_7F38C508(work)) {
        return;
    }
    if (!(gSnakeStatus & 0x4020) && lbl_80571118 < 3 && member->mOrder > 0) {
        return;
    }
    if (VecDistance(at, &work->mControl->mPosition) > 2000.0f) {
        fn_7F37AAC0(work, at, 0);
    } else {
        fn_7F37AAC0(work, NULL, 0);
    }
}

/* -1: that one stands in his way, nearer than 2 m. */
static s32 IsInWay(WatcherWork* work, WatcherWork* other) {
    Vec4 way;
    s16 yaw;

    PSVEC4Subtract(other->mControl, work->mControl, &way);
    if (2000.0f > VecLength(&way)) {
        yaw = VecYaw(&way);
        if (__abs(fn_7F379FC0(work->mGoal.x10_, (s16)yaw)) < 0x200) {
            return -1;
        }
    }
    return 0;
}

/* The same for the one before and the one behind him. */
static s32 NextIsInWay(WatcherWork* work) {
    StormMember* member = work->mStorm;
    WatcherWork* other;

    if (member->mOrder > 0) {
        other = fn_7F37A734(work, member->mOrder - 1);
        if (other != NULL && IsInWay(work, other)) {
            return -1;
        }
    }
    if (member->mOrder < work->mSquad->mTeams[work->x130_]->mGroups[work->x132_]->mCount - 1) {
        other = fn_7F37A734(work, member->mOrder + 1);
        if (other != NULL && IsInWay(work, other)) {
            return -1;
        }
    }
    return 0;
}

void fn_7F38D1A0(WatcherWork* work, s32 time) {
    if (work->mStormSquad->x208_ < time) {
        work->mStormSquad->x208_ = time;
    }
}

/* 1: he reaches the zone in which Snake is with a blow (a guess). */
static s32 IsNearSnake(WatcherWork* work) {
    Vec4 at = gSnakePosition;
    Vec4 from;
    Vec4 to;

    at.y = work->mState->mAt.y;
    from = work->mState->mAt;
    if (VecDistance(&at, &from) <= 1000.0f) {
        return 1;
    }
    fn_7F38A8C4(work->mControl->mMap, work->mControl->mPlace, &at, &to);
    fn_7F38A8C4(gSnakeControl->mMap, lbl_80580B20, &at, &to);
    if (VecDistance(&to, &from) < 1500.0f) {
        return 1;
    }
    return 0;
}

/* 1: he is the first and at Snake's place, who is in the state 0x20000000000000. */
s32 fn_7F38D2B4(WatcherWork* work) {
    StormMember* member = work->mStorm;

    if (gSnakeStatus & 0x20000000000000LL && member->mOrder == 0 && work->mControl->mPlace == work->mSquad->mPlace) {
        return 1;
    }
    return 0;
}

s32 fn_7F38D31C(WatcherWork* work) {
    if (work->mActs->xfd8_ == 2 && work->x28c_ >= work->mShots) {
        return 1;
    }
    return 0;
}

/* One with trait 8 whose magazine is out goes on as the usual kind. */
void fn_7F38D34C(WatcherWork* work) {
    if (work->mActs->mTraits & 8 && work->mFace.x20_ == 0) {
        work->mActs->mTraits &= ~8;
        work->mActs->mFace->mHasMagazine = 0;
        work->mShots = fn_7F132E24(work->mFiles.mGun);
        work->mActs->mObey = StormObey;
    }
}

/* 1: he goes on to them. */
s32 fn_7F38D3C8(WatcherWork* work) {
    s32 range = 2000;
    s32 way;
    s32 place;
    StormMember* member = work->mStorm;

    if (fn_7F16E37C() & 1) {
        place = work->mSquad->mPlace;
    } else if (fn_7F16E37C() & 2) {
        place = *work->x194_.mPlace;
    } else {
        fn_7F37AE88(&work->mGoal, work->mSquad);
        place = work->mGoal.mPlace;
    }
    if (fn_7F38C2DC(work)) {
        range = 2500;
    }
    if (work->x314_ < 6) {
        work->mActs->mOrders = kOrderStand;
        return 0;
    }
    if (member->x24_ < range && member->mOrder > 0) {
        if (work->x30c_ == 0x2A) {
            return 0;
        }
        STEP(work, kStormGo, 0x2A);
        return 1;
    }
    way = fn_7F12D240(work->mState, &work->mGoal, work->mControl, 0);
    if (way == 1 && fn_7F379D3C(work)) {
        if (work->mStormSquad->mFlags & 0x100 && work->mState->x14_ == lbl_80580B20) {
            if (member->mOrder != 0) {
                fn_7F38AEB8(work);
                way = -2;
            }
        } else {
            way = -2;
        }
    }
    if (fn_7F16E37C() & 1) {
        if (member->mOrder == 0 && member->x3a_ < 12 && place != work->mControl->mPlace && way != -2) {
            STEP(work, kStormGo, 0x13);
            return 1;
        }
    } else if (member->mOrder == 0 && place != work->mControl->mPlace && way != -2) {
        STEP(work, kStormGo, 0x13);
        return 1;
    }
    if (member->x24_ >= range + 500 && (member->mOrder <= 1 || !(member->mFlags & 0x10)) && way != -2) {
        if (fn_7F1027E8(work->mControl->mPlace, place) < 3) {
            if (work->x30c_ == 0x14) {
                return 0;
            }
            STEP(work, kStormGo, 0x14);
            return 1;
        }
        if (member->mOrder == 1 && work->mSquad->mTeams[work->x130_]->mGroups[work->x132_]->mCount > 3
            && work->mStormSquad->x225_ == 0) {
            work->mStormSquad->x225_ = 240;
            STEP(work, kStormGo, 0x2F);
            return 1;
        }
        STEP(work, kStormGo, 0x13);
        return 1;
    }
    work->mActs->mOrders = kOrderStand;
    return 0;
}

/* Snake is below: he runs there. */
static s32 GoesDown(WatcherWork* work) {
    if (work->x186_ != 3 && gSnakeStatus & 0x1000 && gSnakePosition.y < work->mControl->mPosition.y - 500.0f) {
        STEP(work, kStormGo, 0x2A);
        work->mActs->xf4e_ = kGoesFast;
        return 1;
    }
    return 0;
}

/* While they go in a row each but the first aims at a side of his own. */
static void AimInRow(WatcherWork* work) {
    Vec4 at[3];
    Vec4* aim;
    s32 number;
    s32 i;

    for (i = 0; i < 3; i++) {
        at[i].x = 0.0f;
        at[i].y = 0.0f;
        at[i].z = 1000.0f;
    }
    at[0].x = -1000.0f;
    at[1].x = -1500.0f;
    at[2].x = -2000.0f;
    at[0].y = 0.0f;
    at[1].y = -500.0f;
    at[2].y = -1000.0f;
    number = work->mNumber - 1;
    if (number > 2) {
        number = 2;
    }
    if (work->mNumber != 0) {
        TransformSet(&work->mActs->mBody->mObject->mParts[0].mMatrix);
        aim = &at[number];
        TransformPoints(aim, aim, 1);
        work->x334_ |= 0x8000;
        work->mActs->mAimAt = *aim;
    }
}

/* He goes to Snake, zone by zone. */
void fn_7F38D8A0(WatcherWork* work) {
    WatcherThing* thing;
    s32 range = 1000;
    s32 place;
    StormMember* member = work->mStorm;
    s32 way;

    if (fn_7F16E37C() & 1) {
        fn_7F12D90C(work->mState, &work->mGoal, work->mSquad);
        thing = &work->mSnake;
        place = work->mSquad->mPlace;
    } else if (fn_7F16E37C() & 2) {
        fn_7F12DB14(&work->x194_, &work->mGoal);
        thing = &work->x194_;
        place = *work->x194_.mPlace;
    } else {
        fn_7F37AE88(&work->mGoal, work->mSquad);
        thing = &work->mSnake;
        place = work->mGoal.mPlace;
    }
    work->mActs->mWantedYaw = work->mControl->mTurn.y;
    if (fn_7F38C2DC(work)) {
        range = 1500;
    }
    if (member->mOrder > 1) {
        range += 1000;
    }
    if (work->mSquad->mFlags & 0x800000 && member->mWalk > work->mStormSquad->x22c_ + 1000) {
        work->mActs->mOrders = kOrderStand;
        work->x314_ = 0;
        work->x308_ = kStormGo;
        work->x30c_ = 0x2A;
        work->mActs->mWantedYaw = work->mControl->mTurn.y;
        return;
    }
    work->mActs->mOrders = kOrderGo;
    work->mActs->mWantedYaw = work->mControl->mTurn.y;
    member->mFlags &= ~kMemberLow;
    if (fn_7F379B2C(work) && fn_7F379B3C(work)) {
        return;
    }
    if (work->x314_ % 30 == 0) {
        work->mState->mPlace = fn_7F1025F8(work->mControl->mMap, &work->mState->mAt, work->mState->mPlace);
    }
    if (fn_7F16E37C() & 3) {
        if (member->x24_ < range && member->mOrder > 0) {
            if (work->mStormSquad->mFlags & 1) {
                if (member->mOrder == 0) {
                    fn_7F38DE18(work);
                } else {
                    fn_7F38DDFC(work);
                }
            } else {
                work->x30c_ = 0x2A;
                work->x314_ = 0;
            }
            return;
        }
    } else if (member->x24_ < range && member->mOrder > 0) {
        fn_7F38AABC(work);
        return;
    }
    if (work->mStormSquad->mFlags & 0x100) {
        if (!(gSnakeStatus & 0x2000) && member->mOrder == 0 && member->mWalk < 2000 && fn_7F38B0E0(work)) {
            return;
        }
        if (member->mOrder != 0 && work->mSnakeDistance <= 4000) {
            fn_7F38AC58(work, 60);
            return;
        }
    }
    if (fn_7F16E37C() & 3 && (member->x3a_ > 12 || member->mFlags & 8 || SNAKE_IS_AWAY(work))
        && member->mWalk < work->mStormSquad->x22c_ && !(work->mStormSquad->mFlags & 2)) {
        fn_7F38B164(work, 0);
        fn_7F38A9EC(work);
        return;
    }
    if (work->mControl->mPlace == place) {
        fn_7F38AABC(work);
        return;
    }
    if (work->x314_ > 6 && !(work->mActs->mTraits & 0x20) && ComesRound(work)) {
        return;
    }
    way = fn_7F12D240(work->mState, &work->mGoal, work->mControl, work->x314_);
    if (way == 1 && !(work->mStormSquad->mFlags & 0x100) && fn_7F379D3C(work)) {
        way = -2;
    }
    if (way == -2) {
        work->mActs->mOrders = kOrderStand;
        work->x314_ = 0;
        work->x308_ = kStormGo;
        work->x30c_ = 0x2A;
        work->mActs->mWantedYaw = work->mControl->mTurn.y;
        return;
    }
    if (way == -2 || way == -1 || fn_7F379D3C(work)) {
        STEP(work, kStormGo, 0x14);
        return;
    }
    if (fn_7F16E37C() & 3 && thing->mSeen >= 2) {
        fn_7F38CD54(work);
    }
    if (work->x314_ % 12 == 0) {
        if (work->x314_ < 30 && member->mWalk <= work->mLookLength) {
            fn_7F379E04(work);
        } else if (work->mActs->xf4e_ == kGoesBack) {
            fn_7F379E04(work);
        } else {
            if (work->mActs->xf4e_ != kGoesFast) {
                work->mActs->mHeldTime = 12;
            }
            work->mActs->xf4e_ = kGoesFast;
        }
    }
    if (work->mActs->xf4e_ == kGoesFast) {
        work->mActs->mWantedYaw = work->mGoal.x10_;
        if (member->x24_ < range) {
            work->mActs->xf4e_ = kGoesAiming;
        }
    } else {
        work->mActs->xf52_ = work->mGoal.x10_;
        work->mActs->mWantedYaw = work->x184_;
    }
    if (fn_7F38C734(work)) {
        return;
    }
    work->x314_++;
}

void fn_7F38DDFC(WatcherWork* work) {
    STEP(work, kStormHidden, 4);
}

void fn_7F38DE18(WatcherWork* work) {
    StormMember* member = work->mStorm;

    fn_7F38A8C4(work->mSquad->mMap, PlaceZone(work->mSquad->mPlace), &gSnakePosition, &member->mAt);
    fn_7F38AD38(work, &member->mAt);
    STEP(work, kStormHidden, 0x4C);
}

/* The last of the way, straight to him. */
void fn_7F38DE90(WatcherWork* work) {
    WatcherThing* thing;
    s32 range = 1000;
    s32 place;
    StormMember* member = work->mStorm;

    if (fn_7F16E37C() & 1) {
        fn_7F12D90C(work->mState, &work->mGoal, work->mSquad);
        fn_7F38B164(work, 0);
        thing = &work->mSnake;
        place = lbl_80580B20;
    } else if (fn_7F16E37C() & 2) {
        fn_7F38B22C(work);
        fn_7F12DB14(&work->x194_, &work->mGoal);
        thing = &work->x194_;
        place = *work->x194_.mPlace;
    } else {
        fn_7F37AE88(&work->mGoal, work->mSquad);
        fn_7F38B264(work);
        thing = &work->mSnake;
        place = work->mGoal.mPlace;
    }
    work->mActs->mWantedYaw = work->mControl->mTurn.y;
    FIND_GOAL(work);
    if (fn_7F38C2DC(work)) {
        range = 1500;
    }
    work->mActs->mWantedYaw = work->mControl->mTurn.y;
    if (work->mStormSquad->mFlags & 2 && gSnakePosition.y < work->mControl->mPosition.y - 500.0f
        && work->mStormSquad->x232_ % 12 == 0 && member->mOrder == 0) {
        fn_7F379E04(work);
        work->mActs->mWantedYaw = work->mGoal.x10_;
        work->mActs->mOrders = kOrderGo;
        STEP(work, kStormGo, 0x3C);
        return;
    }
    if (work->mStormSquad->mFlags & 0x100) {
        if (!(gSnakeStatus & 0x2000) && member->mOrder == 0 && member->mWalk < work->mStormSquad->x22c_ && fn_7F38B0E0(work)) {
            return;
        }
        if (member->mOrder != 0 && work->mSnakeDistance <= 3000) {
            fn_7F38AEB8(work);
            return;
        }
    }
    member->mFlags &= ~kMemberLow;
    if (GoesDown(work)) {
        return;
    }
    if (fn_7F16E37C() & 3) {
        if (member->x24_ < range || work->mStormSquad->mFlags & 1) {
            if (work->mStormSquad->mFlags & 1) {
                if (member->mOrder == 0) {
                    fn_7F38DE18(work);
                } else {
                    fn_7F38DDFC(work);
                }
                return;
            }
            if (member->mOrder > 0) {
                work->x30c_ = 0x2A;
                work->x314_ = 0;
                work->mActs->xf4e_ = kGoesFast;
                return;
            }
        }
    } else if (member->x24_ < range) {
        fn_7F38AABC(work);
        return;
    }
    fn_7F12D2EC(&work->mGoal, &work->mState->mAt, 0);
    if (fn_7F16E37C() & 3 && thing->mDistance < work->mStormSquad->x22c_ && !(gSnakeStatus & 0x1000)) {
        fn_7F38A9EC(work);
        work->mActs->mWantedYaw = work->mControl->mTurn.y;
        return;
    }
    if (work->x314_ == 0) {
        work->mState->mPlace = fn_7F1025F8(work->mControl->mMap, &work->mState->mAt, -1);
    }
    work->mState->mPlace = fn_7F1025F8(work->mControl->mMap, &work->mState->mAt, work->mState->mPlace);
    if (fn_7F1027E8(work->mState->mPlace, work->mGoal.mPlace) > 2) {
        work->x30c_ = 0x13;
        work->x314_ = 0;
        return;
    }
    if (member->mOrder < 2 && thing->mSeen == 3) {
        fn_7F38B164(work, 0);
        fn_7F38CD54(work);
    }
    if (fn_7F0F7714(place) != kNoZone) {
        work->mActs->mOrders = kOrderGo;
        fn_7F379E04(work);
        work->mActs->mWantedYaw = work->mGoal.x10_;
    } else {
        work->mActs->mOrders = kOrderStand;
        work->mActs->mWantedYaw = thing->x18_;
    }
    work->x314_++;
}

/* They go in a row, each behind the one in x1c4_, until one has seen Snake (StormSquad.x219_). */
void fn_7F38E310(WatcherWork* work) {
    StormMember* member = work->mStorm;

    work->mActs->mWantedYaw = work->mControl->mTurn.y;
    member->mFlags &= ~kMemberLow;
    work->mState->mPlace = fn_7F1025F8(work->mControl->mMap, &work->mState->mAt, work->mState->mPlace);
    FIND_GOAL(work);
    if (work->mStormSquad->x219_ == 0 && work->mNumber > 0) {
        Vec4 at;

        at.x = work->x1c4_->mControl->mPosition.x;
        at.y = work->x1c4_->mControl->mPosition.y;
        at.z = work->x1c4_->mControl->mPosition.z;
        work->mGoal.mAt = at;
        work->mGoal.mPlace = work->x1c4_->mState->mPlace;
    }
    if (fn_7F12D1BC(work->mState, &work->mGoal, work->mControl, work->x314_)) {
        STEP(work, kStormGo, 0x34);
        return;
    }
    if (work->mStormSquad->x219_ == 0) {
        work->mActs->mOrders = kOrderFollow;
        work->mActs->xf4e_ = kGoesRunning;
        if (member->mOrder == 0) {
            work->mActs->xf4e_ = kGoesSlowly;
        }
        if (member->x24_ > 550 && work->mNumber != 0) {
            work->mActs->xf4e_ = kGoesFast;
        } else if (member->x24_ < 500 && work->mNumber != 0) {
            if (work->x1c4_->mActs->mFlags & 2) {
                work->mActs->xf4e_ = kGoesWalking;
            } else {
                work->mActs->mOrders = kOrderStand;
            }
        } else if (work->mNumber == 0 && work->mSnakeDistance < 2000) {
            work->mActs->mOrders = kOrderStand;
        }
        AimInRow(work);
    } else {
        if (work->mNumber == 0) {
            fn_7F38A9EC(work);
        } else {
            work->x308_ = kStormGo;
            work->x30c_ = 0x2A;
        }
        work->mActs->xf4e_ = kGoesFast;
        work->x314_ = 0;
        return;
    }
    work->mActs->mWantedYaw = work->mGoal.x10_;
    work->x314_++;
}

/* The same in the zone where the goal is. */
void fn_7F38E5AC(WatcherWork* work) {
    StormMember* member = work->mStorm;
    s32 length;

    work->mActs->mWantedYaw = work->mControl->mTurn.y;
    member->mFlags &= ~kMemberLow;
    if (work->mStormSquad->x219_ == 0 && work->mNumber == 0
        && (gSnakeStatus & 0x1002 || fn_7F1328C4(lbl_80580B20)->mFlags & 8)) {
        work->mStormSquad->x219_ = 1;
        work->x30c_ = 0x2A;
        work->x314_ = 0;
        work->mActs->xf4e_ = kGoesFast;
        return;
    }
    FIND_GOAL(work);
    if (work->mStormSquad->x219_ == 0 && work->mNumber > 0) {
        Vec4 at;

        at.x = work->x1c4_->mControl->mPosition.x;
        at.y = work->x1c4_->mControl->mPosition.y;
        at.z = work->x1c4_->mControl->mPosition.z;
        work->mGoal.mAt = at;
        work->mGoal.mPlace = work->x1c4_->mControl->mPlace;
    }
    fn_7F12D2EC(&work->mGoal, &work->mState->mAt, 0);
    if (work->x314_ & 0x20) {
        work->mState->mPlace = fn_7F1025F8(work->mControl->mMap, &work->mState->mAt, -1);
    }
    work->mState->mPlace = fn_7F1025F8(work->mControl->mMap, &work->mState->mAt, work->mState->mPlace);
    length = fn_7F1027E8(work->mState->mPlace, work->mGoal.mPlace);
    if (work->mStormSquad->x219_ == 0) {
        work->mActs->mOrders = kOrderFollow;
        work->mActs->xf4e_ = kGoesRunning;
        if (work->mNumber == 0) {
            work->mActs->xf4e_ = kGoesSlowly;
        }
        if (member->x24_ > 550 && work->mNumber != 0) {
            work->mActs->xf4e_ = kGoesFast;
        } else if (member->x24_ < 500 && work->mNumber != 0) {
            if (work->x1c4_->mActs->mFlags & 2 && member->x24_ > 400) {
                work->mActs->xf4e_ = kGoesWalking;
            } else {
                work->mActs->mOrders = kOrderStand;
            }
        } else if (work->mNumber == 0 && work->mSnakeDistance < 2000) {
            work->mActs->mOrders = kOrderStand;
        }
        AimInRow(work);
    } else {
        if (work->mNumber == 0) {
            fn_7F38A9EC(work);
        } else {
            work->x308_ = kStormGo;
            work->x30c_ = 0x2A;
        }
        work->mActs->xf4e_ = kGoesFast;
        work->x314_ = 0;
        return;
    }
    if (length > 2) {
        work->x30c_ = 0x33;
        work->x314_ = 0;
        work->mActs->mWantedYaw = work->mControl->mTurn.y;
    }
    work->mActs->mWantedYaw = work->mGoal.x10_;
    work->x314_++;
}

/* In the first frame of a step he stands before he goes on with another one. */
#define STAND_AT_ONCE(work)                     \
    if ((work)->x314_ == 0) {                   \
        (work)->mActs->mOrders = kOrderStand;   \
    }

/* He goes to the zone x14_, to wait there. */
void fn_7F38E924(WatcherWork* work) {
    StormMember* member = work->mStorm;

    work->mActs->mWantedYaw = work->mControl->mTurn.y;
    if (work->mActs->xf4e_ != kGoesFast) {
        fn_7F38B164(work, 0);
    }
    member->mFlags &= ~kMemberLow;
    work->mActs->mOrders = kOrderGo;
    work->mActs->mWantedYaw = work->mControl->mTurn.y;
    if (work->x314_ == 0) {
        MapZone* zone;
        Vec4 at;

        if (PlaceZone(member->x14_) == kNoZone) {
            fn_7F38ECE8(work);
            STAND_AT_ONCE(work);
            fn_7F38A9EC(work);
            return;
        }
        zone = fn_7F1328C4(member->x14_);
        at.x = zone->x;
        at.y = zone->y;
        at.z = zone->z;
        work->mGoal.mAt = at;
        work->mGoal.mPlace = member->x14_;
    }
    if (work->x314_ % 12 == 0 && IsBroken(work)) {
        STAND_AT_ONCE(work);
        fn_7F38ECE8(work);
        STEP(work, kStormFight, 0x2E);
        work->mActs->mWantedYaw = work->mControl->mTurn.y;
        return;
    }
    if (fn_7F12D240(work->mState, &work->mGoal, work->mControl, work->x314_) < 0 || fn_7F379C54(work) || SNAKE_IS_AWAY(work)) {
        STAND_AT_ONCE(work);
        BeginStep3D(work);
        return;
    }
    if (NextIsInWay(work)) {
        STAND_AT_ONCE(work);
        fn_7F38AABC(work);
        return;
    }
    if (work->x314_ < 120) {
        if (work->x314_ % 12 == 0) {
            fn_7F379E04(work);
        }
    } else if (work->x314_ < 126) {
        work->mActs->xf4e_ = kGoesFast;
        work->mActs->mOrders = kOrderStand;
    } else {
        work->mActs->xf4e_ = kGoesFast;
    }
    if ((work->mActs->xf4e_ == kGoesRight || work->mActs->xf4e_ == kGoesLeft) && member->x2e_ > 60 && !fn_7F38C2DC(work)) {
        Control* control = work->mControl;

        if (fn_7F379734(fn_7F1328C4(control->mPlace), &control->mPosition, -400.0f) && MayRoll(work)) {
            if (work->mActs->xf4e_ == kGoesRight) {
                work->mActs->mOrders = kOrderTurnRight;
            }
            if (work->mActs->xf4e_ == kGoesLeft) {
                work->mActs->mOrders = kOrderTurnLeft;
            }
        }
    }
    if (work->mSnakeDistance <= work->mLookLength && work->x186_ != 1) {
        fn_7F38CD54(work);
    }
    if (fn_7F38C898(work)) {
        return;
    }
    if (work->mActs->xf4e_ == kGoesFast) {
        work->mActs->mWantedYaw = work->mGoal.x10_;
    } else {
        work->mActs->mWantedYaw = work->x184_;
    }
    if (fn_7F38ADF0(work)) {
        fn_7F38ECE8(work);
        return;
    }
    if (fn_7F38C898(work)) {
        return;
    }
    work->x314_++;
}

void fn_7F38ECE8(WatcherWork* work) {
    work->mStormSquad->x284_[work->x132_][work->mNumber] = kNoZone;
}

/* The last of that way. */
void fn_7F38ED10(WatcherWork* work) {
    work->mActs->mOrders = kOrderGo;
    if (work->mActs->xf4e_ != kGoesFast) {
        fn_7F38B164(work, 0);
    }
    work->mActs->mWantedYaw = work->x184_;
    if (fn_7F12D2EC(&work->mGoal, &work->mState->mAt, 80) < 0 || WallIsThere(work, work->mGoal.x10_, 0x200) || SNAKE_IS_AWAY(work)) {
        work->mActs->mOrders = kOrderStand;
        work->mActs->mSlow = 0.0f;
        fn_7F38ECE8(work);
        if (fn_7F38D31C(work)) {
            fn_7F38AB90(work);
        } else {
            fn_7F38AC58(work, 36);
        }
        return;
    }
    if (NextIsInWay(work)) {
        STAND_AT_ONCE(work);
        fn_7F38AABC(work);
        return;
    }
    work->mActs->xf52_ = work->mGoal.x10_;
    if (work->x314_ % 12 == 0) {
        fn_7F379E04(work);
    }
    work->mActs->mWantedYaw = work->x184_;
    if (fn_7F38ADF0(work)) {
        STAND_AT_ONCE(work);
        fn_7F38ECE8(work);
        return;
    }
    work->x314_++;
}

/* He goes to the zone mPlace, or to one on the way to Snake, and keeps an eye on him. */
void fn_7F38EED0(WatcherWork* work) {
    StormMember* member = work->mStorm;

    member->mFlags &= ~kMemberLow;
    work->mActs->mOrders = kOrderGo;
    work->mActs->mWantedYaw = work->mControl->mTurn.y;
    fn_7F38B164(work, 0);
    if (work->x314_ == 0) {
        if (PlaceZone(member->mPlace) == kNoZone) {
            member->mPlace = fn_7F38C304(lbl_80580B20, 2000, work);
        }
        if (member->mPlace == work->mControl->mPlace || fn_7F12D0BC(member->mPlace)) {
            STAND_AT_ONCE(work);
            fn_7F38AC58(work, 60);
            return;
        }
        PlaceZone(member->mPlace);
        fn_7F1328C4(member->mPlace);
        fn_7F12DC24(&work->mGoal, PlaceZone(member->mPlace), work->mControl->mMap);
    }
    if (work->x314_ % 12 == 0 && IsBroken(work)) {
        STAND_AT_ONCE(work);
        STEP(work, kStormFight, 0x2E);
        return;
    }
    if (fn_7F12D240(work->mState, &work->mGoal, work->mControl, work->x314_) < 0 || fn_7F379C54(work)) {
        STAND_AT_ONCE(work);
        BeginStep3D(work);
        return;
    }
    if (work->x314_ > 240
        || (PlaceZone(work->mGoal.mPlace) == PlaceZone(work->mControl->mPlace) && PlaceIsTaken(work, work->mGoal.mPlace))
        || fn_7F379D3C(work)) {
        if (fn_7F1328E4(work->mControl->mPlace, lbl_80580B20)) {
            STAND_AT_ONCE(work);
            if (work->x28c_ == 0) {
                fn_7F38AC58(work, 60);
            } else {
                STEP(work, kStormFight, 0x2E);
            }
        } else {
            fn_7F38AC58(work, 60);
        }
        return;
    }
    if (NextIsInWay(work)) {
        STAND_AT_ONCE(work);
        fn_7F38AABC(work);
        return;
    }
    if (member->mFlags & 0x10) {
        STAND_AT_ONCE(work);
        STEP(work, kStormFight, 0x2E);
        return;
    }
    if (member->mFlags & 0x800) {
        work->mActs->xf4e_ = kGoesRunning;
    } else if (work->x314_ % 12 == 0) {
        fn_7F379E04(work);
    }
    if (fn_7F3795F0(work->mControl->mMap, work->mGoal.mPlace, work->mControl->mPlace) <= 2
        && fn_7F1328E4(work->mGoal.mPlace, lbl_80580B20) && member->mFlags & 0x800
        && (work->mActs->xf4e_ == kGoesRight || work->mActs->xf4e_ == kGoesLeft) && member->x2e_ > 30 && !fn_7F38C2DC(work)) {
        Control* control = work->mControl;

        if (fn_7F379734(fn_7F1328C4(control->mPlace), &control->mPosition, -400.0f) && MayRoll(work)) {
            if (work->mActs->xf4e_ == kGoesRight) {
                work->mActs->mOrders = kOrderTurnRight;
            }
            if (work->mActs->xf4e_ == kGoesLeft) {
                work->mActs->mOrders = kOrderTurnLeft;
            }
        }
    }
    if (work->mSnakeDistance <= work->mLookLength && work->x186_ != 1 && work->mActs->mOrders == kOrderGo
        && !(work->mActs->mTraits & 0x10)) {
        fn_7F38CD54(work);
    }
    if (fn_7F38C898(work)) {
        return;
    }
    if (work->mActs->xf4e_ == kGoesFast || work->mActs->xf4e_ == kGoesRunning) {
        work->mActs->mWantedYaw = work->mGoal.x10_;
    } else {
        work->mActs->mWantedYaw = work->x184_;
    }
    if (fn_7F38C898(work)) {
        return;
    }
    work->x314_++;
}

/* He goes to his goal (fn_7F38AD38), zone by zone, */
void fn_7F38F374(WatcherWork* work) {
    work->mStorm->mFlags &= ~kMemberLow;
    work->mActs->mOrders = kOrderGo;
    work->mActs->mWantedYaw = work->mControl->mTurn.y;
    if (fn_7F12D240(work->mState, &work->mGoal, work->mControl, work->x314_) < 0 || fn_7F379C54(work)) {
        STAND_AT_ONCE(work);
        work->x30c_ = 0x38;
        work->x314_ = 0;
        return;
    }
    if (fn_7F38C898(work)) {
        return;
    }
    fn_7F38CD54(work);
    if (work->x314_ % 12 == 0) {
        fn_7F379E04(work);
    }
    if (work->mActs->xf4e_ == kGoesFast) {
        work->mActs->mWantedYaw = work->mGoal.x10_;
    } else {
        work->mActs->mWantedYaw = work->x184_;
    }
    work->x314_++;
}

/* He is there: on with x3e_ and x3f_. */
#define GOAL_REACHED(work, member)              \
    (work)->mActs->mSlow = 0.0f;                \
    (work)->mActs->mOrders = kOrderStand;       \
    FIND_GOAL(work);                            \
    if ((member)->x3e_ >= 0) {                  \
        fn_7F38AD10(work);                      \
    } else {                                    \
        (work)->x308_ = kStormGo;               \
        (work)->x30c_ = 0x2A;                   \
    }                                           \
    ClearFlag40(work);                          \
    (work)->x314_ = 0

/* and straight to it. */
void fn_7F38F488(WatcherWork* work) {
    StormMember* member = work->mStorm;

    member->mFlags &= ~kMemberLow;
    work->mActs->mOrders = kOrderGo;
    work->mActs->mWantedYaw = work->mControl->mTurn.y;
    if (work->x314_ % 30 == 0) {
        work->mState->mPlace = fn_7F1025F8(work->mControl->mMap, &work->mState->mAt, -1);
        work->mState->mPlace = fn_7F1025F8(work->mControl->mMap, &work->mState->mAt, work->mState->mPlace);
        if (fn_7F1027E8(work->mState->mPlace, work->mGoal.mPlace) > 2) {
            work->mActs->mOrders = kOrderStand;
            work->x30c_ = 0x37;
            work->x314_ = 0;
            return;
        }
    }
    if (fn_7F12D2EC(&work->mGoal, &work->mState->mAt, 75) < 0) {
        GOAL_REACHED(work, member);
        return;
    }
    if (work->x308_ == kStormPost && work->mGoal.x14_ < work->mControl->x40_ && work->mControl->mWallCount != 0) {
        GOAL_REACHED(work, member);
        return;
    }
    fn_7F38CD54(work);
    fn_7F379E04(work);
    if (work->mActs->xf4e_ == kGoesFast) {
        work->mActs->mWantedYaw = work->mGoal.x10_;
    } else {
        work->mActs->mWantedYaw = work->x184_;
    }
    work->x314_++;
}

/* A blow, one of several. */
void fn_7F38F728(WatcherWork* work) {
    StormMember* member = work->mStorm;

    work->mActs->mWantedYaw = work->mControl->mTurn.y;
    member->mFlags &= ~kMemberLow;
    if (work->x314_ == 0) {
        if (gSnakeStatus & 0x4020) {
            work->mActs->mOrders = 0x27;
        } else if (work->mActs->mTraits & 8) {
            if (Random() >> 8 & 1) {
                work->mActs->mOrders = 0x24;
            } else {
                work->mActs->mOrders = 4;
            }
        } else {
            switch (Random() >> 8 & 3) {
                case 0:
                    work->mActs->mOrders = 0x2B;
                    break;
                case 1:
                    work->mActs->mOrders = 0x2C;
                    break;
                case 2:
                    work->mActs->mOrders = 0x2D;
                    break;
                case 3:
                    work->mActs->mOrders = 0x2E;
                    break;
            }
        }
        member->x20_ = 0;
    }
    if (work->mActs->xf4c_ != 0 || work->x314_ >= 120) {
        fn_7F38A9EC(work);
        return;
    }
    work->mActs->mWantedYaw = work->x184_;
    work->x314_++;
}

/* Blows at Snake, again and again while he is near. */
void fn_7F38F8A8(WatcherWork* work) {
    StormMember* member = work->mStorm;

    member->mFlags &= ~kMemberLow;
    fn_7F12D90C(work->mState, &work->mGoal, work->mSquad);
    work->mActs->mWantedYaw = YawTo(&work->mControl->mPosition, &gSnakePosition);
    if (work->x314_ == 0) {
        work->mActs->mOrders = 0x27;
        member->x20_ = 0;
    }
    if (gSnakeStatus & 0x2000 && work->mSnakeDistance < 2500) {
        work->mActs->mOrders = 0x20;
    }
    if (work->mActs->xf4c_ != 0) {
        Vec4 at;
        Vec4 from;

        from = work->mState->mAt;
        at = gSnakePosition;
        at.y += 1200.0f;
        VecDistance(&at, &from);
        if (IsNearSnake(work)) {
            work->x314_ = 0;
            work->mActs->mOrders = 0x27;
        } else {
            STEP(work, kStormGo, 0x2A);
        }
        return;
    }
    work->x314_++;
}

/* He loads his gun. */
void fn_7F38FA40(WatcherWork* work) {
    StormMember* member = work->mStorm;

    work->mActs->mWantedYaw = work->mControl->mTurn.y;
    if (work->mStormSquad->x228_ == 0 && member->mWalk > work->mStormSquad->x22c_ + 2000) {
        work->mActs->xf4c_ = 1;
    }
    if (work->mActs->mTraits & 0x10) {
        member->mFlags &= ~kMemberLow;
        work->mActs->mOrders = kOrderLoad;
    } else if (member->mFlags & kMemberLow) {
        work->mActs->mOrders = kOrderLoadLow;
    } else {
        work->mActs->mOrders = kOrderLoad;
    }
    if (work->mActs->xf4c_ != 0) {
        if (member->mFlags & 0x10 && work->x186_ >= 1) {
            work->mActs->xf4e_ = kGoesAiming;
            fn_7F379E04(work);
            if ((work->mActs->xf4e_ == kGoesRight || work->mActs->xf4e_ == kGoesLeft) && !fn_7F38BC34(work, 1, 0x80)) {
                fn_7F38AB2C(work, work->mActs->xf4e_);
                return;
            }
        }
        fn_7F38AABC(work);
        return;
    }
    if (lbl_80571118 >= 0 && member->x2e_ > work->mStormSquad->x21d_) {
        fn_7F38ADF8(work);
        return;
    }
    if (fn_7F16E37C() & 1 && !SNAKE_IS_AWAY(work)) {
        work->mActs->mWantedYaw = work->x184_;
    } else if (fn_7F16E37C() & 2) {
        work->mActs->mWantedYaw = work->x194_.x18_;
    }
    work->x314_++;
}

/* A step or a roll to the side, out of Snake's aim. */
void fn_7F38FC30(WatcherWork* work) {
    StormMember* member = work->mStorm;
    s32 blocked = 0;

    work->mActs->mWantedYaw = work->mControl->mTurn.y;
    member->mFlags |= kMemberLow;
    if (work->x314_ == 0) {
        if (member->mOrder != 0 || fn_7F38C2DC(work)) {
            blocked = 0xF;
        }
        if (SnakeIsRight(work)) {
            if (blocked & 8 || blocked & 2) {
                work->mActs->mOrders = kOrderStepRight;
            } else if (MayRoll(work)) {
                work->mActs->mOrders = kOrderTurnRight;
            } else {
                work->mActs->mOrders = kOrderStepRight;
            }
        } else {
            if (blocked & 4 || blocked & 1) {
                work->mActs->mOrders = kOrderStepLeft;
            } else if (MayRoll(work)) {
                work->mActs->mOrders = kOrderTurnLeft;
            } else {
                work->mActs->mOrders = kOrderStepLeft;
            }
        }
        work->mControl->mTurn.y = work->x184_;
        if (member->mFlags & 0x10) {
            if (work->mActs->mOrders == kOrderStepRight) {
                fn_7F38AB2C(work, kGoesRight);
                return;
            }
            if (work->mActs->mOrders == kOrderStepLeft) {
                fn_7F38AB2C(work, kGoesLeft);
                return;
            }
        }
    }
    if (work->mActs->xf4c_ != 0) {
        work->mActs->mOrders = -1;
        work->mActs->mWantedYaw = -1;
        fn_7F38A9EC(work);
        return;
    }
    work->mActs->mWantedYaw = work->x184_;
    work->x314_++;
}

/* He goes sideways round Snake and shoots. */
void fn_7F38FDE0(WatcherWork* work) {
    StormMember* member = work->mStorm;

    member->mFlags &= ~kMemberLow;
    work->mActs->mWantedYaw = work->mControl->mTurn.y;
    fn_7F38B164(work, 0);
    work->mActs->xf52_ = work->mGoal.x10_;
    work->mActs->mOrders = kOrderGo;
    fn_7F379E04(work);
    if (work->x314_ % 12 == 0) {
        s32 sides = fn_7F38B8D4(work, 500.0f);

        sides |= fn_7F38B434(work);
        switch (work->mActs->xf4e_) {
            case kGoesRight:
                if (sides & kSideRight) {
                    fn_7F38AABC(work);
                    return;
                }
                break;
            case kGoesLeft:
                if (sides & kSideLeft) {
                    fn_7F38AABC(work);
                    return;
                }
                break;
        }
    }
    if (!(work->mActs->mTraits & 8) && work->x314_ % 12 == 0 && member->x2e_ > work->mStormSquad->x21d_) {
        s32 sides = fn_7F38B618(work, 1000.0f);

        if (sides & kSideRight) {
            work->mActs->xf4e_ = kGoesRight;
        } else if (sides & kSideLeft) {
            work->mActs->xf4e_ = kGoesLeft;
        }
        work->x314_ = 1;
        member->x2e_ = 0;
    }
    if (work->x314_ > 120 - member->mOrder * 30) {
        work->mActs->mOrders = 0;
        work->mActs->mWantedYaw = -1;
        fn_7F38AABC(work);
        return;
    }
    fn_7F38CD54(work);
    work->mActs->mWantedYaw = work->x184_;
    if (!(work->mActs->mTraits & 8) && !(work->mActs->mTraits & 0x10) && member->mFlags & 0x10
        && (work->mActs->xf4e_ == kGoesRight || work->mActs->xf4e_ == kGoesLeft)) {
        fn_7F38AB2C(work, work->mActs->xf4e_);
        return;
    }
    work->x314_++;
}
