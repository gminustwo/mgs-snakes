#include "Game/StormTools.h"

#include "Engine/gcn_dgd.h"
#include "Engine/Math.h"
#include "Engine/Vector.h"
#include "Game/Effects.h"
#include "Game/Map.h"
#include "Game/Nikita.h"
#include "Game/SoundPlace.h"
#include "Game/Spots.h"
#include "Game/Status.h"
#include "Sdk/MTX.h"

/* What the guards that hunt Snake as a group (Game/StormSquad.h) have in common. */

/* A whole zone as a place. */
#define ZONE_PLACE(map, zone) ((map) << 16 | ((zone) | (zone) << 8))

/* The smaller zone of a place as a place of its own, on the map of another one. */
static s32 PlaceOfZone(s32 place, s32 onMap) {
    s32 zone = PlaceZone(place);

    zone = zone | zone << 8 | PlaceMap(onMap) << 16;
    return zone;
}

s32 fn_7F3795F0(s32 map, s32 from, s32 to) {
    if (from == to) {
        return 0;
    }
    if (PlaceMap(from) == PlaceMap(to)) {
        return fn_7F103A48(map, PlaceZone(from), fn_7F0F7714(to));
    }
    return fn_7F103AB8(from, to);
}

/* The flags of his zone's way to a far one, 0: it isn't on the list. */
static s32 FarFlags(WatcherWork* work, s32 place) {
    MapZone* zone;
    s32 number;
    s32 i;

    if (PlaceMap(work->mControl->mPlace) != PlaceMap(place)) {
        return 0;
    }
    zone = fn_7F1328C4(work->mControl->mPlace);
    number = PlaceZone(place);
    for (i = 0; i < 4; i++) {
        if ((s32)zone->mSeenFrom[i] == 0xFF) {
            return 0;
        }
        if (zone->mSeenFrom[i] == number) {
            return zone->mSeenFromFlags[i];
        }
    }
    return 0;
}

s32 fn_7F379734(MapZone* zone, Vec4* at, f32 more) {
    f32 middle = zone->x;
    f32 half = zone->mHalfX + more;

    if (at->x < middle - half || at->x > middle + half) {
        return 0;
    }
    middle = zone->z;
    half = zone->mHalfZ + more;
    if (at->z < middle - half || at->z > middle + half) {
        return 0;
    }
    return 1;
}

void fn_7F37979C(WatcherWork* work) {
    MapZone* zone = fn_7F1328C4(work->mControl->mPlace);
    Vec4 at = work->mGoal.mAt;
    f32 middle = zone->x;
    f32 half = zone->mHalfX;

    if (work->mGoal.mAt.x < middle - half) {
        at.x = middle - half;
    } else if (work->mGoal.mAt.x > middle + half) {
        at.x = middle + half;
    }
    middle = zone->z;
    half = zone->mHalfZ;
    if (work->mGoal.mAt.z < middle - half) {
        at.z = middle - half;
    } else if (work->mGoal.mAt.z > middle + half) {
        at.z = middle + half;
    }
    at.y = work->mControl->mPosition.y;
    work->mGoal.mAt = at;
}

/* 1: the point is in the zone or straight beside it, along x or z. */
static s32 ZoneFaces(MapZone* zone, Vec4* at, f32 more) {
    f32 middle = zone->x;
    f32 half = zone->mHalfX + more;

    if (at->x >= middle - half && at->x <= middle + half) {
        return 1;
    }
    middle = zone->z;
    half = zone->mHalfZ + more;
    if (at->z >= middle - half && at->z <= middle + half) {
        return 1;
    }
    return 0;
}

/* 1: he is well within his zone, that far from its sides (more: below 0). */
static s32 IsInZone(WatcherWork* work, f32 more) {
    MapZone* zone = fn_7F1328C4(work->mControl->mPlace);
    Vec4* at = &work->mControl->mPosition;
    f32 middle = zone->x;
    f32 half = zone->mHalfX + more;

    if (!(at->x >= middle - half) || !(at->x <= middle + half)) {
        return 0;
    }
    middle = zone->z;
    half = zone->mHalfZ + more;
    if (!(at->z >= middle - half) || !(at->z <= middle + half)) {
        return 0;
    }
    return 1;
}

