#include "Engine/Vector.h"
#include "Game/Control.h"
#include "Game/Ground.h"
#include "Game/Map.h"
#include "Game/Route.h"
#include "Sdk/MTX.h"

s32 RouteUpdate(Route* self, RoutePoint* to, s32 range) {
    if (to->mPlace == self->mControl->mPlace) {
        self->mLength = 0;
        return RouteArrive(self, to, range);
    }
    RouteFollow(self, to);
    return 0;
}

s32 RouteArrive(Route* self, RoutePoint* to, s32 range) {
    const Vec4* goal = &to->mPosition;
    const Vec4* from = &self->mControl->mPosition;
    Vec4 way;
    f32 x, z;

    x = goal->x - from->x;
    way.x = x;
    z = goal->z - from->z;
    way.z = z;
    self->mDirection = VecYaw(&way);
    if ((s32)x > -range && (s32)x < range && (s32)z > -range && (s32)z < range) {
        return -1;
    }
    return 0;
}

void RouteFollow(Route* self, const RoutePoint* to) {
    s32 here, goal, reached;
    Vec4 at, way;

    goal = to->mPlace;
    at.x = self->mControl->mPosition.x;
    at.y = self->mControl->mGround;
    at.z = self->mControl->mPosition.z;
    here = fn_7F1025F8(self->mControl->mMap, &at, self->mControl->mPlace);
    reached = fn_7F1027E8(here, self->mNext);
    if (goal != self->mGoal || reached <= 0) {
        self->mGoal = goal;
        if (self->mControl->mMap == MapBitAgain(PlaceMap(to->mPlace))
            && fn_7F10377C(self->mControl->mMap, &at, to->mPlace & 0xFF)) {
            self->mTarget = to->mPosition;
            self->mNext = goal;
            PSVEC4Subtract(&self->mTarget, &at, &way);
            self->mDirection = VecYaw(&way);
            self->mLength = 0;
            return;
        } else {
            s32 next = fn_7F1029CC(here, goal, &at);
            MapZone* on = ZoneAt(PlaceMap(next), PlaceZone(next));

            self->mTarget.x = on->x;
            self->mTarget.y = on->y;
            self->mTarget.z = on->z;
            self->mNext = next;
            self->mLength = fn_7F103AB8(here, goal);
        }
    }
    PSVEC4Subtract(&self->mTarget, &at, &way);
    self->mDirection = VecYaw(&way);
}

void RoutePointSet(RoutePoint* point, const Vec4* at, s32 r5) {
    s32 zone;
    s32 map = fn_7F103FC0(0, at, &zone);

    point->mPosition = *at;
    point->mPlace = PlaceMake(MapNumber(map), zone, zone);
}

void RouteInit(Route* self, struct Control* control) {
    self->mControl = control;
    self->mGoal = -1;
}
