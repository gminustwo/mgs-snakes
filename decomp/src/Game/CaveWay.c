#include "Engine/Vector.h"
#include "Game/CaveWay.h"
#include "Game/Ground.h"
#include "Game/Spots.h"

/* Finding the way to a point, from one place of the map to the next. */

void CaveWayBegin(CaveWay* way, s32 map, const Vec4* at) {
    way->mHere = fn_7F1025F8(map, at, -1);
    way->mGoal = -1;
    way->mGoalBefore = -1;
    way->mNext = way->mHere;
    way->mNextPoint = lbl_7F493220;
    way->mTarget = lbl_7F493220;
}

void CaveWaySetGoal(CaveWay* way, s32 map, Vec4 to) {
    way->mGoal = fn_7F1025F8(map, &to, -1);
    way->mTarget = to;
    way->mGoalBefore = -1;
}

void CaveWaySetGoalSnake(CaveWay* way) {
    way->mGoal = lbl_80580B20;
    way->mTarget = gSnakePosition;
}

s32 CaveWayLeft(CaveWay* way, Vec4* at) {
    Vec4 from = *at;
    Vec4 left;

    from.y = way->mTarget.y;
    VecSubtract(&way->mTarget, &from, &left);
    return VecLength(&left);
}

s32 CaveWayIsNear(CaveWay* way, Vec4* at, s32 range) {
    return CaveWayLeft(way, at) < range ? 1 : 0;
}

s32 CaveWayTurn(CaveWay* way, Control* control) {
    Vec4 left;
    s32 here;
    s32 map;
    s32 next;
    s32 place;
    s32 goal;
    s32 far;

    here = way->mHere;
    map = control->mMap;
    next = way->mGoalBefore;
    goal = way->mGoal;
    far = fn_7F1027E8(here, way->mNext);
    if (goal != next || far <= 0) {
        MapZone* at;

        way->mGoalBefore = goal;
        if (fn_7F1027E8(here, goal) <= 1) {
            way->mNextPoint = way->mTarget;
            way->mNext = goal;
            VecSubtract(&way->mTarget, &control->mPosition, &left);
            control->mTurn.y = VecYaw(&left);
            return -1;
        }
        place = fn_7F1029CC(here, goal, &control->mPosition);
        at = ZoneAt(PlaceMap(place), PlaceZone(place));
        way->mNextPoint.x = at->x;
        way->mNextPoint.y = at->y;
        way->mNextPoint.z = at->z;
        way->mNext = fn_7F0337D4(map, place, place);
    }
    VecSubtract(&way->mNextPoint, &control->mPosition, &left);
    control->mTurn.y = VecYaw(&left);
    return 0;
}
