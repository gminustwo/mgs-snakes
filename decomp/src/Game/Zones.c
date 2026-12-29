#include "Engine/Memory.h"
#include "Engine/ObjectDraw.h"
#include "Engine/Transform.h"
#include "Engine/Vector.h"
#include "Game/Ground.h"
#include "Game/Map.h"
#include "Game/MapLoad.h"
#include "Game/Walls.h"
#include "Runtime/String.h"
#include "Sdk/MTX.h"

/* The zones of the maps' grounds: which one a point is in, and the way from one to another. Within a map a table says how far it is
   from each zone to each other; the way always goes on to the neighbor that is nearest to the goal. Between maps the gates are tried one
   after the other. */

enum {
    kZoneNone = 0xFF,
    kZoneNeighbors = 6,
    kZoneLow = 0x20,                /* MapZone.mFlags */
    kZoneGate = 0x8000,
    kGateMap = 5,                   /* where mNextFlags has the number of a gate's other map, and mNext the zone there */
    kWayMaps = 31,
    kNoWay = 100000,
    kShutLength = 256               /* added for a neighbor that can't be reached: the last choice */
};

#define kFar 3.40282e38f

/* Who looks for a way: which table of lengths counts, and which of mNextFlags shuts a neighbor. */
enum { kWalkerAny, kWalker1, kWalker2, kWalkerBoth };


static s32 sWalker;                 /* 8056B4D0  kWalker... */
static s32 sLength;                 /* 8056B4D4  of the way walked so far */
static s32 sWayZones[kWayMaps];     /* 8056B4D8  the shortest way: through which zone each map is entered, */
static s32 sWayMaps[kWayMaps];      /* 8056B554  and the maps */
static s32 sZones[kWayMaps];        /* 8056B5D0  the same for the way that is being tried */
static s32 sMaps[kWayMaps];         /* 8056B64C */
static s32 sDepth;                  /* 8056B6C8  maps on it, without the last */
static s32 sWayDepth;               /* 8056B6CC */
static s32 sShortest;               /* 8056B6D0 */


s32 fn_7F102C58(s32 from, s32 to);                                  /* finds the shortest way between two maps, returns its length */
s32 fn_7F102D1C(s32 map, s32 zone);                                 /* the place on the other side of a gate, -1: it is none */

static s32 LinkIsShut(s32 walker, s32 flags) {
    if (walker == kWalkerAny) {
        return 0;
    }
    if (walker == kWalker1) {
        return (flags & 2) >> 1;
    }
    if (walker == kWalker2) {
        return (flags & 4) >> 2;
    }
    if (walker == kWalkerBoth) {
        return (flags & 6) != 0;
    }
    return 0;
}

/* 1: this neighbor is shut for who looks for a way now */
s32 fn_7F101B2C(s32 flags) {
    return LinkIsShut(sWalker, flags);
}

void ZonesSetWalker(s32 flags) {
    if (flags == 6) {
        sWalker = kWalkerBoth;
        return;
    }
    if (flags & 2) {
        sWalker = kWalker1;
        return;
    }
    if (flags & 4) {
        sWalker = kWalker2;
        return;
    }
    sWalker = kWalkerAny;
}

void ZonesResetWalker(s32 flags) {
    sWalker = kWalkerAny;
}

/* The tables hold each pair once: (0, 1), (0, 2), ..., (1, 2), ... */
static u16 PairLength(u16* lengths, u32 from, u32 to, u32 count) {
    s32 a = from;
    s32 b = to;
    s32 index;

    if (b < a) {
        s32 other = b;

        b = a;
        a = other;
    } else if (a == b) {
        return 0;
    }
    a = a * ((s32)count * 2 - a - 3) / 2;
    index = a - 1;
    index = b + index;
    return lengths[index];
}

/* How far a point is outside of a zone, along the axes; the limit if it is farther. */
static f32 ZoneDistance(MapZone* zone, const Vec4* at, f32 limit) {
    f32 length = 0.0f;
    f32 away, above, below;

    away = at->x - zone->x;
    if (away < 0.0f) {
        away = -away;
    }
    away -= zone->mHalfX;
    if (away > 0.0f) {
        length += away;
    }
    if (length > limit) {
        return limit;
    }
    away = at->z - zone->z;
    if (away < 0.0f) {
        away = -away;
    }
    away -= zone->mHalfZ;
    if (away > 0.0f) {
        length += away;
    }
    if (length > limit) {
        return limit;
    }
    away = at->y - zone->y;
    if (zone->mFlags & kZoneLow) {
        above = 500.0f;
        below = -10.0f;
    } else {
        above = 2000.0f;
        below = -1000.0f;
    }
    if (away < 0.0f) {
        if (away < below) {
            length -= away;
        }
    } else if (away >= above) {
        length += away;
    }
    return length;
}

static s32 ZoneHolds(MapZone* zone, const Vec4* at) {
    f32 above;
    f32 below;
    f32 height;
    f32 middle;
    f32 half;

    if (zone->mFlags & kZoneLow) {
        above = 500.0f;
        below = -10.0f;
    } else {
        above = 2000.0f;
        below = -1000.0f;
    }
    height = at->y - zone->y;
    if (height < below || height >= above) {
        return 0;
    }
    middle = zone->x;
    half = zone->mHalfX;
    if (at->x < middle - half || at->x > middle + half) {
        return 0;
    }
    middle = zone->z;
    half = zone->mHalfZ;
    if (at->z < middle - half || at->z > middle + half) {
        return 0;
    }
    return 1;
}

