#include "Engine/Ease.h"
#include "Engine/GameState.h"
#include "Engine/NameHash.h"
#include "Engine/Script.h"
#include "Engine/Transform.h"
#include "Engine/Vector.h"
#include "Game/Cartridges.h"
#include "Game/Effects.h"
#include "Game/Ground.h"
#include "Game/GuardTools.h"
#include "Game/GunShots.h"
#include "Game/Hanging.h"
#include "Game/Items.h"
#include "Game/JailGuard.h"
#include "Game/Map.h"
#include "Game/MapBoxes.h"
#include "Game/SoundPlace.h"
#include "Game/Spots.h"
#include "Game/SquadCommand.h"
#include "Game/SquadMembers.h"
#include "Game/Status.h"
#include "Game/Walls.h"
#include "Game/Watcher.h"
#include "Sdk/MTX.h"

/* What the guards' acts and thoughts have in common: small questions about a guard, zones and ways, his targets, what was done to him,
 * where he aims, his shot, and what he sees. */

s32 fn_7F12928C(WatcherActs* acts) {
    if (fn_7F170398() & 0x40000) {
        return 1;
    }
    return (acts->mTraits & 0x800000) != 0;
}

void fn_7F1292D0(WatcherWork* work) {
    if (work->x254_ & 0x10000) {
        fn_7F1298AC(work);
        work->x254_ &= ~0x10000;
    }
}

void fn_7F129314(WatcherWork* work) {
    WatcherActs* acts = work->mActs;

    if (--acts->xfd2_ < 0) {
        Vec4* at;

        acts->xfd2_ = (s32)(at = NULL);
        if (acts->xfd0_ & 1) {
            if (acts->xfd0_ & 2) {
                at = &work->mActs->mAimAt;
            }
            fn_7F12BB10(work->mActs, 0, at);
            work->mActs->xfd2_ = 4;
        }
    }
}

s32 fn_7F129390(void) {
    if (fn_7F16F948() > lbl_80571120 / 4 * 3) {
        return 1;
    }
    return gState->x13e_ == 2;
}

s32 fn_7F1293F0(void) {
    return SnakeStatus(0x8000000002LL, 0x8000000000004000LL) != 0;
}

void fn_7F129438(WatcherWork* work, Vec4* at, s32 map) {
    work->mStart = *at;
    work->mStartMap = map;
}

s32 fn_7F129460(WatcherActs* acts) {
    if ((acts->mTraits & 2) && !(acts->mTraits & 0x20000) && !(acts->mTraits & 0x20)) {
        return 1;
    }
    return 0;
}

s32 fn_7F12948C(WatcherActs* acts) {
    if ((acts->mTraits & 1) && !(acts->mTraits & 0x20000)) {
        return 1;
    }
    return 0;
}

s32 fn_7F1294B0(WatcherWork* work) {
    s32 distance;

    if (fn_7F16F65C(work, 8, &distance) == NULL) {
        return 0;
    }
    return distance <= work->x234_;
}

s32 fn_7F129510(WatcherWork* work, s32 name, u64 wanted, u64 unwanted) {
    WatcherThing thing;
    WatcherWork* other = fn_7F16E968(name);
    Control* control;

    if (other == NULL) {
        return 0;
    }
    if (wanted != -1LL) {
        if (!(other->mActs->mFlags & wanted)) {
            return 0;
        }
    }
    if (other->mActs->mFlags & unwanted) {
        return 0;
    }
    control = other->mControl;
    fn_7F130060(&thing, &control->mPosition, &control->mPlace, 0, &control->mMap);
    fn_7F12C12C(work, &thing);
    if (thing.mSeen == 3 && thing.mDistance < work->mLookLength) {
        return 1;
    }
    return 0;
}

void fn_7F129620(Vec4* at) {
    f32 x, y, z;

    x = at->x - gSnakePosition.x;
    if (x > 750.0f || x < -750.0f) {
        return;
    }
    z = at->z - gSnakePosition.z;
    if (z > 750.0f || z < -750.0f) {
        return;
    }
    y = at->y - gSnakePosition.y;
    if (y < -1250.0f || y > 0.0f) {
        return;
    }
    if (fn_7F10B744(gSnakeControl->mMap, at, &gSnakePosition, 15, 16, 16)) {
        return;
    }
    gSnakeStatus |= 0x400000000000LL;
}

void fn_7F129704(WatcherWork* work, s32 patrol) {
    WatcherWay* way = work->mWay;

    fn_7F12FE0C(way, patrol);
    way->mPatrol = patrol;
    way->mNow = 0;
}

void fn_7F129744(WatcherWork* work, s32 patrol) {
    WatcherWay* way = work->mWay2;

    fn_7F12FE0C(way, patrol);
    way->mPatrol = patrol;
    way->mNow = 0;
}

s32 fn_7F129784(const Vec4* at, s32 zone, u32 map) {
    MapZone* from;
    u8* next;
    s32 i;
    s32 number;

    from = fn_7F033764(map, zone);
    next = from->mNext;
    for (i = 0; i < 6; i++) {
        number = *next++;
        if (number == 0xFF) {
            break;
        }
        if (!fn_7F101B2C(from->mNextFlags[i])) {
            if (fn_7F10377C(map, at, number)) {
                return number;
            }
        }
    }
    return -1;
}

static Vec4 sDoorStep = {1049.9f, 0.0f, 510.3f, 0.0f};

void fn_7F12981C(ZoneDoor* door, s32 isAt, Vec4* to, s32* yaw) {
    Vec4* step = &lbl_7F493220;
    Angles angles;

    switch (isAt) {
    case 0:
        step = &sDoorStep;
        *yaw = (door->mAngle - 0x400) & 0xFFF;
        break;
    }
    angles.x = 0;
    angles.y = door->mAngle;
    angles.z = 0;
    TransformMake(&door->mPosition, &angles);
    TransformPoints(step, to, 1);
}

void fn_7F1298AC(WatcherWork* work) {
    SpotList* spots = SpotListGet(work->x264_);

    if (spots != NULL) {
        spots->mValue &= ~0x10000000;
    }
}

s32 fn_7F1298E4(WatcherWork* work, WatcherNoise* noise, s32* distance, s32* yaw) {
    Vec4 way;
    Vec4 eyes;
    Vec4* from;
    s32 length, angle, far, width, pitch;

    if (work->mSquad->mFlags & 0x800000) {
        return 0;
    }
    if (work->x188_ & 1) {
        return 0;
    }
    if (work->mActs->mFlags & 0x1000) {
        return 0;
    }
    if (fn_7F1328E4(work->mControl->mPlace, noise->mPlace)) {
        return 0;
    }
    MatrixReadPlace(&work->mActs->mBody->mObject->mParts[12].mMatrix, &eyes);
    from = &eyes;
    if (noise->mFlags & 0x100) {
        from->x -= gFromHead.x;
        from->y -= gFromHead.y;
        from->z -= gFromHead.z;
    }
    PSVEC4Subtract(noise, from, &way);
    length = fn_7F17413C(&way);
    *distance = length;
    angle = fn_7F174188(&way);
    *yaw = angle;
    if ((noise->mFlags & 0x40) && work->mFace.mGoggles != 2) {
        width = work->mLookWidth;
        far = work->mLookLength / 4;
    } else {
        far = work->mLookLength;
        width = work->mLookWidth;
    }
    if (length > far) {
        return 0;
    }
    if (eyes.y < noise->mAt.y) {
        return 0;
    }
    if (fn_7F1743E8(work->mLookYaw, angle) > width) {
        return 0;
    }
    pitch = fn_7F1741D8(&way) - 0x400;
    pitch = AngleWay(work->mLookPitch, pitch);
    if (pitch > 0x200 || pitch < -0x200) {
        return 0;
    }
    if (fn_7F129B3C(work->mControl->mMap, &eyes, &noise->mAt)) {
        return 0;
    }
    if (gSnakeStatus & 0x4000) {
        if (fn_7F12D3A0(&noise->mAt, &gSnakePosition, 500)) {
            return 0;
        }
    }
    return 1;
}