/* 1: there is a door on the way between two zones. */
static s32 HasDoor(s32 mapBit, s32 to, s32 from) {
    s32 map = MapNumber(mapBit);

    return ZoneDoorOnWay(ZONE_PLACE(map, from), ZONE_PLACE(map, to)) != NULL;
}

void fn_7F379A0C(const MapZone* zone, Vec4* to) {
    to->x = zone->x;
    to->y = zone->y;
    to->z = zone->z;
}

void fn_7F379A28(WatcherWork* work, Vec4* at) {
    struct {
        ControlZones mZones;
        u8 xfc_[0x90];
    } control __attribute__((aligned(16)));

    work->mGoal.mAt = *at;
    control.mZones.mControl.mPosition = *at;
    fn_7F023EA8(&control.mZones.mControl);
    work->mGoal.mPlace = control.mZones.mControl.mPlace;
    work->mGoal.mMap = control.mZones.mControl.mMapBit;
}

s32 fn_7F379AB8(WatcherWork* work) {
    if (work->mActs->mWake == -1 && work->mActs->mFlags & 0x4000 && !(work->mActs->mFlags & 0x8000000002000LL)
        && !(work->x32c_ & 0x100)) {
        return 1;
    }
    return 0;
}

s32 fn_7F379B2C(WatcherWork* work) {
    return work->mStorm->mFlags >> 7 & 1;
}

s32 fn_7F379B3C(WatcherWork* work) {
    StormMember* storm;
    WatcherGroup* group = work->mSquad->mTeams[work->x130_]->mGroups[work->x132_];
    s32 i;
    WatcherWork* other;

    for (i = 0; i < group->mCount; i++) {
        if (i != work->mNumber) {
            other = group->mMembers[i];
            storm = other->mStorm;
            if (!(storm->mFlags & 0x40) && fn_7F379AB8(other)
                && fn_7F37AD0C((WatcherLook*)&work->mRadar, work, &other->mControl->mPosition)
                && !fn_7F129B3C(work->mControl->mMap, &work->mControl->mPosition, &other->mControl->mPosition)) {
                storm->mFlags |= 0x40;
                work->x308_ = 0x12;
                work->x30c_ = 0x37;
                work->x314_ = 0;
                fn_7F379A28(work, &other->mControl->mPosition);
                work->x1c4_ = other;
                work->x1c4_->x1c4_ = work;
                return 1;
            }
        }
    }
    return 0;
}

s32 fn_7F379C54(WatcherWork* work) {
    ZoneDoor* door;
    s32 flags;

    if (fn_7F12D0BC(work->mState->x14_)) {
        return 1;
    }
    door = ZoneDoorBetween(work->mControl->mPlace, work->mState->x14_);
    if (door != NULL) {
        Vec4 at;

        flags = door->mFlags;
        if (flags & 4 && flags & 0x1000) {
            return 0;
        }
        if (flags & 0x100) {
            return 0;
        }
        if (flags & 0x10 && !(flags & 0x400)) {
            return 0;
        }
        if (flags & 0x40 && !(flags & 1)) {
            return 0;
        }
        fn_7F379A0C(fn_7F1328C4(work->mControl->mPlace), &at);
        fn_7F379A28(work, &at);
        return 1;
    }
    return 0;
}

s32 fn_7F379D3C(WatcherWork* work) {
    ZoneDoor* door;
    s32 flags;

    if (fn_7F12D0BC(work->mState->x14_)) {
        return 1;
    }
    door = ZoneDoorBetween(work->mControl->mPlace, work->mState->x14_);
    if (door != NULL) {
        flags = door->mFlags;
        if (flags & 4 && flags & 0x1000) {
            return 0;
        }
        if (flags & 0x100) {
            return 0;
        }
        if (flags & 0x10 && !(flags & 0x400)) {
            return 0;
        }
        if (flags & 0x40 && !(flags & 1)) {
            return 0;
        }
        return 1;
    }
    return 0;
}