/* 1: on each axis the point is not beyond both on the same side */
static s32 ZonesHold(MapZone* zone, MapZone* other, const Vec4* at) {
    s32 isLow1 = zone->mFlags & kZoneLow;
    s32 isLow2;
    f32 x = at->y;
    f32 middle1 = zone->y;
    f32 middle2 = other->y;
    f32 half1, half2;

    half1 = -1000.0f;
    if (isLow1) {
        half1 = -10.0f;
    }
    isLow2 = other->mFlags & kZoneLow;
    half2 = -1000.0f;
    if (isLow2) {
        half2 = -10.0f;
    }
    if (x < middle1 + half1 && x < middle2 + half2) {
        return 0;
    }
    half1 = 2000.0f;
    if (isLow1) {
        half1 = 500.0f;
    }
    half2 = 2000.0f;
    if (isLow2) {
        half2 = 500.0f;
    }
    if (x > middle1 + half1 && x > middle2 + half2) {
        return 0;
    }
    middle1 = zone->x;
    half1 = zone->mHalfX;
    middle2 = other->x;
    half2 = other->mHalfX;
    x = at->x;
    if (x < middle1 - half1 && x < middle2 - half2) {
        return 0;
    }
    if (x > middle1 + half1 && x > middle2 + half2) {
        return 0;
    }
    middle1 = zone->z;
    half1 = zone->mHalfZ;
    middle2 = other->z;
    half2 = other->mHalfZ;
    x = at->z;
    if (x < middle1 - half1 && x < middle2 - half2) {
        return 0;
    }
    if (x > middle1 + half1 && x > middle2 + half2) {
        return 0;
    }
    return 1;
}

static MapZone* GroundZone(Ground* ground, s32 zone);
static s32 GateZone(MapZone* gate);
static s32 GateMap(MapZone* gate);

/* The neighbor a point is in, -1: none. */
static s32 NeighborAt(Ground* ground, MapZone* zone, const Vec4* at) {
    MapZone* zones = ground->mZones;
    u8* next = zone->mNext;
    s32 i;

    for (i = kZoneNeighbors; i > 0; i--) {
        s32 number = *next++;

        if (number == kZoneNone) {
            break;
        }
        if (ZoneHolds(&zones[number], at)) {
            return number;
        }
    }
    return -1;
}

/* The nearest neighbor of those that a point is on the way to, -1: none. */
static s32 NeighborNear(Ground* ground, MapZone* zone, const Vec4* at) {
    MapZone* neighbor;
    MapZone* zones = ground->mZones;
    u8* next = zone->mNext;
    s32 i;
    f32 nearest = kFar;
    s32 number;
    s32 found = -1;

    for (i = kZoneNeighbors; i > 0; i--) {

        number = *next++;
        if (number == kZoneNone) {
            break;
        }
        neighbor = &zones[number];
        if (ZonesHold(zone, neighbor, at)) {
            f32 length;

            length = ZoneDistance(neighbor, at, nearest);
            if (length < nearest) {
                nearest = length;
                found = number;
            }
        }
    }
    return found;
}

/* -1: there are none */
static s32 ZoneNearest(Ground* ground, const Vec4* at) {
    MapZone* zone = ground->mZones;
    s32 left;
    f32 nearest = kFar;
    s32 found = -1;

    for (left = ground->mZoneCount; left > 0; left--) {
        f32 length = ZoneDistance(zone, at, nearest);

        if (length < nearest) {
            nearest = length;
            found = left;
        }
        zone++;
    }
    if (found < 0) {
        return -1;
    }
    return ground->mZoneCount - found;
}

static s32 ZonesTouch(Ground* ground, s32 zone, s32 other) {
    u8* next = ground->mZones[zone].mNext;
    s32 i;

    for (i = 0; i < kZoneNeighbors; i++) {
        s32 number = *next++;

        if (number == kZoneNone) {
            break;
        }
        if (number == other) {
            return 1;
        }
    }
    return 0;
}

static s32 ZonesLength(Ground* ground, s32 from, s32 to) {
    if (from == kZoneNone || to == kZoneNone) {
        return kZoneNone;
    }
    return PairLength(ground->mLengths[sWalker], from, to, ground->mZoneCount);
}

/* returns how many there are */
static s32 ZoneNeighbors(Ground* ground, s32 zone, s32* out) {
    u8* next = ground->mZones[zone].mNext;
    s32 i;

    for (i = 0; i < kZoneNeighbors; i++) {
        s32 number = next[i];

        out[i] = number;
        if (number == kZoneNone) {
            break;
        }
    }
    return i;
}

/* the next zone on the way in a map */
static s32 ZoneToward(Ground* ground, s32 from, s32 to) {
    s32 i;
    s32 number;
    s32 length;
    s32 count;
    u8* next;
    s32 nearest;
    s32 best;

    if (from == to) {
        return from;
    }
    nearest = 0xFF;
    count = ground->mZoneCount;
    next = ground->mZones[from].mNext;
    best = from;
    for (i = kZoneNeighbors; i > 0; i--) {

        number = *next++;
        if (number == kZoneNone) {
            break;
        }
        length = PairLength(ground->mLengths[sWalker], number, to, count);
        if (LinkIsShut(sWalker, ground->mZones[from].mNextFlags[kZoneNeighbors - i])) {
            length += kShutLength;
        }
        if (length < nearest) {
            nearest = length;
            best = number;
        }
    }
    return best;
}