s32 fn_7F129B3C(s32 map, const Vec4* from, const Vec4* to) {
    return fn_7F10B744(map, from, to, 15, 0x10000, 0x14000);
}

s32 fn_7F129B6C(s32 map, const Vec4* from, const Vec4* to) {
    return fn_7F10B744(map, from, to, 15, 0x20, 0x20);
}

void fn_7F129B98(s32* call) {
    ScriptArgs args;

    if (call[0] != 0) {
        if (call[1] == 0) {
            fn_7F174790(call[0], NULL);
        } else {
            args.mCount = call[1];
            args.mValues = &call[2];
            fn_7F174790(call[0], &args);
        }
    }
}

void fn_7F129BF4(WatcherWork* work) {
    WatcherWay* way = work->mWay;
    Vec4 at;

    if (way->mPatrolBefore != way->mPatrol) {
        fn_7F129704(work, way->mPatrolBefore);
        at.x = way->mPoints[way->mNow].x;
        at.y = 1000.0f + way->mPoints[way->mNow].y;
        at.z = way->mPoints[way->mNow].z;
        fn_7F10574C(work->mControl->mMap, (BoxWatch*)(work->mControl + 1));
        fn_7F024198(work->mControl, &at, way->mMaps[way->mNow]);
        TransformMake(&work->mControl->mPosition, &work->mControl->mRotation);
        fn_7F0429C4(work->mActs->mBody);
    }
}

void fn_7F129CB0(WatcherWork* work, const Vec4* at, s32 map) {
    fn_7F10574C(work->mControl->mMap, (BoxWatch*)(work->mControl + 1));
    fn_7F024198(work->mControl, at, map);
    TransformMake(&work->mControl->mPosition, &work->mControl->mRotation);
    fn_7F0429C4(work->mActs->mBody);
}

void fn_7F129D18(Body* body, Control* control, s32 place, s32 most) {
    if (gShownGrounds & control->mMap) {
        Object* object = body->mObject;

        if (ChannelsMissBoxAll(&object->mMatrix, &object->mMax, &object->mMin) >= 0) {
            return;
        }
    }
    fn_7F129D8C(control, place, most);
}

void fn_7F129D8C(Control* control, s32 place, s32 most) {
    s32 next;
    MapZone* zone;
    Vec4 at;

    next = ZoneWayOutOfSight(place, control->mPlace, most);
    if (next != control->mPlace && !fn_7F12D0BC(next)) {
        zone = ZoneAt(PlaceMap(next), PlaceZone(next));
        at.x = zone->x;
        at.y = 1000.0f + zone->y;
        at.z = zone->z;
        fn_7F10574C(control->mMap, (BoxWatch*)(control + 1));
        fn_7F024198(control, &at, MapBitAgain(PlaceMap(next)));
        if (control->mBody != NULL) {
            TransformMake(&control->mPosition, &control->mRotation);
            fn_7F0429C4(control->mBody);
        }
    }
}

/* The direction from one zone's middle to the other's. */
static s32 PlaceYaw(s32 from, s32 to) {
    Vec4 start, end;
    MapZone* zone1;
    MapZone* zone2;

    zone1 = fn_7F033764(MapBitAgain(PlaceMap(from)), PlaceZone(from));
    zone2 = fn_7F033764(MapBitAgain(PlaceMap(to)), PlaceZone(to));
    start.x = zone1->x;
    start.y = zone1->y;
    start.z = zone1->z;
    end.x = zone2->x;
    end.y = zone2->y;
    end.z = zone2->z;
    return fn_7F17427C(&start, &end);
}

static s32 ZoneYaw(s32 from, s32 to, s32 map) {
    Vec4 start, end;
    MapZone* zone1;
    MapZone* zone2;

    zone1 = fn_7F033764(map, from);
    zone2 = fn_7F033764(map, to);
    start.x = zone1->x;
    start.y = zone1->y;
    start.z = zone1->z;
    end.x = zone2->x;
    end.y = zone2->y;
    end.z = zone2->z;
    return fn_7F17427C(&start, &end);
}

s32 fn_7F129F98(s32 place, s32 yaw) {
    MapZone* from;
    u8* next;
    u8 best, number;
    s32 least, zone, map, i, turn, way;
    u32 at = place;

    zone = PlaceZone(at);
    map = PlaceMapBit(at);
    from = PlaceZoneAt(place);
    next = from->mNext;
    best = 0xFF;
    least = 50000;
    for (i = 0; i < 6; i++) {
        number = *next++;
        if (number == 0xFF) {
            break;
        }
        way = ZoneYaw(zone, number, map);
        turn = fn_7F1743E8(yaw, way);
        if (fn_7F101B2C(from->mNextFlags[i])) {
            turn = 5000;
        }
        if (turn < least) {
            least = turn;
            best = number;
        }
    }
    return fn_7F0337D4(map, best, best);
}

typedef struct ZoneWay {
    s16 mZone;
    s16 mYaw;
} ZoneWay;

s32 fn_7F12A080(s32 zone, s32 isLast, s32 map) {
    s32 best;
    ZoneWay ways[6];
    ZoneWay other;
    s32 k;
    s32 way;
    s32 count;
    u8* next;
    s32 i;
    s32 number;
    s32 widest;

    next = fn_7F033764(map, zone)->mNext;
    for (i = 0; i < 6; i++) {
        number = *next++;
        if (number == 0xFF) {
            break;
        }
        ways[i].mYaw = ZoneYaw(zone, number, map);
        ways[i].mZone = number;
    }
    count = i;
    for (; i > 0; i--) {
        for (k = 0; k < i - 2; k++) {
            if (ways[k].mYaw > ways[k + 1].mYaw) {
                other = ways[k];
                ways[k] = ways[k + 1];
                ways[k + 1] = other;
            }
        }
    }
    for (k = 0, best = 0, widest = 0; k < count - 1; k++) {
        way = AngleFromTo(ways[k].mYaw, ways[k + 1].mYaw);
        if (way > widest) {
            widest = way;
            best = k;
        }
    }
    if (isLast == 0) {
        return ways[best].mZone;
    }
    best++;
    if (best >= count) {
        best = 0;
    }
    return ways[best].mZone;
}