/* He goes on as he did while the angle is near the border to the next way. */
void fn_7F379E04(WatcherWork* work) {
    s32 now = work->mActs->xf4e_;
    s32 way;

    work->mActs->xf52_ = work->mGoal.x10_;
    if (!(work->x32c_ & 0x10000000) && gSnakeStatus & 0x4000000000000000LL) {
        work->mActs->xf4e_ = kGoesFast;
        return;
    }
    work->x334_ |= 0x400;
    work->mActs->mAimAt = lbl_80580A90;
    way = fn_7F379FC0(work->x184_, work->mGoal.x10_);
    if (way > 0x200 && way < 0x600) {
        if ((way < 0x240 && now == kGoesAiming) || (way > 0x5C0 && now == kGoesBack)) {
            return;
        }
        now = kGoesLeft;
    } else if (way < -0x200 && way > -0x600) {
        if ((way > -0x240 && now == kGoesAiming) || (way < -0x5C0 && now == kGoesBack)) {
            return;
        }
        now = kGoesRight;
    } else if (way <= -0x600 || way >= 0x600) {
        if ((way < 0x640 && way > 0 && now == kGoesLeft) || (way > -0x640 && way < 0 && now == kGoesRight)) {
            return;
        }
        now = kGoesBack;
    } else {
        if ((way > 0x1C0 && now == kGoesLeft) || (way < -0x1C0 && now == kGoesRight)) {
            return;
        }
        now = kGoesAiming;
    }
    work->mActs->xf4e_ = now;
}

s32 fn_7F379FC0(s32 from, s32 to) {
    s32 way = to - from;

    way &= 0xFFF;
    if (way >= 0x800) {
        way = 0x1000 - way;
        way = -way;
    }
    return way;
}

s32 fn_7F379FDC(s32 map, s32 from, s32 to) {
    s32 goalPlace = to;
    s32 number;
    s32 toMap;
    s32 way;
    u8* next;
    s32 i;
    Vec4 goal;
    s32 zone;
    s32 yaw;
    MapZone* here;
    s32 most;
    s32 best;
    Vec4 at;
    s32 fromMap;

    if (from == to) {
        return from;
    }
    fromMap = PlaceMapBit(from);
    toMap = PlaceMapBit(goalPlace);
    number = MapNumber(fromMap);
    here = fn_7F1328C4(from);
    from = PlaceZone(from);
    best = from;
    fn_7F379A0C(fn_7F1328C4(goalPlace), &goal);
    fn_7F379A0C(here, &at);
    most = 0;
    yaw = YawTo(&goal, &at);
    next = here->mNext;
    for (i = 6; i > 0; i--) {
        zone = *next++;
        if (zone == 0xFF || (fromMap == toMap && zone == goalPlace) || HasDoor(fromMap, from, zone)) {
            break;
        }
        fn_7F379A0C(fn_7F033764(fromMap, zone), &at);
        way = AngleBetween(yaw, YawTo(&goal, &at));
        if (way > most) {
            most = way;
            best = zone;
        }
    }
    return ZONE_PLACE(number, best);
}

s32 fn_7F37A12C(s32 place) {
    MapZone* zone;

    if (PlaceZone(place) != 0xFF) {
        zone = fn_7F1328C4(place);
    } else {
        zone = fn_7F1328C4(lbl_80580B20);
    }
    if (zone->mFlags & 2) {
        return 1;
    }
    return 0;
}