/* Tries every gate, and every gate behind it, for a shorter way. */
static void WayTry(Maps* maps, s32 from, s32 to, s32 length) {
    s32 goal;
    s32 otherMap;
    s32 zone;
    s32 through;
    s32 i;
    s32 place;
    s32 k;
    s32 toMap;
    s32 here;
    ZoneGate* gate;
    MapZone* at;
    s32 map;
    Ground* ground;

    map = PlaceMap(from);
    zone = PlaceZone(from);
    toMap = PlaceMap(to);
    goal = PlaceZone(to);
    ground = &maps->mGrounds[map];
    if (map == toMap) {
        length += PairLength(ground->mLengths[sWalker], zone, goal, ground->mZoneCount);
        if (length < sShortest) {
            sWayDepth = sDepth;
            sShortest = length;
            sMaps[sDepth + 1] = toMap;
            sZones[sDepth + 1] = goal;
            memcpy(sWayMaps, sMaps, (sDepth + 2) * sizeof(s32));
            memcpy(sWayZones, sZones, (sDepth + 2) * sizeof(s32));
        }
    } else if (sDepth + 1 < maps->mWays->mGroundCount && (u32)ground->mGateCount != 0) {
        here = zone;
        gate = ground->mGates;
        for (i = 0; i < ground->mGateCount; i++, gate++) {
            through = gate->mZone;
            at = &ground->mZones[through];
            /* the length stays longer for the gates after it, too */
            if (at->mFlags & 1) {
                length += 2550;
            }
            otherMap = at->mNextFlags[kGateMap];
            k = 0;
            while (k < sDepth + 1) {
                if (otherMap == sMaps[k++]) {
                    goto next;
                }
            }
            /* from here on "goal" is the length to that gate */
            goal = length + PairLength(ground->mLengths[sWalker], here, through, ground->mZoneCount);
            if (goal <= sShortest) {
                sDepth++;
                sMaps[sDepth] = map;
                sZones[sDepth] = through;
                place = PlaceMake(otherMap, at->mNext[kGateMap], at->mNext[kGateMap]);
                WayTry(maps, place, to, goal);
                sDepth--;
            }
next:;
        }
    }
}

s32 fn_7F1025F8(u32 map, const Vec4* at, s32 place) {
    MapZone* at2;
    s32 found;
    MapZone* at1;
    s32 zone1;
    Ground* ground;
    s32 zone2;
    s32 number;

    ground = fn_7F03379C(map);
    number = MapNumber(map);
    found = PlaceMap(place);
    zone1 = PlaceZone(place);
    zone2 = fn_7F0F7714(place);
    if (number != found) {
        zone1 = kZoneNone;
        zone2 = kZoneNone;
    }
    if (zone2 == kZoneNone) {
        zone2 = zone1;
    }
    if (zone1 == zone2) {
        if (zone1 != kZoneNone) {
            at1 = GroundZone(ground, zone1);
            if (ZoneHolds(at1, at)) {
                goto done;
            }
            zone2 = NeighborNear(ground, at1, at);
            if (zone2 >= 0 && ZoneHolds(GroundZone(ground, zone2), at)) {
                zone1 = zone2;
                goto done;
            }
        }
    } else {
        at1 = GroundZone(ground, zone1);
        if (ZoneHolds(at1, at)) {
            zone2 = zone1;
            goto done;
        }
        at2 = GroundZone(ground, zone2);
        if (ZoneHolds(at2, at)) {
            zone1 = zone2;
            goto done;
        }
        if ((found = NeighborAt(ground, at1, at)) >= 0 || (found = NeighborAt(ground, at2, at)) >= 0) {
            zone2 = found;
            zone1 = found;
            goto done;
        }
    }
    zone1 = ZoneNearest(ground, at);
    if (zone1 >= 0) {
        if (ZoneHolds(GroundZone(ground, zone1), at)) {
            zone2 = zone1;
        } else {
            zone2 = kZoneNone;
        }
    } else {
        zone2 = kZoneNone;
        zone1 = kZoneNone;
    }
done:
    return PlaceMake(number, zone1, zone2);
}

static MapZone* GroundZone(Ground* ground, s32 zone) {
    return &ground->mZones[zone];
}

s32 fn_7F1027E8(s32 place, s32 next) {
    s32 map = PlaceMap(place);
    ZoneGate* gate;
    Ground* grounds;
    s32 zone1 = PlaceZone(place);
    s32 zone2 = fn_7F0F7714(place);
    s32 nextMap = PlaceMap(next);
    MapZone* zone;
    s32 next1 = PlaceZone(next);
    s32 next2 = fn_7F0F7714(next);

    if (zone2 == kZoneNone) {
        zone2 = zone1;
    }
    if (next2 == kZoneNone) {
        next2 = next1;
    }
    grounds = fn_7F039A44()->mGrounds;
    if (map != nextMap) {
        s32 i;
        Ground* ground;

        if (zone1 != zone2 || next1 != next2) {
            return 3;
        }
        ground = &grounds[map];
        gate = ground->mGates;
        for (i = 0; i < ground->mGateCount; i++, gate++) {
            if ((s8)gate->mZone == zone1) {

                zone = &ground->mZones[zone1];
                if (nextMap == zone->mNextFlags[kGateMap] && zone->mNext[kGateMap] == next1) {
                    return 2;
                }
            }
        }
        return 3;
    }
    if (zone1 == zone2) {
        if (next1 == next2) {
            if (zone1 == next1) {
                return 0;
            }
            if (ZonesTouch(&grounds[map], zone1, next1)) {
                return 2;
            }
        } else if (zone1 == next1 || zone1 == next2) {
            return 1;
        }
    } else if (next1 == next2) {
        if (zone1 == next1 || zone2 == next1) {
            return 1;
        }
    } else {
        if (zone1 == next1 && zone2 == next2) {
            return 0;
        }
        if (zone1 == next1 || zone1 == next2 || zone2 == next1 || zone2 == next2) {
            return 2;
        }
    }
    return 3;
}