s32 fn_7F12A1E0(WatcherWork* work, s32 isSecond) {
    s32 least;
    s32 next;
    s32 zones[5];
    s32 n;
    s32 i;
    s32 k;
    s32 way;
    s32 longest;
#ifdef __MWERKS__
    s32 order[5];           /* one too few: with four zones in sight the way's end, a 0, lands in zones[0], which nothing reads again */
#else
    s32 order[6];
#endif
    s32 back;
    s32 best;
    s32 count;

    count = 0;
    work->x2b8_ = work->mControl->mMap;
    zones[0] = work->mControl->mPlace & 0xFF;
    for (i = 0; i < 4; i++) {
        next = fn_7F1328C4(work->mControl->mPlace)->mSeenFrom[i];
        if (next == 0xFF) {
            break;
        }
        if (ZoneDoorOnWay(work->mControl->mPlace, fn_7F0337D4(work->mControl->mMap, next, next)) == NULL) {
            zones[count + 1] = next;
            count++;
        }
    }
    if (count == 0) {
        return 0;
    }
    if (count == 1) {
        if (isSecond == 0) {
            work->x2ae_[0] = zones[1];
            return count;
        }
        return 0;
    }
    for (n = 0; n < count + 1; n++) {
        gZoneLengths[n][n] = 0;
        for (k = n + 1; k < count + 1; k++) {
            gZoneLengths[n][k] = fn_7F103A48(work->mControl->mMap, zones[n], zones[k]);
            gZoneLengths[k][n] = gZoneLengths[n][k];
        }
    }
    fn_7F17465C(count + 1, order);
    for (n = 0; n < count + 1; n++) {
    }
    least = 0xFF;
    best = 0;
    for (i = 1; i < count + 1; i++) {
        back = 0;
        way = 0;
        for (k = 0; k < i; k++) {
            way += gZoneLengths[order[k]][order[k + 1]];
        }
        way += gZoneLengths[order[k]][order[0]];
        if (order[0] != order[i + 1]) {
            back += gZoneLengths[order[0]][order[i + 1]];
            for (k = i + 1; k < count + 1; k++) {
                back += gZoneLengths[order[k]][order[k + 1]];
            }
        }
        longest = way > back ? way : back;
        if (longest < least) {
            least = longest;
            best = i;
        }
    }
    if (isSecond == 0) {
        for (i = 0; i < best; i++) {
            work->x2ae_[i] = zones[order[i + 1]];
        }
        return i;
    }
    for (i = 0; i < count - best; i++) {
        work->x2ae_[i] = zones[order[best + i + 1]];
    }
    return i;
}

s32 fn_7F12A548(WatcherWork* work) {
    s32 i, next;
    s32 count = 0;

    work->x2b8_ = work->mControl->mMap;
    for (i = 0; i < 4; i++) {
        next = fn_7F1328C4(work->mControl->mPlace)->mSeenFrom[i];
        if (next == 0xFF) {
            break;
        }
        work->x2ae_[count] = next;
        count++;
    }
    work->x2ac_ = 0;
    return count;
}

s32 fn_7F12A5CC(Control* control, Control* from) {
    s32 place;
    u32 away;
    s32 i;
    u32 map;
    s32 zone;
    s32 next;
    s32 yaw;
    s32 best;
    s32 way;
    u32 map2;
    s32 zone2;

    map = MapBitAgain(PlaceMap(control->mPlace));
    map2 = MapBitAgain(PlaceMap(from->mPlace));
    zone = PlaceZone(control->mPlace);
    zone2 = PlaceZone(from->mPlace);
    if (map != map2) {
        yaw = fn_7F17427C(&control->mPosition, &from->mPosition);
    } else if (zone == zone2) {
        yaw = fn_7F17427C(&control->mPosition, &from->mPosition);
    } else {
        way = fn_7F102E6C(control->mPlace, from->mPlace);
        yaw = PlaceYaw(control->mPlace, way);
    }
    away = fn_7F129F98(control->mPlace, (yaw + 0x800) & 0xFFF);
    best = 0xFF;
    for (i = 0; i < 4; i++) {
        next = fn_7F1328C4(control->mPlace)->mSeenFrom[i];
        if (next == 0xFF) {
            break;
        }
        place = fn_7F0337D4(map, next, next);
        if (ZoneDoorOnWay(control->mPlace, place) == NULL) {
            best = next;
            place = fn_7F102D94(map, zone, next);
            if (map == MapBitAgain(PlaceMap(away)) && place == PlaceZone(away)) {
                return next;
            }
        }
    }
    if (best == 0xFF) {
        return PlaceZone(control->mPlace);
    }
    return PlaceZone(control->mPlace);
}

s32 fn_7F12A748(WatcherWork* work) {
    return fn_7F103AB8(work->mControl->mPlace, work->mGoal.mPlace);
}

s32 fn_7F12A774(s32 zone, s32 which, s32 map) {
    MapZone* at = fn_7F033764(map, zone);

    if (which == 5 && (at->mFlags & 0x8000)) {
        return 0xFF;
    }
    return at->mNext[which];
}

void fn_7F12A7D0(Vec4* to, s32 zone, s32 map) {
    MapZone* at = fn_7F033764(map, zone);

    to->x = at->x;
    to->y = at->y;
    to->z = at->z;
}

s32 fn_7F12A818(Vec4* from, s32 zone, s32 map) {
    Vec4 middle;
    MapZone* at = fn_7F033764(map, zone);

    middle.x = at->x;
    middle.y = at->y;
    middle.z = at->z;
    return fn_7F17427C(from, &middle);
}

s32 fn_7F12A86C(Control* control, f32 length) {
    Vec4 at;
    Vec4 way;
    f32 height;
    s32 slope;

    if (control->mFloor == NULL) {
        return 0;
    }
    TransformMake(&control->mPosition, &control->mRotation);
    at.x = at.y = 0.0f;
    at.z = length;
    TransformPoints(&at, &at, 1);
    fn_7F1070C0(&height, &at, control->mFloor);
    way.x = height - control->mGround;
    way.z = length;
    slope = -VecYaw(&way);
    if (slope < -0x800) {
        slope += 0x1000;
    }
    return slope;
}

void fn_7F12A928(WatcherActs* acts, s32 r4, s32 what) {
    acts->mFace->mMarks = what;
    acts->mFace->mMarks |= 0x20000000;
    fn_7F22DA88(acts->mMarks, acts->mFace->mMarks);
}

void fn_7F12A96C(Control* control) {
    s32 way = AngleWay(control->mTurn.y, control->mRotation.y);

    if (way > 0x80) {
        way = 0x80;
    } else if (way < -0x80) {
        way = -0x80;
    }
    control->mTurn.z = way;
}

void fn_7F12A9C0(WatcherWork* work) {
    WatcherActs* acts = work->mActs;

    if (acts->mFlags & 0x8000) {
        fn_7F2D2900(acts->mShake, 0);
    } else if (acts->mFlags & 0x20000) {
        fn_7F2D2900(acts->mShake, 1);
    } else if (acts->mFlags & 0x10000) {
        fn_7F2D2900(acts->mShake, 2);
    } else {
        fn_7F2D2900(acts->mShake, -1);
    }
    if (acts->mFlags & 0x4000000) {
        if (acts->mHitPart == 2 || acts->mHitPart == 12 || acts->mHitPart == 0 || acts->mHitPart == 1) {
            fn_7F2D2D64(acts->mShake, -1);
        } else {
            fn_7F2D2D64(acts->mShake, acts->mHitPart);
        }
    }
    fn_7F2D1DE0(acts->mShake);
}

s32 fn_7F12AAE8(WatcherWork* work) {
    if (work->mSnakeDistance > 2500) {
        return 0;
    }
    if (!(gSnakeStatus & 0x800)) {
        return 0;
    }
    if (AngleBetween(work->x184_, gSnakeControl->mRotation.y) >= 0x600) {
        return 1;
    }
    return 0;
}

void fn_7F12AB7C(Target* target, s32 size) {
    TargetSetSize(target, &gWatcherSizes[size]);
}

static Vec4 sBlowWay = {0.0f, -100.0f, 100.0f, 0.0f};
static Vec4 sBlowSize = {500.0f, 500.0f, 500.0f, 0.0f};

