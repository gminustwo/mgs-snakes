#include "Game/Watcher.h"

#include "Engine/Actor.h"
#include "Engine/Transform.h"
#include "Engine/Vector.h"
#include "Game/Effects.h"
#include "Game/Ground.h"
#include "Sdk/MTX.h"

/* What the usual guards ask for: zones of the ground, how far it is to walk, a blow, and how many shots their guns have. */

MapZone* fn_7F1328C4(s32 place) {
    return PlaceZoneAt(place);
}

/* Not 0: one place doesn't see into the other. */
s32 fn_7F1328E4(s32 place1, s32 place2) {
    s32 low, high, count, number, sum, bit;
    Ground* ground;

    if (PlaceMap(place1) != PlaceMap(place2)) {
        return 1;
    }
    low = PlaceZone(place1);
    high = PlaceZone(place2);
    if (low == high) {
        return 0;
    }
    if (low > high) {
        s32 swap = low;

        low = high;
        high = swap;
    }
    ground = MapGround(PlaceMap(place1));
    count = ground->mZoneCount;
    sum = count;
    sum += count - low;
    number = high - low;
    number += low * (sum - 1) / 2;
    bit = --number & 31;
    return ground->mApart[(u32)number >> 5] & 1 << (31 - bit);
}

/* How far it is to walk, through the middles of the zones on the way, from both ends at once. */
s32 fn_7F1329C4(Vec4* from, Vec4* to, s32 fromPlace, s32 toPlace, u32 most) {
    Vec4 at;
    Vec4 goal;
    Vec4 middle;
    Vec4 way;
    s32 length;
    s32 next;
    s32 i;
    s32 first;
    MapZone* zone;

    if (from == NULL) {
        zone = fn_7F1328C4(fromPlace);
        at.x = zone->x;
        at.y = zone->y;
        at.z = zone->z;
    } else {
        at = *from;
    }
    zone = fn_7F1328C4(toPlace);
    if (to == NULL) {
        goal.x = zone->x;
        goal.y = zone->y;
        goal.z = zone->z;
    } else {
        goal = *to;
        goal.y = zone->y;
    }
    first = fn_7F1029CC(fromPlace, toPlace, &at);
    if (first == toPlace) {
        PSVEC4Subtract(&at, &goal, &way);
        return fn_7F17413C(&way);
    }
    zone = fn_7F1328C4(first);
    middle.x = zone->x;
    middle.y = zone->y;
    middle.z = zone->z;
    PSVEC4Subtract(&at, &middle, &way);
    length = fn_7F17413C(&way);
    at = middle;
    toPlace = fn_7F1029CC(toPlace, fromPlace, &goal);
    for (;;) {
        next = fn_7F1029CC(first, toPlace, &at);
        if (next == toPlace) {
            PSVEC4Subtract(&at, &goal, &way);
            length += fn_7F17413C(&way);
            return length;
        }
        if (next == first) {
            PSVEC4Subtract(&at, &goal, &way);
            length += fn_7F17413C(&way);
            return length;
        }
        zone = fn_7F1328C4(first);
        for (i = 0; i < 6; i++) {
            if (zone->mNext[i] == PlaceZone(next)) {
                length += (zone->mNextLengths[i] - 1) * 500;
                if (length > most) {
                    return length;
                }
                first = next;
                zone = fn_7F1328C4(next);
                at.x = zone->x;
                at.y = zone->y;
                at.z = zone->z;
                break;
            }
        }
    }
}

static Vec4 sBlowWay = {0.0f, -100.0f, 100.0f, 0.0f};

void fn_7F132C28(WatcherActs* acts, u64 kind, s32 part, Vec4* size) {
    fn_7F132C50(acts, kind, part, size, &sBlowWay);
}

/* A blow with a part of his body. */
void fn_7F132C50(WatcherActs* acts, u64 kind, s32 part, Vec4* size, Vec4* way) {
    Target* target = &acts->mPunch;
    Vec4 push;

    target->mName = acts->mControl->mName;
    TargetInit(target, kTargetAttacks, 0, 1, size, &lbl_7F493220);
    TargetSetKind(target, kind | 0x1000000000000000ULL);
    TargetSetMatrixPlace(target, &acts->mBody->mObject->mParts[part].mMatrix, gCurrentMap);
    TransformMake(&acts->mControl->mPosition, &acts->mControl->mRotation);
    TransformDirections(way, &push, 1);
    TargetSetDamage(target, &acts->mPunchDamage, 0, 255, 0, 5, &push);
    TargetAdd(target);
}

/* His step is shortened or turned, for this frame. */
void fn_7F132D3C(WatcherActs* acts) {
    if (0.0f != acts->mSlow) {
        acts->mControl->mStep.x *= acts->mSlow;
        acts->mControl->mStep.z *= acts->mSlow;
    }
    if (acts->mStepYaw >= 0) {
        Vec4 step;
        f32 length;

        step.x = acts->mControl->mStep.x;
        step.y = 0.0f;
        step.z = acts->mControl->mStep.z;
        length = VecLength(&step);
        acts->mControl->mStep.x = length * fn_7F174330(acts->mStepYaw);
        acts->mControl->mStep.z = length * fn_7F17438C(acts->mStepYaw);
    }
    acts->mSlow = 0.0f;
    acts->mStepYaw = -1;
}

/* How many shots a magazine has. */
s16 fn_7F132E24(s32 gun) {
    switch (gun) {
    case 0x191D3:
        return 31;
    case 0xEB0B98:
        return 31;
    case 0x1DA73:
        return 7;
    case 0x1C1D2:
        return 8;
    case 0x1C750:
        return 51;
    case 0x190AB:
        return 31;
    case 0x6174AD:
        return 31;
    case 0x38D6E6:
        return 1;
    }
    return 51;
}