s32 fn_7F1029CC(s32 from, s32 to, const Vec4* at) {
    Ground* grounds = fn_7F039A44()->mGrounds;
    s32 zone2;
    s32 zone1;
    Ground* ground;
    s32 next;
    s32 length2;
    s32 to2;
    s32 map = PlaceMap(from);
    s32 length1;
    s32 to1;
    s32 other1;
    s32 other2;

    zone1 = PlaceMap(to);
    if (map != zone1) {
        fn_7F102C58(from, to);
        to = PlaceMake(sWayMaps[1], sWayZones[1], sWayZones[1]);
        if (to == from) {
            return fn_7F102D1C(MapBit(map), PlaceZone(from));
        }
    }
    zone1 = PlaceZone(from);
    zone2 = fn_7F0F7714(from);
    to1 = PlaceZone(to);
    to2 = fn_7F0F7714(to);
    if (zone2 == kZoneNone) {
        return PlaceMake(map, zone1, zone1);
    }
    ground = &grounds[map];
    if (zone1 == zone2) {
        if (zone1 == to1 || zone1 == to2) {
            return PlaceMake(map, zone1, zone1);
        }
        if (to2 != to1 && to1 != kZoneNone) {
            other1 = ZonesLength(ground, zone1, to1);
            if (ZonesLength(ground, zone1, to2) < other1) {
                to1 = to2;
            }
        }
        next = ZoneToward(ground, zone1, to1);
        return PlaceMake(map, next, next);
    }
    length1 = ZonesLength(ground, zone1, to1);
    length2 = ZonesLength(ground, zone2, to1);
    if (to1 != to2 && to2 != kZoneNone) {
        other1 = ZonesLength(ground, zone1, to2);
        other2 = ZonesLength(ground, zone2, to2);
        if (other1 < length1) {
            length1 = other1;
        }
        if (other2 < length2) {
            length2 = other2;
        }
    }
    if (length1 == length2) {
        length1 = ZoneDistance(GroundZone(ground, zone1), at, 2130706432.0f);
        length2 = ZoneDistance(GroundZone(ground, zone2), at, 2130706432.0f);
    }
    if (length2 < length1) {
        zone1 = zone2;
    }
    return PlaceMake(map, zone1, zone1);
}

s32 fn_7F102C58(s32 from, s32 to) {
    sShortest = kNoWay;
    sWayDepth = 16;
    sDepth = 0;
    sMaps[sDepth] = PlaceMap(from);
    sZones[sDepth] = PlaceZone(from);
    WayTry(fn_7F039A44(), from, to, sDepth);
    return sShortest;
}

s32 fn_7F102D1C(s32 map, s32 zone) {
    MapZone* gate = fn_7F033764(map, zone);
    s32 other;

    if (!(gate->mFlags & kZoneGate)) {
        return -1;
    }
    other = GateMap(gate);
    zone = GateZone(gate);
    return PlaceMake(other, zone, zone);
}

static s32 GateZone(MapZone* gate) {
    return gate->mNext[kGateMap];
}

static s32 GateMap(MapZone* gate) {
    return gate->mNextFlags[kGateMap];
}

s32 fn_7F102D94(s32 map, s32 from, s32 to) {
    s32 i;
    Ground* ground;
    s32 count;
    s32 best;
    s32 nearest;
    MapZone* zone;

    if (from == to) {
        return from;
    }
    ground = fn_7F03379C(map);
    count = ground->mZoneCount;
    best = from;
    nearest = 0xFF;
    zone = &ground->mZones[from];
    for (i = 0; i < kZoneNeighbors; i++) {
        s32 number;
        s32 length;

        number = zone->mNext[i];
        if (number == kZoneNone) {
            break;
        }
        length = PairLength(ground->mLengths[sWalker], number, to, count);
        if (LinkIsShut(sWalker, zone->mNextFlags[i])) {
            length += kShutLength;
        }
        if (length < nearest) {
            nearest = length;
            best = number;
        }
    }
    return best;
}

s32 fn_7F102E6C(u32 from, u32 to) {
    s32 zone;
    s32 zone1;
    s32 zone2;
    s32 place;
    s32 map;

    map = MapBitAgain(PlaceMap(from));
    if (map == (s32)MapBitAgain(PlaceMap(to))) {
        zone1 = PlaceZone(from);
        zone2 = PlaceZone(to);
        zone = fn_7F102D94(map, zone1, zone2);
        return fn_7F0337D4(map, zone, zone);
    }
    fn_7F102C58(from, to);
    map = MapBitAgain(sWayMaps[0]);
    if (map != (s32)MapBitAgain(sWayMaps[1])) {
        place = fn_7F102D1C(map, sWayZones[0]);
        MapBitAgain(PlaceMap(place));
        return place;
    }
    zone = fn_7F102D94(map, sWayZones[0], sWayZones[1]);
    return fn_7F0337D4(map, zone, zone);
}