s32 fn_7F12ABAC(WatcherActs* acts, s32 motion) {
    Vec4* size = &sBlowSize;
    Vec4* push = &sBlowWay;
    Target* target = &acts->mPunch;
    TargetDamage* damage = &acts->mPunchDamage;
    s32 part = 15;
    Vec4 way;
    u64 kind = 0x100000000LL;

    switch (motion) {
    case 85:
        part = 14;
        break;
    case 132:
    case 133:
    case 134:
    case 135:
    case 375:
        kind = 0x40000000000000LL;
        push = &lbl_7F493220;
        part = 0;
        break;
    case 86:
        part = 16;
        break;
    case 87:
        part = 20;
        break;
    case 88:
        part = 6;
        break;
    case 89:
        part = 10;
        break;
    case 78:
        part = 16;
        break;
    case 250:
        part = 10;
        break;
    case 247:
        part = 16;
        break;
    }
    TargetInit(target, 0x1000000, 0, 1, size, &lbl_7F493220);
    TargetSetKind(target, kind | 0x1000000000000000LL);
    TargetSetMatrixPlace(target, &acts->mBody->mObject->mParts[part].mMatrix, gCurrentMap);
    TransformMake(&acts->mControl->mPosition, &acts->mControl->mRotation);
    TransformDirections(push, &way, 1);
    TargetSetDamage(target, damage, 0, 0xFF, 0, 5, &way);
    TargetAdd(target);
    return 0;
}

static Vec4 sFlyOffset = {0.0f, 200.0f, 0.0f, 0.0f};
static Vec4 sFlyWay = {0.0f, 200.0f, 600.0f, 0.0f};
static Vec4 sFlySize = {300.0f, 300.0f, 300.0f, 0.0f};

s32 fn_7F12AD6C(Target* target, TargetDamage* damage, Body* body, Control* control, s32 kind) {
    Vec4 way;
    Vec4* offset = &lbl_7F493220;
    Vec4* size = &sFlySize;
    Vec4* push = &lbl_7F493220;
    s32 part = 0;
    s32 flags = 0x1000000;
    u64 bits = 0x1000000000000000LL;

    if (kind == 0) {
        flags |= 0x10040000;
        push = &sFlyWay;
        part = 20;
        bits |= 0x1000000000000LL;
    } else if (kind == 1) {
        bits |= 0x200000000LL;
        offset = &sFlyOffset;
    } else if (kind == 2) {
        offset = &sFlyOffset;
        bits |= 0x1000000000000LL;
    }
    TargetInit(target, flags, 0, 2, size, offset);
    TargetSetKind(target, bits);
    TargetSetMatrixPlace(target, &body->mObject->mParts[part].mMatrix, gCurrentMap);
    TransformMake(&control->mPosition, &control->mRotation);
    TransformDirections(push, &way, 1);
    TargetSetDamage(target, damage, 0, 0xFF, 0, 0, &way);
    TargetAdd(target);
    return 0;
}

void fn_7F12AEC8(WatcherActs* acts, Target* target, s32 isLight) {
    Target* attack = &acts->mPunch;
    TargetDamage* damage = &acts->mPunchDamage;

    TargetInit(attack, 0x1000000, 0, 2, &lbl_7F493220, &lbl_7F493220);
    switch (isLight) {
    case 0:
        TargetSetKind(attack, 0x1001000000000000LL);
        break;
    }
    TargetSetDamage(attack, damage, 0, 0xFF, 0, 0, &lbl_7F493220);
    TargetAdd(attack);
    TargetAimAt(attack, target);
}

void fn_7F12AF70(WatcherWork* work) {
    WatcherHits* hits = &work->mActs->mHits;
    s32 i;

    hits->mLife = hits->mLifeFull;
    hits->mFaint = hits->mFaintFull;
    hits->xf08_ = hits->xf00_;
    hits->mWake = hits->mWakeFull;
    hits->xf0e_ = 0;
    hits->xf10_ = 0;
    hits->mSleepTime = 0;
    hits->xf14_[0] = 0;
    hits->xf14_[1] = 0;
    hits->xf14_[2] = 0;
    hits->xf14_[3] = 0;
    hits->xf14_[4] = 0;
    hits->xf14_[5] = 0;
    hits->xf14_[6] = 0;
    hits->xf14_[7] = 0;
    for (i = 0; i < 4; i++) {
        hits->xf1c_[i] = hits->xf1c_[i + 4];
    }
    work->mActs->mFace->mStars = 0;
}

TargetParts* TargetPartsFind(Target* target, s32 order) {
    TargetParts* parts;

    for (parts = target->mParts; parts != NULL; parts = parts->mNext) {
        if (parts->mOrder == order) {
            return parts;
        }
    }
    return NULL;
}

/* Which of xf1c_ goes for a part: 0: the head, 1, 2: the body (a guess) */
static s32 PartGroup(s32 order, s32 number) {
    if (order == 1) {
        return number != 0;
    }
    return order == 2 ? 2 : 1;
}

#define KINDS_DART 0x800000004801CLL
#define KINDS_NOTHING 0x2080000000002LL
#define KINDS_NEAR 0x803031304E01CLL

static s32 WatcherLooksHit(WatcherWork* work) {
    s32 group;
    TargetParts* parts;
    WatcherHits* hits = &work->mActs->mHits;
    s32 order;
    Target* target;
    s32 i;

    for (order = 1; order < 4; order++) {
        parts = TargetPartsFind(&hits->mTarget, order);
        if (parts != NULL && !(parts->mFlags & kTargetOff)) {
            target = parts->mTargets;
            i = parts->mCount;
            while (--i >= 0) {
                if (target->mHit & 1) {
                    group = PartGroup(order, parts->mCount - 1 - i);
                    if ((target->mKind & KINDS_DART) && work->mActs->xf1c_[group] > 0) {
                        return 0;
                    }
                    if (target->mKind & KINDS_NOTHING) {
                        return 0;
                    }
                    if (target->mKind & 0x203E0) {
                        work->mActs->xef8_ = 4;
                    } else {
                        work->mActs->xef8_ = 1;
                    }
                    if ((target->mKind & KINDS_NEAR) && work->mSnakeDistance < work->mLookLength) {
                        work->x324_ |= 0x800;
                    }
                    return 1;
                }
                target++;
            }
        }
    }
    if (hits->mTarget.mHit & 1) {
        if (hits->mTarget.mKind & KINDS_NOTHING) {
            return 0;
        }
        if ((hits->mTarget.mKind & KINDS_DART) && work->mActs->xf1c_[1] > 0) {
            return 0;
        }
        if (hits->mTarget.mKind & 0x10000000000000LL) {
            work->mActs->xef8_ = 7;
        } else if (hits->mTarget.mKind & 0x480000000000000LL) {
            work->mActs->xef8_ = 9;
        } else {
            work->mActs->xef8_ = 1;
        }
        if ((hits->mTarget.mKind & KINDS_NEAR) && work->mSnakeDistance < work->mLookLength) {
            work->x324_ |= 0x800;
        }
        return 1;
    }
    if (work->mActs->mFlags & 0x800000000000LL) {
        work->mActs->xef8_ = 4;
        return 1;
    }
    if (work->mActs->mTouch.mOther != NULL) {
        if (work->mActs->mTouch.xc_ & 0x1000) {
            work->mActs->xef8_ = 6;
            work->x324_ |= 0x800;
            return 1;
        }
        if (work->mActs->mTouch.xc_ & 0x8000) {
            work->mActs->xef8_ = 5;
            work->x324_ |= 0x800;
            return 1;
        }
    }
    if (work->mActs->mFlags & 0x400000000LL) {
        work->mActs->xef8_ = 3;
        return 1;
    }
    if (work->mActs->mFlags & 0x400000000000LL) {
        work->mActs->xef8_ = 8;
        return 1;
    }
    if ((u64)(s64)work->mActs->mTouchFlags & 0x100) {
        work->mActs->xef8_ = 10;
        return 1;
    }
    if (work->mActs->mTouchBox.mHit & 0x80) {
        work->mActs->xef8_ = 1;
        work->x324_ |= 0x800;
        return 1;
    }
    return 0;
}