void fn_7F37A194(WatcherWork* work) {
    s32 length;
    s32 count;
    s32 i;
    s32 snakePlace;
    StormMember* storm = work->mStorm;
    s32 places[6];
    f32 y;

    storm->mFlags &= ~0x10;
    storm->mFlags &= ~8;
    storm->mFlags &= ~0x400;
    snakePlace = work->mStormSquad->mSnakePlace;
    if (!(work->x32c_ & 0x10000000) && gSnakeStatus & 0x4000000000000000LL) {
        return;
    }
    if (work->mSquad->mFlags & 0x800000) {
        return;
    }
    if (gSnakeStatus & 0x4000000000LL || gSnakeStatus & 0x8000000000LL || fn_7F0F7714(snakePlace) == 0xFF
        || gSnakeStatus & 0x4000 || !(fn_7F16E37C() & 1)) {
        return;
    }
    if (work->mStormSquad->x208_ > 0) {
        return;
    }
    if (work->mSnakeDistance < 2000.0f) {
        return;
    }
    y = PlaceZoneAt(work->mControl->mPlace)->y;
    if (__abs((s32)(y - PlaceZoneAt(snakePlace)->y)) > 500.0f) {
        return;
    }
    if (work->mSnakeDistance < work->mLookLength && !(gSnakeStatus & 0x1082) && !(fn_7F1328C4(lbl_80580B20)->mFlags & 8)
        && fn_7F1328E4(work->mControl->mPlace, snakePlace)) {
        ZoneNeighborsOf(work->mControl->mMap, PlaceZone(work->mControl->mPlace), places);
        if (!fn_7F1328E4(work->mState->x14_, snakePlace)) {
            MapZone* zone = fn_7F1328C4(work->mState->x14_);

            if (ZoneFaces(zone, &gSnakePosition, 0.0f) && fn_7F379734(zone, &work->mControl->mPosition, 500.0f)) {
                storm->mFlags |= 0x10;
            }
        }
    }
    if (work->mSnakeDistance > work->mLookLength || gSnakeStatus & 0x1002 || fn_7F1328C4(lbl_80580B20)->mFlags & 8) {
        return;
    }
    if (work->x186_ != 1) {
        return;
    }
    if (!fn_7F1328E4(snakePlace, work->mControl->mPlace) && FarFlags(work, snakePlace) & 1) {
        storm->mFlags |= 8;
        storm->mFlags |= 0x400;
        return;
    }
    if (!IsInZone(work, -350.0f)) {
        return;
    }
    count = ZoneNeighborsOf(gSnakeControl->mMap, PlaceZone(snakePlace), places);
    length = fn_7F3795F0(gSnakeControl->mMap, work->mControl->mPlace, snakePlace);
    for (i = 0; i < count; i++) {
        s32 place = PlaceZone(places[i]);

        place = place | place << 8 | PlaceMap(snakePlace) << 16;
        if (length > fn_7F3795F0(work->mControl->mMap, work->mControl->mPlace, place)
            && !fn_7F1328E4(place, work->mControl->mPlace)) {
            MapZone* zone = fn_7F033764(gSnakeControl->mMap, PlaceZone(places[i]));

            if (ZoneFaces(zone, &work->mControl->mPosition, 0.0f) && fn_7F379734(zone, &gSnakePosition, 1000.0f)
                && !(FarFlags(work, snakePlace) & 1)) {
                storm->mFlags |= 8;
                if (gSnakeStatus & 0x1000) {
                    work->mStormSquad->mFlags |= 2;
                }
                if (gSnakeStatus & 2 || fn_7F1328C4(lbl_80580B20)->mFlags & 8) {
                    work->mStormSquad->mFlags |= 1;
                }
                return;
            }
        }
    }
}

WatcherWork* fn_7F37A734(WatcherWork* work, s32 order) {
    WatcherGroup* group = work->mSquad->mTeams[work->x130_]->mGroups[work->x132_];
    s32 i;

    for (i = 0; i < group->mCount; i++) {
        WatcherWork* other = group->mMembers[i];

        if (other->mStorm->mOrder == order) {
            return other;
        }
    }
    return NULL;
}

static s32 PlaceAway(s32 place, s32 other, s32 start, s32 steps);

s32 fn_7F37A798(s32 place, s32 other) {
    return PlaceAway(place, other, PlaceOfZone(fn_7F1328C4(place)->mNext[0], place), 2);
}

/* From a zone that many steps away from two others. */
static s32 PlaceAway(s32 place, s32 other, s32 start, s32 steps) {
    s32 next;
    s32 i;
    s32 length = 0;
    u32 map = MapBit(PlaceMap(place));
    s32 zone1 = PlaceZone(place);
    s32 zone2 = PlaceZone(other);

    if (zone1 == PlaceZone(start) || zone1 == 0xFF || PlaceZone(start) == 0xFF || ZoneDoorAt(zone1) != NULL) {
        return start;
    }
    if (zone2 == PlaceZone(start) || zone2 == 0xFF || PlaceZone(start) == 0xFF || ZoneDoorAt(zone2) != NULL) {
        return start;
    }
    next = PlaceZone(start);
    for (i = 0, start = next; i < steps; i++) {
        next = ZoneAwayFromTwo(map, PlaceZone(start), zone1, zone2, &length);
        if (ZoneDoorAt(next) != NULL || next == zone1 || next == start) {
            break;
        }
        start = next;
    }
    return PlaceOfZone(next, lbl_80580B20);
}

/* Moves a point by up to "range" in each direction. */
void fn_7F37A954(Vec4* at, s32 range) {
    at->x -= range;
    at->y -= range;
    at->z -= range;
    at->x += ((u32)Random() >> 8) % (u32)(range * 2);
    at->y += ((u32)Random() >> 8) % (u32)(range * 2);
    at->z += ((u32)Random() >> 8) % (u32)(range * 2);
}