/* The same, but looks one map farther if it stands on the gate already. */
s32 fn_7F102F98(u32 from, u32 to) {
    s32 map = MapBitAgain(PlaceMap(from));
    s32 zone1;
    s32 zone2;
    s32 zone;
    s32 place;
    s32 nextMap;
    s32 here;
    s32 next;

    if (map == (s32)MapBitAgain(PlaceMap(to))) {
        zone1 = PlaceZone(from);
        zone2 = PlaceZone(to);
        zone = fn_7F102D94(map, zone1, zone2);
        return fn_7F0337D4(map, zone, zone);
    }
    fn_7F102C58(from, to);
    map = MapBitAgain(sWayMaps[0]);
    nextMap = MapBitAgain(sWayMaps[1]);
    here = sWayZones[0];
    next = sWayZones[1];
    if (here == sWayZones[1] && sWayDepth >= 1) {
        map = MapBitAgain(sWayMaps[1]);
        nextMap = MapBitAgain(sWayMaps[2]);
        here = sWayZones[1];
        next = sWayZones[2];
    }
    if (map != nextMap) {
        place = fn_7F102D1C(map, here);
        MapBitAgain(PlaceMap(place));
        return place;
    }
    zone = fn_7F102D94(map, here, next);
    return fn_7F0337D4(map, zone, zone);
}

static s32 WayLengthInMap(s32 map, s32 from, s32 to) {
    Ground* ground;
    s32 count;
    s32 i;

    ground = fn_7F03379C(map);
    sLength = 0;
    count = ground->mZoneCount;
    while (from != to) {
        s32 nearest = 0xFF;
        s32 step = 0;
        s32 best = from;
        MapZone* zone;

        zone = &ground->mZones[from];
        for (i = 0; i < kZoneNeighbors; i++) {
            s32 number;
            s32 length;

            number = zone->mNext[i];
            if (number == kZoneNone) {
                break;
            }
            length = PairLength(ground->mLengths[sWalker], number, to, count);
            if (LinkIsShut(sWalker, zone->mNextFlags[i])) {
                length += kShutLength;
            }
            if (length < nearest) {
                nearest = length;
                step = zone->mNextLengths[i];
                best = number;
            }
        }
        sLength += step;
        if (best == from) {
            sLength = kNoWay;
            break;
        }
        from = best;
    }
    return sLength;
}

/* How long the way from one place to another is. */
s32 ZoneWayLength(s32 from, s32 to) {
    s32 map = MapBitAgain(PlaceMap(from));
    s32 length;
    s32 i;
    s32 place;
    s32 next;

    if (map == (s32)MapBitAgain(PlaceMap(to))) {
        place = PlaceZone(from);
        next = PlaceZone(to);
        return WayLengthInMap(map, place, next);
    }
    fn_7F102C58(from, to);
    length = 0;
    for (i = 0; i < sWayDepth + 1; i++) {
        place = PlaceMake(sWayMaps[i], sWayZones[i], sWayZones[i]);
        next = PlaceMake(sWayMaps[i + 1], sWayZones[i + 1], sWayZones[i + 1]);
        map = MapBitAgain(sWayMaps[i]);
        if (map != (s32)MapBitAgain(sWayMaps[i + 1])) {
            place = fn_7F102D1C(map, sWayZones[i]);
            map = MapBitAgain(PlaceMap(place));
        }
        length += WayLengthInMap(map, PlaceZone(place), PlaceZone(next));
    }
    return length;
}

/* Goes along the way for a length, and on to the first zone that no channel sees. */
static s32 WayOutOfSightInMap(s32 map, s32 from, s32 to, s32 length) {
    Ground* ground = fn_7F03379C(map);
    s32 count;
    Vec4 min;
    Vec4* at;
    Vec4 max;

    sLength = 0;
    count = ground->mZoneCount;
    if (from == kZoneNone || to == kZoneNone) {
        return from;
    }
    while (from != to) {
        s32 best;
        s32 i;
        s32 nearest = 0xFF;
        s32 step = 0;
        MapZone* zone;

        zone = &ground->mZones[from];
        best = from;
        for (i = 0; i < kZoneNeighbors; i++) {
            s32 number = zone->mNext[i];
            s32 left;

            if (number == kZoneNone) {
                break;
            }
            left = PairLength(ground->mLengths[sWalker], number, to, count);
            if (LinkIsShut(sWalker, zone->mNextFlags[i])) {
                left += kShutLength;
            }
            if (left < nearest) {
                step = zone->mNextLengths[i];
                nearest = left;
                best = number;
            }
        }
        zone = &ground->mZones[best];
        sLength += step;
        if (sLength > length) {
            Vec4 point;

            at = &point;
            at->x = zone->x;
            at->y = zone->y;
            at->z = zone->z;
            if (!(gShownGrounds & map)) {
                return best;
            } else {
                Matrix matrix = kIdentity;

                matrix.mRow[3].x = at->x;
                matrix.mRow[3].y = at->y;
                matrix.mRow[3].z = at->z;
                min.x = -zone->mHalfX;
                min.y = 0.0f;
                min.z = -zone->mHalfZ;
                max.x = zone->mHalfX;
                max.y = 2000.0f;
                max.z = zone->mHalfZ;
                if (ChannelsMissBoxAll(&matrix, &max, &min) < 0) {
                    return best;
                }
            }
        }
        if (best == from) {
            return from;
        }
        from = best;
    }
    return from;
}