static s32 WatcherIsCalled(WatcherWork* work) {
    if ((work->mActs->mTraits & 0x1000000) && (work->x320_ & 0x10000)) {
        work->mActs->xef8_ = 11;
        return 1;
    }
    return 0;
}

s32 fn_7F12B4F0(WatcherWork* work) {
    if (WatcherLooksHit(work)) {
        if (work->x254_ & 0x200) {
            work->x324_ &= ~0x800;
        }
        return 1;
    }
    if (WatcherIsCalled(work)) {
        if (work->x254_ & 0x200) {
            work->x324_ &= ~0x800;
        }
        return 1;
    }
    return 0;
}

s32 fn_7F12B578(WatcherWork* work) {
    work->mState->mPlace = fn_7F1025F8(work->mControl->mMap, &work->mState->mAt, work->mState->mPlace);
    if (fn_7F1027E8(work->mState->mPlace, work->mGoal.mPlace) <= 1) {
        return 1;
    }
    return 0;
}

static s16 sJerks[6] = {16, 64, 128, 192, 256, 128};

void fn_7F12B5E0(WatcherWork* work) {
    Angles angles;

    work->mActs->mJerk--;
    angles.x = -sJerks[work->mActs->mJerk];
    angles.z = angles.y = 0;
    BodyTurnBone(work->mActs->mBody, &angles, 1);
    angles.x = sJerks[work->mActs->mJerk];
    BodyTurnBone(work->mActs->mBody, &angles, 11);
    BodyTurnBone(work->mActs->mBody, &angles, 3);
    BodyTurnBone(work->mActs->mBody, &angles, 7);
}

void fn_7F12B6A8(WatcherWork* work) {
    if (gSnakeStatus & 1) {
        work->mActs->mAimAt = lbl_80580A90;
    } else {
        MatrixReadPlace(&SnakeActorPtr->mObject->mParts[gSnakeStatus & 0x20 ? 0 : 12].mMatrix, &work->mActs->mAimAt);
    }
}

void fn_7F12B764(WatcherWork* work) {
    Vec4 to = work->mActs->mAimAt;
    Vec4 from;

    if (work->mActs->mFlags & 0x8000000) {
        to.y += 200.0f;
    }
    MatrixReadPlace(&work->mActs->mBody->mObject->mParts[11].mMatrix, &from);
    if (work->x334_ & 0x20000) {
        AimEase(&from, work->mControl->mRotation.y, &to, &work->mActs->mAimTurn);
    } else {
        AimEaseLimited(&from, work->mControl->mRotation.y, &to, &work->mActs->mAimTurn);
    }
    BodyTurnWaist(work->mActs->mBody, &work->mActs->mAimTurn, work->mControl->mRotation.y, 15);
}

/* right, left, up, down */
static s16 sLimitsAll[4] = {2047, 2047, 2047, 2047};
static s16 sLimits[4] = {1024, 1024, 768, 768};
static s16 sLimitsLow[4] = {1024, 1024, 768, 384};
extern s16* sLimitsNow;             /* 805710D8 */

void fn_7F12B868(WatcherWork* work) {
    WatcherActs* acts = work->mActs;
    s32 step = 0;
    s32 bones;
    Vec4 to;
    Vec4 from;

    if (work->x334_ & 0x1AF00) {
        to.x = acts->mAimAt.x;
        to.y = acts->mAimAt.y;
        to.z = acts->mAimAt.z;
        from.y = acts->mBody->mObject->mParts[11].mMatrix.mRow[3].y;
        from.x = work->mControl->mPosition.x;
        from.z = work->mControl->mPosition.z;
        if (!(work->x334_ & 0x8600)) {
            to.y = from.y;
        }
        if (work->x334_ & 0x2000) {
            step = 10;
        }
        if (work->x334_ & 0x20000) {
            sLimitsNow = sLimitsAll;
        } else if (work->x334_ & 0x40000) {
            sLimitsNow = sLimitsLow;
        } else {
            sLimitsNow = sLimits;
        }
        if (work->x334_ & 0x800) {
            AimEaseToYaw(&from, work->mControl->mRotation.y, acts->mYawBefore, acts->mAimYaw, &acts->mAimTurn, 2, step, sLimitsNow);
            if (work->x130_ == 50 && work->x132_ == 0 && work->mNumber == 1) {
                s32 yaw = 0;        /* what is left of a debug print (a guess) */
            }
        } else {
            AimEaseTo(&from, work->mControl->mRotation.y, acts->mYawBefore, &to, &acts->mAimTurn, 2, step, sLimitsNow);
        }
        bones = 1;
        if (work->x334_ & 0x400) {
            bones |= 0xE;
        } else if (work->x334_ & 0x8000) {
            BodyTurnBone(acts->mBody, &acts->mAimTurn, 3);
            return;
        } else if (work->x334_ & 0x10000) {
            bones |= 0x20;
        } else {
            bones |= 0x26;
        }
        if (acts->mTraits & 0x4000) {
            BodyTurnWaist(acts->mBody, &acts->mAimTurn, work->mControl->mRotation.y, 15);
        } else {
            BodyTurnUpper(acts->mBody, &acts->mAimTurn, work->mControl->mRotation.y, bones, 2);
        }
        work->mActs->xf7c_ = bones;
        if (work->x130_ == 50 && work->x132_ == 0 && work->mNumber == 1) {
            fn_7F17427C(&work->mControl->mPosition, &to);
        }
        if (work->x130_ == 50 && work->x132_ == 0 && work->mNumber == 1) {
            fn_7F173D6C(&acts->mBody->mObject->mParts[11].mMatrix);
        }
    } else {
        Angles* turn = &acts->mAimTurn;

        if (turn->x != 0 || acts->mAimTurn.y != 0) {
            EaseAnglesBy4(turn, &gNoAngles, 2);
            BodyTurnUpper(acts->mBody, &acts->mAimTurn, work->mControl->mRotation.y, work->mActs->xf7c_, 2);
        } else {
            acts->xf7c_ = 0;
        }
    }
}

static Vec4 sMuzzle = {20.0f, -712.0f, 90.0f, 0.0f};
static Vec4 sMuzzleAtHand = {0.0f, 0.0f, 0.0f, 0.0f};

enum {                              /* the guns' models, hashes */
    kGun190AB = 0x190AB,
    kGun191D3 = 0x191D3,
    kGun1C750 = 0x1C750,
    kGun1DA73 = 0x1DA73,
    kGun38D6E6 = 0x38D6E6,
    kGun6174AD = 0x6174AD,
    kGunEB0B98 = 0xEB0B98,
    kMagazine1C1D2 = 0x1C1D2,
    kMagazine544F58 = 0x544F58
};