void fn_7F37AAC0(WatcherWork* work, const Vec4* at, s32 flags) {
    s32 every;

    if (gSnakeStatus & 0x8000) {
        return;
    }
    if (work->mActs->mTraits & 8) {
        every = 4;
    } else if (work->mActs->mTraits & 0x10) {
        every = 10;
    } else {
        every = 2;
    }
    if (work->x330_ & 0x80000) {
        if (work->x3dc_ < 10 && work->x3dc_ % every == 0) {
            fn_7F12BB10(work->mActs, flags, at);
            work->x28c_++;
        }
    } else if (gVBlankTotal % every == 0 && ((Random() >> 8) & 3) == 0) {
        fn_7F12BB10(work->mActs, flags, at);
        work->x28c_++;
    }
}

void fn_7F37ABD8(WatcherWork* work) {
    if (work->x28c_ < work->mShots && work->x186_ != 0) {
        s32 way = fn_7F379FC0(work->mControl->mTurn.y, work->x184_);
        Vec4 at;
        f32 distance;

        if (way < -90 || way > 90) {
            return;
        }
        at = lbl_80580A90;
        distance = VecDistance(&at, &work->mControl->mPosition);
        if (distance > 6000.0f) {
            fn_7F37A954(&at, distance / 5.0f);
            fn_7F37AAC0(work, &at, 4);
        } else if (distance > 2000.0f) {
            fn_7F37A954(&at, distance / 20.0f);
            fn_7F37AAC0(work, &at, 0);
        } else {
            fn_7F37AAC0(work, NULL, 0);
        }
    }
}

s32 fn_7F37AD0C(const WatcherLook* look, WatcherWork* work, const Vec4* at) {
    Vec4 way;
    Vec4 eye;
    s32 pitch;

    MatrixReadPlace(&work->mActs->mBody->mObject->mParts[12].mMatrix, &eye);
    PSVEC4Subtract(at, &eye, &way);
    if (VecLength(&way) > look->mLength) {
        return 0;
    }
    if (AngleBetween(look->mYaw, VecYaw(&way)) > look->mWidth) {
        return 0;
    }
    pitch = AngleWay(look->mPitch, VecPitch(&way));
    if (pitch > 0x200 || pitch < -0x200) {
        return 0;
    }
    return 1;
}

s32 fn_7F37ADF4(WatcherWork* work) {
    if (gNikitaState[0] == 1) {
        Vec4 way;

        PSVEC4Subtract(&work->mControl->mPosition, &gNikitaPlace, &way);
        if (VecLength(&way) < 1500.0f) {
            return 1;
        }
        if (fn_7F37AD0C((WatcherLook*)&work->mRadar, work, &gNikitaPlace)) {
            return 1;
        }
    }
    return 0;
}

void fn_7F37AE88(WatcherPoint* to, WatcherSquad* squad) {
    s32 place;

    if (squad->mWantedMap == 0) {
        to->mPlace = lbl_80580B20;
        to->mAt = gSnakePosition;
        to->mMap = gSnakeControl->mMap;
        return;
    }
    place = fn_7F1025F8(squad->mWantedMap, &squad->mWanted, -1);
    if (PlaceZone(place) == 0xFF) {
        to->mPlace = lbl_80580B20;
        to->mAt = gSnakePosition;
        to->mMap = gSnakeControl->mMap;
    } else {
        to->mPlace = place;
        to->mAt = squad->mWanted;
        to->mMap = squad->mWantedMap;
    }
}

void fn_7F37AFA8(WatcherWork* work, s32 sound, s32 r5) {
    s32 voice;

    if (GameStatus(0x80000000)) {
        return;
    }
    if (work->mStormSquad->mSoundWait > 0) {
        return;
    }
    if (sound == 0x134 && work->mStormSquad->mSoundPlace == lbl_80580B20) {
        return;
    }
    voice = sound + work->mActs->mFiles->x18_[3] % 4;
    switch (voice) {            /* two that nobody says (a guess) */
    case 0x139:
        break;
    case 0x13A:
        voice = 0x139;
        break;
    case 0x138:
        voice = 0x139;
        break;
    }
    SoundPlayAt(voice, &work->mControl->mPosition, 0);
    work->mStormSquad->mSound = sound;
    work->mStormSquad->mSoundWait = 1200;
    if (sound == 0x134) {
        work->mStormSquad->mSoundPlace = lbl_80580B20;
    }
}