/* The first place on the way that is at least that far and that nobody sees; the goal if there is none. */
s32 ZoneWayOutOfSight(s32 from, s32 to, s32 length) {
    s32 map = MapBitAgain(PlaceMap(from));
    s32 walked;
    s32 zone;
    s32 next;
    s32 i;
    s32 place;

    if (map == (s32)MapBitAgain(PlaceMap(to))) {
        place = PlaceZone(from);
        next = PlaceZone(to);
        zone = WayOutOfSightInMap(map, place, next, length);
        return fn_7F0337D4(map, zone, zone);
    }
    fn_7F102C58(from, to);
    walked = 0;
    for (i = 0; i < sWayDepth + 1; i++) {
        place = PlaceMake(sWayMaps[i], sWayZones[i], sWayZones[i]);
        next = PlaceMake(sWayMaps[i + 1], sWayZones[i + 1], sWayZones[i + 1]);
        map = MapBitAgain(sWayMaps[i]);
        if (map != (s32)MapBitAgain(sWayMaps[i + 1])) {
            place = fn_7F102D1C(map, sWayZones[i]);
            map = MapBitAgain(PlaceMap(place));
        }
        zone = WayOutOfSightInMap(map, PlaceZone(place), PlaceZone(next), length - walked);
        if (zone != sWayZones[i + 1]) {
            return fn_7F0337D4(map, zone, zone);
        }
        walked += sLength;
    }
    return to;
}

s32 fn_7F10377C(s32 map, const Vec4* at, s32 zone) {
    return ZoneHolds(fn_7F033764(map, zone), at);
}

s32 ZoneNeighborsOf(s32 map, s32 zone, s32* out) {
    return ZoneNeighbors(fn_7F03379C(map), zone, out);
}

/* The neighbor that is farthest from a zone; the length goes to "length". */
s32 fn_7F1037F8(s32 map, s32 from, s32 to, s32* length) {
    s32 i;
    Ground* ground = fn_7F03379C(map);
    s32 number;
    u8* next;
    s32 farthest;
    s32 best;
    s32 count;

    if (from == to) {
        return from;
    }
    best = from;
    count = ground->mZoneCount;
    next = ground->mZones[from].mNext;
    farthest = 0;
    for (i = kZoneNeighbors; i > 0; i--) {
        s32 away;

        number = *next++;
        if (number == kZoneNone) {
            break;
        }
        away = PairLength(ground->mLengths[sWalker], number, to, count);
        if (LinkIsShut(sWalker, ground->mZones[from].mNextFlags[kZoneNeighbors - i])) {
            away = 0;
        }
        if (away > farthest) {
            farthest = away;
            best = number;
        }
    }
    *length = farthest - 1;
    return best;
}

/* The same away from two zones. */
s32 ZoneAwayFromTwo(s32 map, s32 from, s32 to, s32 other, s32* length) {
    u8* next;
    s32 i;
    s32 number;
    Ground* ground = fn_7F03379C(map);
    s32 away;
    s32 count;
    s32 farthest;
    s32 farthest2;
    s32 best;
    s32 away2;

    if (from == to || from == other) {
        return from;
    }
    next = ground->mZones[from].mNext;
    count = ground->mZoneCount;
    farthest = 0;
    best = from;
    farthest2 = 0;
    for (i = kZoneNeighbors; i > 0; i--) {
        number = *next++;
        if (number == kZoneNone) {
            break;
        }
        away = PairLength(ground->mLengths[sWalker], number, to, count);
        if (LinkIsShut(sWalker, ground->mZones[from].mNextFlags[kZoneNeighbors - i])) {
            away = 0;
        }
        away2 = PairLength(ground->mLengths[sWalker], number, other, count);
        if (LinkIsShut(sWalker, ground->mZones[from].mNextFlags[kZoneNeighbors - i])) {
            away2 = 0;
        }
        if (away >= farthest && away2 >= farthest2) {
            farthest = away;
            farthest2 = away2;
            best = number;
        }
    }
    *length = farthest - 1;
    return best;
}

s32 fn_7F103A48(s32 map, s32 from, s32 to) {
    Ground* ground;

    if (from == to) {
        return 0;
    }
    ground = fn_7F03379C(map);
    return PairLength(ground->mLengths[sWalker], from, to, ground->mZoneCount);
}

s32 fn_7F103AB8(s32 from, s32 to) {
    s32 map;

    if (from == to) {
        return 0;
    }
    map = PlaceMap(from);
    if (map == PlaceMap(to)) {
        return fn_7F103A48(MapBitAgain(map), PlaceZone(from), PlaceZone(to));
    }
    return fn_7F102C58(from, to);
}

/* returns how far the nearest one is */
static f32 ZonesNearest(const Vec4* at, s32 count, MapZone* zone, s32* out) {
    f32 nearest;
    s32 i;
    s32 found = -1;

    nearest = kFar;
    for (i = 0; i < count; i++) {
        f32 length = ZoneDistance(zone, at, nearest);

        if (length < nearest) {
            nearest = length;
            found = i;
        }
        zone++;
    }
    *out = found;
    return nearest;
}

static s32 ZoneHoldsWithin(MapZone* zone, const Vec4* at, f32 above, f32 below) {
    f32 half;
    f32 x;
    f32 middle;

    x = at->y;
    middle = zone->y;
    if (x < middle - below || x >= middle + above) {
        return 0;
    }
    middle = zone->x;
    x = at->x;
    half = zone->mHalfX;
    if (x < middle - half || x >= middle + half) {
        return 0;
    }
    middle = zone->z;
    half = zone->mHalfZ;
    x = at->z;
    if (x < middle - half || x >= middle + half) {
        return 0;
    }
    return 1;
}

/* The zone of a ground that a point is in: of several the one whose middle is nearest in height. -1: none */
static s32 GroundZoneAt(const Vec4* at, Ground* ground, f32* height) {
    MapZone* zone;
    s32 count;
    s32 i;
    s32 found;

    *height = kFar;
    count = ground->mZoneCount;
    zone = ground->mZones;
    found = -1;
    for (i = 0; i < count; i++) {
        if (ZoneHoldsWithin(zone, at, 2000.0f, 1000.0f)) {
            f32 away = at->y - zone->y;

            if (away < 0.0f) {
                away = -away;
            }
            if (away < *height) {
                *height = away;
                found = i;
            }
        }
        zone++;
    }
    return found;
}

