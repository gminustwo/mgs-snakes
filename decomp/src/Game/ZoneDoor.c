#include "Engine/Script.h"
#include "Game/Ground.h"
#include "Game/ZoneDoor.h"

/* The lists of doors between zones and of who is in a zone, and the way from one zone to another as far as they are on it. */

typedef struct ZoneLists {
    ZoneDoor* mFirstDoor;           /* 0x00 */
    ZoneDoor* mLastDoor;            /* 0x04 */
    s32 mDoorCount;                 /* 0x08 */
    s32 mDoorNumber;                /* 0x0C  the next one's */
    ZoneUser* mFirstUser;           /* 0x10 */
    ZoneUser* mLastUser;            /* 0x14 */
    s32 mUserCount;                 /* 0x18 */
    s32 mUserNumber;                /* 0x1C */
} ZoneLists;
CHECK_SIZEOF(ZoneLists, 0x20);

extern ZoneLists gZoneLists;        /* 80556C58 */

s32 fn_7F102E6C(u32 from, u32 to);                          /* the next place on the way */
s32 fn_7F102F98(u32 from, u32 to);                          /* the same in another way */
void fn_7F104154(s32 place1, s32 place2, s32 bits);         /* sets bits of the connection between two places */
void fn_7F104238(s32 place1, s32 place2, s32 bits);         /* clears them */

void ZoneDoorsInit(void) {
    gZoneLists.mFirstDoor = NULL;
    gZoneLists.mLastDoor = NULL;
    gZoneLists.mDoorCount = 0;
    gZoneLists.mDoorNumber = 0;
    gZoneLists.mFirstUser = NULL;
    gZoneLists.mLastUser = NULL;
    gZoneLists.mUserCount = 0;
    gZoneLists.mUserNumber = 0;
}

ZoneDoor* ZoneDoorOnWay(u32 from, u32 to) {
    u32 next, before;
    s32 map, zone;
    ZoneDoor* door;

    map = PlaceMap(from);
    zone = PlaceZone(from);
    from = PlaceMake(map, zone, zone);
    map = PlaceMap(to);
    zone = PlaceZone(to);
    to = PlaceMake(map, zone, zone);
    before = -1;
    while (from != to) {
        next = fn_7F102E6C(from, to);
        if (PlaceZone(next) == 0xFF || before == next) {
            return NULL;
        }
        before = from;
        door = ZoneDoorBetween(next, from);
        if (door != NULL) {
            return door;
        }
        from = next;
    }
    return NULL;
}

ZoneDoor* ZoneDoorAt(u32 place) {
    ZoneDoor* door;

    for (door = gZoneLists.mFirstDoor; door != NULL; door = door->mNext) {
        if (door->mPlace1 == place || door->mPlace2 == place) {
            return door;
        }
    }
    return NULL;
}

ZoneDoor* ZoneDoorBetween(u32 place, u32 other) {
    ZoneDoor* door;

    for (door = gZoneLists.mFirstDoor; door != NULL; door = door->mNext) {
        if (door->mPlace1 == place && door->mPlace2 == other) {
            return door;
        }
        if (door->mPlace2 == place && door->mPlace1 == other) {
            return door;
        }
    }
    return NULL;
}

void ZoneDoorSet(ZoneDoor* door, u32 place1, u32 place2, const Vec4* position, s32 angle, s32 flags, s32 x20) {
    door->mPlace1 = place1;
    door->mPlace2 = place2;
    door->mPosition = *position;
    door->mAngle = angle;
    door->mFlags = flags;
    door->x20_ = x20;
    door->mNumber = 0;
    door->mFunc = NULL;
    door->mData = NULL;
}

void ZoneDoorSetFunc(void* data, ZoneDoor* door, ZoneDoorFunc fn) {
    door->mFunc = fn;
    door->mData = data;
}

void ZoneDoorAdd(ZoneDoor* door) {
    ZoneLists* lists = &gZoneLists;

    if (lists->mFirstDoor == NULL) {
        lists->mFirstDoor = door;
    } else {
        lists->mLastDoor->mNext = door;
    }
    door->mNext = NULL;
    door->mNumber = lists->mDoorNumber;
    lists->mLastDoor = door;
    lists->mDoorCount++;
    lists->mDoorNumber++;
    fn_7F104154(door->mPlace1, door->mPlace2, 1);
}

/* The count goes down only for the first one of the list. */
void ZoneDoorRemove(ZoneDoor* door) {
    ZoneLists* lists;
    ZoneDoor* at;

    fn_7F104238(door->mPlace1, door->mPlace2, 1);
    lists = &gZoneLists;
    at = lists->mFirstDoor;
    if (at == door) {
        lists->mFirstDoor = door->mNext;
        lists->mDoorCount--;
        if (lists->mFirstDoor == NULL) {
            lists->mLastDoor = NULL;
        }
        return;
    }
    while (at->mNext != NULL) {
        if (at->mNext == door) {
            at->mNext = door->mNext;
            if (door->mNext == NULL) {
                lists->mLastDoor = at;
            }
            return;
        }
        at = at->mNext;
    }
}