void fn_7F12BB10(WatcherActs* acts, s32 flags, const Vec4* at) {
    Matrix muzzle;
    Vec4 from;
    Vec4 way;
    Angles angles;
    Matrix* hand;
    s32 kind;

    if (flags & 0x40) {
        hand = &acts->mBody->mObject->mParts[10].mMatrix;
    } else {
        hand = &acts->mBody->mObject->mParts[6].mMatrix;
    }
    muzzle = *hand;
    TransformSet(hand);
    if (acts->mTraits & 0x20000000) {
        TransformPoints(&sMuzzleAtHand, &from, 1);
    } else {
        TransformPoints(&sMuzzle, &from, 1);
    }
    if (at != NULL) {
        PSVEC4Subtract(&from, at, &way);
        fn_7F174234(&way, &angles);
        TransformMake(&from, &angles);
        TransformGet2(&muzzle);
    } else {
        fn_7F173EC4(&from, &muzzle);
    }
    kind = 0;
    if (!(fn_7F1701F4()->mFlags & 0x2000000)) {
        if (!(flags & 0x20)) {
            if (*acts->mFace->xdc_ >= fn_7F132E24(acts->mFiles->mGun) - 3) {
                if (acts->mTraits & 0x4000) {
                    kind = 0x401;
                } else {
                    kind = 0x41;
                }
            } else {
                kind = 1;
            }
        }
        kind |= flags & 0x10 ? 0 : 2;
        kind |= flags & 2 ? 0x10 : 0;
        kind |= flags & 4 ? 0x80 : 0;
    }
    kind |= 0x200;
    if (!(flags & 1)) {
        TransformSet(&muzzle);
        angles.x = fn_7F173B8C(0x80);
        angles.y = fn_7F173B8C(0x80);
        angles.z = 0;
        TransformTurn(&angles);
        TransformGet2(&muzzle);
    }
    if (acts->mTraits & 0x20000000) {
        kind |= 0x8000;
    }
    if (acts->mTraits & 0x10) {
        fn_7F27727C(&muzzle, kind, 1, 25, acts->mTraits & 0x80000000 ? 20 : 40, 20000, 1000, 50);
    } else {
        fn_7F27727C(&muzzle, kind, 1, 25, acts->mTraits & 0x80000000 ? 5 : 10, 20000, 1000, 15);
    }
    if (acts->mFace->mHasMagazine) {
        switch (acts->mFiles->mMagazine) {
        case kMagazine1C1D2:
        case kMagazine544F58:
            fn_7F26E730(hand, acts->mBody, &acts->mControl->mPosition);
            fn_7F260FCC(hand, 0, 0);
            acts->mFace->mMagazineAction.mFlags = 1;
            SoundPlayAt(0xA6, &acts->mControl->mPosition, 1);
            break;
        }
    } else {
        switch (acts->mFiles->mGun) {
        case kGun191D3:
            fn_7F26ED88(hand, acts->mBody, &acts->mControl->mPosition);
            fn_7F2615E8(hand, 0, 0);
            SoundPlayAt(0x2D, &acts->mControl->mPosition, 1);
            break;
        case kGunEB0B98:
            fn_7F26ED88(hand, acts->mBody, &acts->mControl->mPosition);
            fn_7F2615E8(hand, 1, 0);
            SoundPlayAt(0x4A, &acts->mControl->mPosition, 1);
            break;
        case kGun1DA73:
            fn_7F265700(hand, 0, 0);
            SoundPlayAt(0x75, &acts->mControl->mPosition, 1);
            break;
        case kGun38D6E6:
            fn_7F265940(hand, 0, 0);
            SoundPlayAt(0x75, &acts->mControl->mPosition, 1);
            break;
        case kGun1C750:
            fn_7F261930(hand, 1, 0);
            fn_7F26EF98(hand, acts->mBody, &acts->mControl->mPosition);
            SoundPlayAt(0x2E2, &acts->mControl->mPosition, 1);
            break;
        case kGun190AB:
            fn_7F2630F4(hand, 1, 0);
            fn_7F26F8DC(hand, acts->mBody, &acts->mControl->mPosition);
            SoundPlayAt(0xA3, &acts->mControl->mPosition, 1);
            acts->mFace->mGunAction.mFlags = 1;
            break;
        case kGun6174AD:
            fn_7F26299C(hand, 1, 0);
            fn_7F26F6C8(hand, acts->mBody, &acts->mControl->mPosition);
            if (fn_7F0A8C40()) {
                SoundPlayScaled(0xA5, &acts->mControl->mPosition, 1, fn_7F0A8C9C());
            } else {
                SoundPlayAt(0xA5, &acts->mControl->mPosition, 1);
            }
            acts->mFace->mGunAction.mFlags = 1;
            break;
        }
    }
}

void fn_7F12BFFC(Body* body, s32 part, const Vec4* at) {
    Vec4 place;
    Vec4 way;
    Angles angles;
    s32 name = NameHash("m92_bul2");

    FindNearestVertex(&place, &way, body->mObject, part, (Vec4*)at);
    fn_7F174234(&way, &angles);
    angles.x -= 0x400;
    fn_7F2F7610(name, 0, &angles, body, part, &place, 0x200, 4);
}

void fn_7F12C090(WatcherActs* acts) {
    fn_7F2F6FA4(4, acts->mBody, 0, 180, 16);
    acts->xf14_[4] = 0;
    acts->xf14_[5] = 0;
    acts->xf14_[6] = 0;
    acts->xf14_[7] = 0;
    acts->mWake = acts->mWakeFull;
}

void fn_7F12C0EC(WatcherActs* acts) {
    acts->xf0e_ = 0;
    acts->xf14_[0] = 0;
    acts->xf14_[1] = 0;
    acts->xf14_[2] = 0;
    acts->xf14_[3] = 0;
}

void fn_7F12C108(WatcherActs* acts, s32 left) {
    acts->xf0e_ &= left;
    acts->xf14_[0] = 0;
    acts->xf14_[1] = 0;
    acts->xf14_[2] = 0;
    acts->xf14_[3] = 0;
}