/* The highest zone under a point, -1: none. */
s32 ZoneBelow(s32 map, const Vec4* at) {
    MapZone* zone;
    s32 count;
    Maps* maps;
    s32 i;
    Ground* ground;
    f32 nearest;
    s32 found;

    found = -1;
    maps = fn_7F039A44();
    map = MapNumber(map);
    nearest = kFar;
    ground = &maps->mWays->mGrounds[map];
    zone = ground->mZones;
    count = ground->mZoneCount;
    for (i = 0; i < count; i++) {
        if (ZoneHoldsWithin(zone, at, kFar, 0.0f)) {
            f32 above = at->y - zone->y;

            if (above < nearest) {
                nearest = above;
                found = i;
            }
        }
        zone++;
    }
    return found;
}

/* "further": if no zone holds the point the nearest one counts. */
s32 fn_7F103E28(s32 grounds, const Vec4* at, s32* zone, s32 further) {
    Maps* maps = fn_7F039A44();
    s32 nearBit;
    s32 left;
    s32 all;
    f32 nearest;
    s32 number;
    s32 which;
    s32 bit;
    f32 height;
    s32 near;
    s32 in;
    s32 nearNumber;
    Ground* ground;
    s32 found;

    if ((u32)grounds == 0) {
        grounds = gAllGrounds;
    }
    all = grounds;
    left = grounds;
    *zone = kZoneNone;
    nearest = kFar;
    found = 0;
    while (left != 0) {
        number = MapNumber(left);
        bit = MapBit(number);
        if (number >= maps->mWays->mGroundCount) {
            left = 0;
        } else {
            in = GroundZoneAt(at, &maps->mWays->mGrounds[number], &height);
            if (in >= 0 && nearest > height) {
                nearest = height;
                found = bit;
                *zone = in;
            }
        }
        left &= ~bit;
    }
    if (found == 0) {
        if (further == 0) {
            return 0;
        }
        near = 0;
        nearest = kFar;
        while (all != 0) {
            nearNumber = MapNumberAgain(all);
            nearBit = MapBitAgain(nearNumber);
            if (nearNumber >= maps->mWays->mGroundCount) {
                all = 0;
            } else {
                ground = &maps->mWays->mGrounds[nearNumber];
                height = ZonesNearest(at, ground->mZoneCount, ground->mZones, &which);
                if (nearest > height) {
                    nearest = height;
                    *zone = which;
                    near = nearBit;
                }
            }
            all &= ~nearBit;
        }
        return near;
    }
    return found;
}

s32 fn_7F103FC0(s32 maps, const Vec4* at, s32* zone) {
    return fn_7F103E28(maps, at, zone, 1);
}

void fn_7F103FE4(const Vec4* at, s32* map, s32* zone) {
    *map = MapNumber(fn_7F103E28(0, at, zone, 1));
}

/* The places on both sides of something, that far from its middle: a door's, for example. */
void PlacesBeside(Vec4* position, s32 yaw, s32 distance, s32* places) {
    Angles turn;
    s32 map;
    Vec4 at;
    s32 zone;
    Vec4 side;

    turn.x = 0;
    turn.y = yaw & 0xFFF;
    turn.z = 0;
    TransformMake(position, &turn);
    side.x = distance;
    side.y = 0.0f;
    side.z = distance;
    TransformPoints(&side, &at, 1);
    fn_7F103FE4(&at, &map, &zone);
    places[0] = PlaceMake(map, zone, zone);
    side.x = -(f32)distance;
    TransformPoints(&side, &at, 1);
    fn_7F103FE4(&at, &map, &zone);
    places[1] = PlaceMake(map, zone, zone);
}

/* Sets bits for a pair of neighbors (mNextFlags), in both directions. */
void fn_7F104154(s32 place1, s32 place2, s32 bits) {
    s32 zone1, zone2, i;
    MapZone* zone;

    if ((place1 & 0xFFFF0000) != (place2 & 0xFFFF0000)) {
        return;
    }
    zone1 = PlaceZone(place1);
    zone2 = PlaceZone(place2);
    zone = PlaceZoneAt(place1);
    for (i = 0; i < kZoneNeighbors; i++) {
        if (zone->mNext[i] == zone2) {
            zone->mNextFlags[i] |= bits;
            break;
        }
        if (i == kZoneNeighbors - 1) {
            return;
        }
    }
    zone = PlaceZoneAt(place2);
    for (i = 0; i < kZoneNeighbors; i++) {
        if (zone->mNext[i] == zone1) {
            zone->mNextFlags[i] |= bits;
            break;
        }
        if (i == kZoneNeighbors - 1) {
            return;
        }
    }
}

void fn_7F104238(s32 place1, s32 place2, s32 bits) {
    s32 zone1, zone2, i;
    MapZone* zone;

    if ((place1 & 0xFFFF0000) != (place2 & 0xFFFF0000)) {
        return;
    }
    zone1 = PlaceZone(place1);
    zone2 = PlaceZone(place2);
    zone = PlaceZoneAt(place1);
    for (i = 0; i < kZoneNeighbors; i++) {
        if (zone->mNext[i] == zone2) {
            zone->mNextFlags[i] &= ~bits;
            break;
        }
        if (i == kZoneNeighbors - 1) {
            return;
        }
    }
    zone = PlaceZoneAt(place2);
    for (i = 0; i < kZoneNeighbors; i++) {
        if (zone->mNext[i] == zone1) {
            zone->mNextFlags[i] &= ~bits;
            break;
        }
        if (i == kZoneNeighbors - 1) {
            return;
        }
    }
}