s32 ZoneDoorAsk(ZoneDoor* door, s32 r4, s32 r5, s32 r6) {
    if (door->mFunc != NULL) {
        return door->mFunc(r4, r5, r6, door->mData);
    }
    return -1;
}

void ZoneUserSet(ZoneUser* user, Control* control, u32 place, s32 groups, s32 kinds) {
    user->mControl = control;
    user->mPlace = place;
    user->mGroups = groups;
    user->mKinds = kinds;
    user->mNumber = 0;
}

void ZoneUserAdd(ZoneUser* user) {
    ZoneLists* lists = &gZoneLists;

    if (lists->mFirstUser == NULL) {
        lists->mFirstUser = user;
    } else {
        lists->mLastUser->mNext = user;
    }
    user->mNext = NULL;
    user->mNumber = lists->mUserNumber;
    lists->mLastUser = user;
    lists->mUserCount++;
    lists->mUserNumber++;
}

void ZoneUserRemove(ZoneUser* user) {
    ZoneLists* lists = &gZoneLists;
    ZoneUser* at = lists->mFirstUser;

    if (at == user) {
        lists->mFirstUser = user->mNext;
        lists->mUserCount--;
        if (lists->mFirstUser == NULL) {
            lists->mLastUser = NULL;
        }
        return;
    }
    while (at->mNext != NULL) {
        if (at->mNext == user) {
            at->mNext = user->mNext;
            if (user->mNext == NULL) {
                lists->mLastUser = at;
            }
            return;
        }
        at = at->mNext;
    }
}

static ZoneUser* ZoneUserFind(ZoneUser* user, u32 place, s32 groups, s32 kinds) {
    for (; user != NULL; user = user->mNext) {
        if (kinds != 0 && !(user->mKinds & kinds)) {
            continue;
        }
        if (groups != 0 && !(user->mGroups & groups)) {
            continue;
        }
        if (user->mControl != NULL) {
            if (user->mControl->mPlace == place) {
                return user;
            }
        } else if (user->mPlace == place) {
            return user;
        }
    }
    return NULL;
}

ZoneUser* ZoneUserAt(u32 place, s32 groups, s32 kinds) {
    return ZoneUserFind(gZoneLists.mFirstUser, place, groups, kinds);
}

s32 ZoneIsMarked(s32 place) {
    return PlaceZoneAt(place)->mFlags & 1;
}

s32 ZoneMarkedOnWay(u32 from, u32 to) {
    u32 next, before;
    s32 map, zone;

    map = PlaceMap(from);
    zone = PlaceZone(from);
    from = PlaceMake(map, zone, zone);
    map = PlaceMap(to);
    zone = PlaceZone(to);
    to = PlaceMake(map, zone, zone);
    before = -1;
    while (from != to) {
        next = fn_7F102E6C(from, to);
        if (PlaceZone(next) == 0xFF || before == next) {
            return 0;
        }
        before = from;
        if (ZoneIsMarked(next)) {
            return next;
        }
        from = next;
    }
    return -1;
}

s32 ZoneMarkedOnWay2(u32 from, u32 to) {
    u32 next, before;
    s32 map, zone;

    map = PlaceMap(from);
    zone = PlaceZone(from);
    from = PlaceMake(map, zone, zone);
    map = PlaceMap(to);
    zone = PlaceZone(to);
    to = PlaceMake(map, zone, zone);
    before = -1;
    while (from != to) {
        next = fn_7F102F98(from, to);
        if (PlaceZone(next) == 0xFF || before == next) {
            return 0;
        }
        before = from;
        if (ZoneIsMarked(next)) {
            return next;
        }
        from = next;
    }
    return -1;
}

ZoneUser* ZoneUserAtBut(u32 place, s32 groups, s32 kinds, const Control* but) {
    ZoneUser* user;

    for (user = gZoneLists.mFirstUser; user != NULL; user = user->mNext) {
        if (kinds != 0 && !(user->mKinds & kinds)) {
            continue;
        }
        if (groups != 0 && !(user->mGroups & groups)) {
            continue;
        }
        if (user->mControl != NULL && user->mControl->mPlace == place && user->mControl != but) {
            return user;
        }
    }
    return NULL;
}

/* Clears flags of the zone at a point: flags, x, y, z. */
s32 ZoneClearFlagsCommand(void) {
    Vec4 at;
    s32 map, zone, flags;
    MapZone* which;

    if (!ScriptMore()) {
        return -1;
    }
    flags = ScriptNextNumber();
    if (!ScriptMore()) {
        return -1;
    }
    at.x = ScriptNextNumber();
    if (!ScriptMore()) {
        return -1;
    }
    at.y = ScriptNextNumber();
    if (!ScriptMore()) {
        return -1;
    }
    at.z = ScriptNextNumber();
    fn_7F103FE4(&at, &map, &zone);
    which = PlaceZoneAt(PlaceMake(map, zone, zone));
    which->mFlags &= ~flags;
    return 0;
}