void fn_7F12C12C(WatcherWork* work, WatcherThing* thing) {
    Vec4 way;
    Vec4 eyes;
    Vec4* from;
    s32 far, near, width, pitch;

    if (fn_7F170398() & 0x4000) {
        thing->mSeen = 0;
    } else if (work->mActs->mFlags & 0x100000000000LL) {
        thing->mSeen = 0;
    } else if (!(thing->x1c_ & 1)) {
        from = &work->mControl->mPosition;
        PSVEC4Subtract(thing->mAt, from, &way);
        thing->mDistance = fn_7F17413C(&way);
        thing->x18_ = fn_7F174188(&way);
        if (work->mActs->mFlags & 0x1000) {
            if (work->mActs->mFlags & 0x80004000) {
                work->x324_ &= ~0x40;
            }
            thing->mSeen = 0;
            goto end;
        }
        if (thing->mAt == &lbl_80580A90 && fn_7F1293F0()) {
            if (!(work->x324_ & 0x40) && thing->mSeen == 3) {
                work->x324_ |= 0x40;
            }
            if (gSnakeStatus & 2) {
                if (!(work->mActs->mFlags & 0x10000000000LL)) {
                    thing->mSeen = 0;
                    goto end;
                }
            } else {
                if (!(work->mActs->mFlags & 0x10000000000000LL)) {
                    thing->mSeen = 0;
                    goto end;
                }
            }
            work->x324_ &= ~0x40;
        }
        if (thing->mAt == &lbl_80580A90 && (gSnakeStatus & 0x4000000000LL) && work->mFace.mGoggles != 2) {
            far = work->mLookLength / 4;
            if (far < 2000) {
                far = 2000;
            }
            near = work->mLookLength / 4;
            if (near < 2000) {
                near = 2000;
            }
            if (gState->x13e_ == 1) {
                width = 2000;
            } else {
                width = work->mLookWidth;
            }
        } else if (work->x334_ & 0x10) {
            s32 length = work->mLookLength + work->mLookLengthMost;

            far = length;
            near = length;
            width = 0x80;
        } else {
            s32 length = work->mLookLength;

            width = work->mLookWidth;
            near = length;
            far = length + length / 2;
            if (thing->mAt == &lbl_80580A90 && SnakeItemInUse() == 6 && !(gState->x138_ & 0x40)) {
                far = far * 3 / 4;
                near = near * 3 / 4;
            }
        }
        if (thing->mAt == &lbl_80580A90 && SnakeStatus(0, 0x8000000000040000LL)) {
            if (!(work->x330_ & 0x2000)) {
                far = 2000;
                near = 2000;
            }
        }
        if (work->mActs->mTraits & 0x400) {
            far = near;
        }
        if (thing->mAt == &lbl_80580A90 && (gSnakeStatus & 0x1000)) {
            far = near;
        }
        thing->mNear = near;
        thing->mFar = far;
        if (thing->mDistance > far) {
            thing->mSeen = 0;
        } else if (fn_7F12D434(&work->mControl->mPosition, thing->mAt, 250, 1500, 250)) {
            if (fn_7F129B3C(work->mControl->mMap, thing->mAt, from)) {
                thing->mSeen = 1;
            } else {
                thing->mSeen = 3;
                work->x1f0_ = *thing->mAt;
                work->x200_ = *thing->mMap;
            }
        } else {
            MatrixReadPlace(&work->mActs->mBody->mObject->mParts[12].mMatrix, &eyes);
            from = &eyes;
            if (work->mActs->mFlags & 0x10000000000LL) {
                eyes.y -= 100.0f;
            }
            PSVEC4Subtract(thing->mAt, from, &way);
            if (fn_7F1743E8(work->mLookYaw, thing->x18_) > width) {
                thing->mSeen = 0;
                goto end;
            }
            pitch = fn_7F1741D8(&way) - 0x400;
            pitch = AngleWay(work->mLookPitch, pitch);
            if (pitch > 0x200 || pitch < -0x200) {
                thing->mSeen = 0;
                goto end;
            }
            if (fn_7F129B3C(work->mControl->mMap, thing->mAt, from)) {
                thing->mSeen = 1;
                goto end;
            }
            if (thing->mDistance > near) {
                if (work->mActs->mTraits & 0x400) {
                    thing->mSeen = 0;
                } else {
                    thing->mSeen = 2;
                }
            } else {
                thing->mSeen = 3;
            }
            work->x1f0_ = *thing->mAt;
            work->x200_ = *thing->mMap;
        }
    }
end:
    thing->mSeenLast = thing->mSeen;
    if (thing->mAt == &lbl_80580A90) {
        if (work->mSquad->mFlags & 0x800001) {
            thing->mSeen = 0;
        }
        if (!SnakeStatus(0, 0x8000000000040000LL) && (gSnakeStatus & 0x4000000000000000LL) && !(work->x330_ & 0x2000)) {
            thing->mSeen = 0;
        }
    }
}

void fn_7F12C780(WatcherWork* work, WatcherThing* thing, s32 maps) {
    s32 length;
    Vec4* from;
    Vec4* at;
    s32 far;
    s32 pitch;
    s32 near;
    Vec4 way;
    Vec4 eyes;
    s32 width;

    if (work->mActs->mFlags & 0x100000000000LL) {
        thing->mSeen = 0;
    } else if (!(thing->x1c_ & 1)) {
        at = &work->mControl->mPosition;
        PSVEC4Subtract(thing->mAt, at, &way);
        thing->mDistance = fn_7F17413C(&way);
        thing->x18_ = fn_7F174188(&way);
        if (work->mActs->mFlags & 0x1000) {
            if (work->mActs->mFlags & 0x80004000) {
                work->x324_ &= ~0x40;
            }
            thing->mSeen = 0;
            goto end;
        }
        if (thing->mAt == &lbl_80580A90 && fn_7F1293F0()) {
            if (!(work->x324_ & 0x40) && thing->mSeen == 3) {
                work->x324_ |= 0x40;
            }
            if (gSnakeStatus & 2) {
                if (!(work->mActs->mFlags & 0x10000000000LL)) {
                    thing->mSeen = 0;
                    goto end;
                }
            } else {
                if (!(work->mActs->mFlags & 0x10000000000000LL)) {
                    thing->mSeen = 0;
                    goto end;
                }
            }
            work->x324_ &= ~0x40;
        }
        if (thing->mAt == &lbl_80580A90 && (gSnakeStatus & 0x4000000000LL) && work->mFace.mGoggles != 2) {
            far = work->mLookLength / 4;
            if (far < 2000) {
                far = 2000;
            }
            near = work->mLookLength / 4;
            if (near < 2000) {
                near = 2000;
            }
            if (gState->x13e_ == 1) {
                width = 2000;
            } else {
                width = work->mLookWidth;
            }
        } else if (work->x334_ & 0x10) {
            s32 length = work->mLookLength + work->mLookLengthMost;

            far = length;
            near = length;
            width = 0x80;
        } else {
            length = work->mLookLength;
            width = work->mLookWidth;
            near = length;
            far = length + length / 2;
            if (thing->mAt == &lbl_80580A90 && SnakeItemInUse() == 6 && !(gState->x138_ & 0x40)) {
                far = far * 3 / 4;
                near = length * 3 / 4;
            }
        }
        if (thing->mAt == &lbl_80580A90 && SnakeStatus(0, 0x8000000000040000LL)) {
            far = 2000;
            near = 2000;
        }
        if (work->mActs->mTraits & 0x400) {
            far = near;
        }
        if (thing->mAt == &lbl_80580A90 && (gSnakeStatus & 0x1000)) {
            far = near;
        }
        thing->mNear = near;
        thing->mFar = far;
        if (thing->mDistance > far) {
            thing->mSeen = 0;
        } else if (fn_7F12D434(&work->mControl->mPosition, thing->mAt, 250, 1500, 250)) {
            if (fn_7F129B3C(maps, thing->mAt, at)) {
                thing->mSeen = 1;
            } else {
                thing->mSeen = 3;
                work->x1f0_ = *thing->mAt;
                work->x200_ = *thing->mMap;
            }
        } else {
            MatrixReadPlace(&work->mActs->mBody->mObject->mParts[12].mMatrix, &eyes);
            from = &eyes;
            if (work->mActs->mFlags & 0x10000000000LL) {
                eyes.y -= 100.0f;
            }
            PSVEC4Subtract(thing->mAt, from, &way);
            if (fn_7F1743E8(work->mLookYaw, thing->x18_) > width) {
                thing->mSeen = 0;
                goto end;
            }
            pitch = fn_7F1741D8(&way) - 0x400;
            pitch = AngleWay(work->mLookPitch, pitch);
            if (pitch > 0x200 || pitch < -0x200) {
                thing->mSeen = 0;
                goto end;
            }
            if (fn_7F129B3C(maps, thing->mAt, from)) {
                thing->mSeen = 1;
                goto end;
            }
            if (thing->mDistance > near) {
                if (work->mActs->mTraits & 0x400) {
                    thing->mSeen = 0;
                } else {
                    thing->mSeen = 2;
                }
            } else {
                thing->mSeen = 3;
            }
            work->x1f0_ = *thing->mAt;
            work->x200_ = *thing->mMap;
        }
    }
end:
    thing->mSeenLast = thing->mSeen;
    if (thing->mAt == &lbl_80580A90) {
        if (work->mSquad->mFlags & 0x800001) {
            thing->mSeen = 0;
        }
        if (!SnakeStatus(0, 0x8000000000040000LL) && (gSnakeStatus & 0x4000000000000000LL)) {
            thing->mSeen = 0;
        }
    }
}

