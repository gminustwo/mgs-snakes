#include "Game/Watcher.h"
#include "Game/Ground.h"
#include "Game/Map.h"
#include "Game/Spots.h"

/* Where a guard goes: the points of his patrol, the squad's, zones, or any place. */

void fn_7F12D6DC(WatcherWay* way) {
    s32 next = way->mNow + 1;

    if (next >= way->mCount) {
        next = fn_7F170398() & 0x20000 ? way->mCount - 1 : 0;
    }
    way->mNow = next;
}

void fn_7F12D748(WatcherWay* way, WatcherPoint* to) {
    fn_7F12D6DC(way);
    to->mAt = way->mPoints[way->mNow];
    to->mMap = way->mMaps[way->mNow];
    to->mPlace = fn_7F1025F8(to->mMap, &to->mAt, -1);
}

void fn_7F12D7D4(WatcherWay* way, WatcherPoint* to) {
    if (way->mNow >= way->mCount) {
        way->mNow = way->mCount - 1;
    }
    to->mAt = way->mPoints[way->mNow];
    to->mMap = way->mMaps[way->mNow];
    to->mPlace = fn_7F1025F8(to->mMap, &to->mAt, -1);
}

s32 fn_7F12D878(WatcherWay* way, WatcherPoint* to, s32 number) {
    to->mAt = way->mPoints[number];
    to->mMap = way->mMaps[number];
    to->mPlace = fn_7F1025F8(to->mMap, &to->mAt, -1);
    number++;
    if (number >= way->mCount) {
        number = 0;
    }
    return number;
}

void fn_7F12D90C(WatcherState* state, WatcherPoint* to, WatcherSquad* squad) {
    to->mPlace = squad->mPlace;
    to->mAt = squad->mAt;
    to->mMap = squad->mMap;
}

void fn_7F12D940(WatcherWay* way, s32 r4, WatcherPoint* to, const Vec4* at) {
    way->mNow = fn_7F12D5BC(way, at, way->mNow, 1000);
    to->mAt = way->mPoints[way->mNow];
    to->mMap = way->mMaps[way->mNow];
    to->mPlace = fn_7F1025F8(to->mMap, &to->mAt, -1);
}

void fn_7F12D9E0(WatcherPoint* to, const Vec4* at, s32 map) {
    to->mAt = *at;
    to->mPlace = fn_7F1025F8(map, at, -1);
    to->mMap = map;
}

void fn_7F12DA40(WatcherWork* work, WatcherPoint* to) {
    Vec4 at;
    s32 map;

    if (work->mSquadPoint >= 0) {
        work->mSquadPoint = work->mSquad->mNextPoint;
        at = work->mSquad->mPoints[work->mSquadPoint];
        map = work->mSquad->mPointMaps[work->mSquadPoint];
    } else if (work->mOwnGoalMap != -1) {
        at = work->mOwnGoal;
        map = work->mOwnGoalMap;
    } else {
        fn_7F16F958(&at, &map);
    }
    fn_7F12D9E0(to, &at, map);
}

void fn_7F12DB14(const WatcherThing* thing, WatcherPoint* to) {
    to->mAt = *thing->mAt;
    to->mPlace = *thing->mPlace;
    to->mMap = *thing->mMap;
}

void fn_7F12DB54(WatcherPoint* to, const Vec4* at, s32 map) {
    to->mAt = *at;
    to->mPlace = fn_7F1025F8(map, &to->mAt, -1);
    to->mMap = map;
}

/* A point of a map's route. */
void fn_7F12DBB8(WatcherPoint* to, s32 route, s32 map) {
    MapRoutePoint* point = fn_7F16CEF4(map, route, 0);

    to->mAt.x = point->x;
    to->mAt.y = point->y;
    to->mAt.z = point->z;
    to->mMap = MapBit(point->mMap);
    to->mPlace = fn_7F1025F8(to->mMap, &to->mAt, -1);
}

void fn_7F12DC24(WatcherPoint* to, s32 zone, s32 map) {
    MapZone* at = fn_7F033764(map, zone);

    to->mAt.x = at->x;
    to->mAt.y = at->y;
    to->mAt.z = at->z;
    to->mPlace = fn_7F0337D4(map, zone, zone);
    to->mMap = map;
}

void fn_7F12DC8C(WatcherPoint* to, s32 place) {
    MapZone* at = PlaceZoneAt(place);

    to->mAt.x = at->x;
    to->mAt.y = at->y;
    to->mAt.z = at->z;
    to->mPlace = place;
    to->mMap = MapBitAgain(PlaceMap(place));
}

void fn_7F12DCEC(WatcherPoint* to, s32 zone, s32 map) {
    s32 free, i, next;
    MapZone* at;
    s32 place;

    next = fn_7F0337D4(map, zone, zone);
    at = fn_7F033764(map, zone);
    place = next;
    free = -1;
    for (i = 0; i < 4; i++) {
        next = at->mSeenFrom[i];
        if (next != 0xFF) {
            s32 there = fn_7F0337D4(map, next, next);

            if (ZoneDoorOnWay(place, there) == NULL) {
                free = next;
            }
        }
    }
    if (free >= 0) {
        fn_7F12DC24(to, free, map);
    } else {
        fn_7F12DC24(to, zone, map);
    }
}

void fn_7F12DDC0(WatcherPoint* to, const Vec4* at, s32 place) {
    to->mAt = *at;
    to->mPlace = place;
    to->mMap = PlaceMapBit(place);
}