/* The gate a place is in, or NULL; "passage" is the one it was in. Whoever leaves that on the other side is in the other map then. */
void* fn_7F10431C(s32* map, const Vec4* at, void* passage, s32* place) {
    s32 low = *place & 0xFF;
    Ground* ground;
    s32 high = (*place & 0xFF00) >> 8;
    u8 zone1 = low;
    u8 zone2 = high;

    ground = MapGround(fn_7F024358(*map));
    for (;;) {
        if (zone1 == zone2 && zone1 != kZoneNone) {
            MapZone* zone = &ground->mZones[zone1];

            if (zone->mFlags & kZoneGate) {
                return zone;
            }
        }
        if (passage == NULL) {
            return NULL;
        }
        zone2 = ((MapZone*)passage)->mNextFlags[kGateMap];
        zone1 = ((MapZone*)passage)->mNext[kGateMap];
        ground = MapGround(zone2);
        if (ZoneHoldsWithin(&ground->mZones[zone1], at, 2000.0f, 1000.0f)) {
            *map = MapBit(zone2);
            *place = PlaceMake(zone2, zone1, zone1);
            zone2 = zone1;
            passage = NULL;
        } else {
            return NULL;
        }
    }
}

void* fn_7F104430(s32* map, const Vec4* before, const Vec4* now, void* passage, s32* place) {
    s32 i;
    MapCrossing* crossing = gCrossings;

    for (i = 0; i < gCrossingCount; i++, crossing++) {
        if (*map & (crossing->mMap1 | crossing->mMap2) && fn_7F10B764(&crossing->mMin, before, now)) {
            Ground* ground;
            s32 number;
            MapZone* zone;

            if ((u32)crossing->mMap1 != *map) {
                *map = crossing->mMap1;
                ground = &gMaps->mWays->mGrounds[MapNumber(crossing->mMap1)];
                number = crossing->mZone1;
                zone = &ground->mZones[number];
            } else {
                *map = crossing->mMap2;
                ground = &gMaps->mWays->mGrounds[MapNumber(crossing->mMap2)];
                number = crossing->mZone2;
                zone = &ground->mZones[number];
            }
            if (ZoneHoldsWithin(zone, now, 2000.0f, 1000.0f)) {
                *place = PlaceMake(MapNumber(*map), number, number);
                passage = zone;
            } else {
                *place = fn_7F1025F8(*map, now, -1);
                passage = NULL;
            }
            break;
        }
    }
    return passage;
}

/* The first place on the way whose zone has one of these flags, -1: none. */
s32 ZoneFlaggedOnWay(u32 from, u32 to, s32 flags) {
    u32 next, before;
    s32 map, zone;

    map = PlaceMap(from);
    zone = PlaceZone(from);
    from = PlaceMake(map, zone, zone);
    map = PlaceMap(to);
    zone = PlaceZone(to);
    to = PlaceMake(map, zone, zone);
    if (flags & PlaceZoneAt(from)->mFlags) {
        return from;
    }
    before = -1;
    while (from != to) {
        next = fn_7F102E6C(from, to);
        if (PlaceZone(next) == kZoneNone || before == next) {
            return -1;
        }
        before = from;
        if (flags & PlaceZoneAt(next)->mFlags) {
            return next;
        }
        from = next;
    }
    if (flags & PlaceZoneAt(to)->mFlags) {
        return to;
    }
    return -1;
}

typedef struct ZoneQueue {
    s32 mCount;                     /* 0x00 */
    u8 mZones[60];                  /* 0x04 */
} ZoneQueue;

/* How many steps it is to every zone. */
static void ZoneSteps(MapZone* zones, s32 count, s32 from, u8* steps) {
    ZoneQueue* now;
    ZoneQueue queues[2];
    ZoneQueue* later;
    s32 k;
    s32 i;
    s32 step;
    s32 many;

    for (i = 0; i < count; i++) {
        steps[i] = 0xFF;
    }
    steps[from] = 0;
    now = &queues[0];
    later = &queues[1];
    now->mCount = 1;
    now->mZones[0] = from;
    step = 1;
    while ((many = now->mCount) > 0) {
        s32 found = 0;

        for (i = 0; i < many; i++) {
            u8* next = zones[now->mZones[i]].mNext;

            for (k = 0; k < kZoneNeighbors; k++) {
                s32 number = *next++;

                if (number == kZoneNone) {
                    break;
                }
                if (step < steps[number]) {
                    steps[number] = step;
                    later->mZones[found++] = number;
                }
            }
        }
        later->mCount = found;
        now = &queues[step & 1];
        later = &queues[1 - (step & 1)];
        step++;
    }
}

/* Fills Ground.mSteps. */
void GroundMakeSteps(Ground* ground, u8* out) {
    MapZone* zones = ground->mZones;
    s32 k;
    s32 i;
    s32 count = ground->mZoneCount;
    u8* steps;

    if (count <= 0) {
        return;
    }
    steps = GV_AllocMemory(count);
    if (steps == NULL) {
        return;
    }
    for (i = 0; i < count; i++) {
        ZoneSteps(zones, count, i, steps);
        for (k = i + 1; k < count; k++) {
            *out++ = steps[k];
        }
    }
    GV_FreeMemory(steps);
}