void fn_7F12CDA4(WatcherWork* work) {
    MapZone* zone = fn_7F1328C4(work->mSquad->mPlace);

    switch (work->x186_) {
    case 0:
    case 1:
        if (!(work->x324_ & 0x40)) {
            if (lbl_8057111C >= 0 || (zone->mFlags & 2)) {
                work->mAlarm -= 16;
            } else {
                work->mAlarm -= 4;
            }
        }
        break;
    case 2:
        if (gState->x13e_ == 1) {
            work->mAlarm -= 1;
        } else if (work->mAlarm < 1) {
            work->mAlarm += 1;
        }
        break;
    case 3:
        work->mAlarm += 1;
        break;
    }
    if (work->mAlarm < 0) {
        work->mAlarm = 0;
    } else if (work->mAlarm > 0x400) {
        work->mAlarm = 0x400;
    }
}

static s32 WatcherFindWay(WatcherState* state, WatcherPoint* to, Control* control) {
    Vec4 way;
    s32 here, goal, left, next;
    MapZone* zone;

    goal = to->mPlace;
    here = fn_7F1025F8(control->mMap, &state->mAt, state->mPlace);
    state->mPlace = here;
    left = fn_7F1027E8(here, state->x14_);
    if (goal != state->x1c_ || left <= 0) {
        state->x1c_ = goal;
        if (control->mMap == MapBitAgain(PlaceMap(to->mPlace)) && fn_7F10377C(control->mMap, &state->mAt, to->mPlace & 0xFF)) {
            state->x24_ = to->mAt;
            state->x14_ = goal;
            PSVEC4Subtract(&state->x24_, &state->mAt, &way);
            to->x10_ = fn_7F174188(&way);
            return -1;
        }
        next = fn_7F1029CC(here, goal, &state->mAt);
        zone = ZoneAt(PlaceMap(next), PlaceZone(next));
        state->x24_.x = zone->x;
        state->x24_.y = zone->y;
        state->x24_.z = zone->z;
        state->x14_ = next;
    }
    PSVEC4Subtract(&state->x24_, &state->mAt, &way);
    to->x10_ = fn_7F174188(&way);
    return to->x10_;
}

s32 fn_7F12D00C(const Vec4* a, const Vec4* b, s32 map) {
    s32 place = fn_7F1025F8(map, a, -1);
    s32 other = fn_7F1025F8(map, b, -1);

    return place == other;
}

s32 fn_7F12D06C(const Vec4* at, s32 place) {
    s32 zone = PlaceZone(place);
    s32 map = PlaceMapBit(place);

    return fn_7F10377C(map, at, zone);
}

s32 fn_7F12D0BC(u32 place) {
    if (PlaceZone(place) == 0xFF) {
        return 1;
    }
    return (PlaceZoneAt(place)->mFlags & 9) != 0;
}

/* 1: there is a door between them, or they are in different maps. */
static s32 PlacesHaveDoor(s32 from, s32 to) {
    s32 map = PlaceMap(from);
    MapZone* zone;
    u8* numbers;
    s32 i, next;
    u8 number;

    if (map != PlaceMap(to)) {
        return 1;
    }
    zone = PlaceZoneAt(from);
    next = PlaceZone(to);
    numbers = zone->mNext;
    for (i = 0; i < 6; i++) {
        number = *numbers++;
        if (number == 0xFF) {
            break;
        }
        if (number == next) {
            if (!(zone->mNextFlags[i] & 1)) {
                break;
            }
            return 1;
        }
    }
    return 0;
}

s32 fn_7F12D1BC(WatcherState* state, WatcherPoint* to, Control* control, s32 time) {
    if (time % 32 == 0) {
        state->mPlace = -1;
        state->x1c_ = -1;
        WatcherFindWay(state, to, control);
    }
    to->x10_ = WatcherFindWay(state, to, control);
    if (to->x10_ < 0) {
        return -1;
    }
    return 0;
}

s32 fn_7F12D240(WatcherState* state, WatcherPoint* to, Control* control, s32 time) {
    if (time % 32 == 0) {
        state->mPlace = -1;
        state->x1c_ = -1;
        WatcherFindWay(state, to, control);
    }
    to->x10_ = WatcherFindWay(state, to, control);
    if (to->x10_ < 0) {
        return -1;
    }
    if (fn_7F12D0BC(state->x14_)) {
        return -2;
    }
    return PlacesHaveDoor(state->mPlace, state->x14_) != 0;
}

s32 fn_7F12D2EC(WatcherPoint* to, Vec4* at, s32 range) {
    Vec4 way;

    way.x = to->mAt.x - at->x;
    way.z = to->mAt.z - at->z;
    if ((s32)way.x > -range && (s32)way.x < range && (s32)way.z > -range && (s32)way.z < range) {
        return -1;
    }
    to->x10_ = fn_7F174188(&way);
    to->x14_ = fn_7F174108(&way);
    return 0;
}

s32 fn_7F12D3A0(const Vec4* a, const Vec4* b, s32 range) {
    s32 x, z, y;

    x = b->x - a->x;
    y = b->y - a->y;
    z = b->z - a->z;

    if (x < -range || x > range || z < -range || z > range || y < -1500 || y > 1500) {
        return 0;
    }
    return 1;
}

s32 fn_7F12D434(const Vec4* a, const Vec4* b, s32 xRange, s32 yRange, s32 zRange) {
    s32 x, z, y;

    x = b->x - a->x;
    y = b->y - a->y;
    z = b->z - a->z;

    if (x < -xRange || x > xRange || z < -zRange || z > zRange || y < -yRange || y > yRange) {
        return 0;
    }
    return 1;
}

s32 fn_7F12D4D0(const Vec4* a, const Vec4* b, s32 least, s32 most) {
    s32 far;

    far = AbsF(b->x - a->x);
    if (far < least || far > most) {
        return 0;
    }
    far = AbsF(b->y - a->y);
    if (far > 1500) {
        return 0;
    }
    far = AbsF(b->z - a->z);
    if (far < least || far > most) {
        return 0;
    }
    return 1;
}

s32 fn_7F12D5BC(WatcherWay* way, const Vec4* at, s32 now, s32 range) {
    Vec4 to;
    Vec4 best = way->mPoints[now];
    s32 i, least;
    s32 number = now;
    s32 k = now;
    s32 far;

    PSVEC4Subtract(&way->mPoints[now], at, &to);
    least = fn_7F17413C(&to);
    for (i = 0; i < way->mCount; i++) {
        PSVEC4Subtract(&way->mPoints[k], at, &to);
        far = fn_7F17413C(&to);
        if (far < least) {
            PSVEC4Subtract(&way->mPoints[k], &best, &to);
            if (fn_7F17413C(&to) > range) {
                least = far;
                number = k;
                best = way->mPoints[k];
            }
        }
        k++;
        if (k >= way->mCount) {
            k = 0;
        }
    }
    return number;
}
