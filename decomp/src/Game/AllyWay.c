#include "Engine/Vector.h"
#include "Game/AllyWay.h"
#include "Game/Ground.h"
#include "Game/Spots.h"

/* Finding the way to a point, from one place of the map to the next. */

void fn_7F056DE8(AllyWay* way, s32* map, const Vec4* at) {
    way->mHere = fn_7F1025F8(*map, at, -1);
    way->mGoal = -1;
    way->mGoalBefore = -1;
    way->mNext = way->mHere;
    way->mNextPoint = lbl_7F493220;
    way->mTarget = lbl_7F493220;
}

void fn_7F056E80(AllyWay* way, s32* map, Vec4* to) {
    way->mGoal = fn_7F1025F8(*map, to, -1);
    way->mTarget = *to;
    way->mGoalBefore = -1;
}

void fn_7F056EE8(AllyWay* way) {
    way->mGoal = lbl_80580B20;
    way->mTarget = gSnakePosition;
}

f32 fn_7F056F20(AllyWay* way, Vec4* at) {
    Vec4 from = *at;
    Vec4 left;

    from.y = way->mTarget.y;
    VecSubtract(&way->mTarget, &from, &left);
    return VecLength(&left);
}

s32 fn_7F056F80(AllyWay* way, Control* control) {
    Vec4 left;
    s32 far;
    s32 next;
    s32 here;
    s32 goal;

    here = way->mHere;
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
        next = fn_7F1029CC(here, goal, &control->mPosition);
        here = PlaceZone(next);
        at = ZoneAt(PlaceMap(next), here);
        way->mNextPoint.x = at->x;
        way->mNextPoint.y = at->y;
        way->mNextPoint.z = at->z;
        way->mNext = fn_7F0337D4(PlaceMapBit(next), next, next);
    }
    VecSubtract(&way->mNextPoint, &control->mPosition, &left);
    control->mTurn.y = VecYaw(&left);
    return 0;
}
