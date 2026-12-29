#include "Engine/Message.h"
#include "Engine/Script.h"
#include "Game/Map.h"
#include "Game/MapDoor.h"

/* The doors between maps. */

extern MapDoor* gMapDoors;          /* 80556C48 */
extern s32 gMapDoorsFlags;          /* 80556C4C */

enum { kMapDoorsHeld = 1 };

s32 MapDoorsJoin(s32 maps) {
    MapDoor* door;
    s32 others;

    do {
        others = 0;
        for (door = gMapDoors; door != NULL; door = door->mNext) {
            if (door->mIsOpen == 1) {
                if (maps & door->mMaps) {
                    maps |= door->mMaps;
                } else {
                    others |= door->mMaps;
                }
            }
        }
    } while (maps & others);
    return maps;
}

void MapDoorSet(MapDoor* door, s32 isOpen) {
    if (gMapDoorsFlags & kMapDoorsHeld) {
        door->mIsOpenLater = isOpen;
    }
    if (door->mIsKept && isOpen == 0 && (gMapDoorsFlags & kMapDoorsHeld)) {
        return;
    }
    switch (isOpen) {
    case 0:
        door->mIsOpen = 0;
        break;
    case 1:
        door->mIsOpen = 1;
        break;
    }
    MapsShow();
}

s32 MapDoorsJoinAgain(s32 maps) {
    return MapDoorsJoin(maps);
}

static void MapDoorUpdate(MapDoor* self) {
    Message* message;
    s32 count = MessagesFor(self->mName, &message);

    if (count > 0) {
        for (; count > 0; count--) {
            MapDoorSet(self, message->mWords[0]);
        }
    }
}

static void MapDoorEnd(MapDoor* self) {
    gMapDoors = NULL;
}

static s32 MapDoorInit(MapDoor* self, s32 name) {
    Map* map;

    self->mName = name;
    self->mMapName1 = ScriptNextNumber();
    self->mMapName2 = ScriptNextNumber();
    map = MapFind(self->mMapName1);
    if (map == NULL) {
        return -1;
    }
    self->mMap1 = map->mBit;
    map = MapFind(self->mMapName2);
    if (map == NULL) {
        return -1;
    }
    self->mMap2 = map->mBit;
    if (ScriptFind('p')) {
        self->x40_ = ScriptNextNumber();
    } else {
        self->x40_ = 0;
    }
    self->mMaps = self->mMap1 | self->mMap2;
    self->mIsOpen = 0;
    self->mIsKept = ScriptNumber('t', 0);
    self->mNext = gMapDoors;
    gMapDoors = self;
    return 0;
}

void* NewMapDoor(s32 name) {
    MapDoor* self = ActorNew(1, 0x8000, sizeof(MapDoor), 0);

    ActorSetGroups(self, 7);
    if (self != NULL) {
        ActorSetFuncs(self, (ActorFunc)MapDoorUpdate, (ActorFunc)MapDoorEnd);
        if (MapDoorInit(self, name) < 0) {
            ActorEnd(self);
            return NULL;
        }
    }
    return self;
}

void* NewMapDoorBetween(s32 name, s32 map1, s32 map2) {
    MapDoor* self = ActorNew(1, 0x8000, sizeof(MapDoor), 0);

    ActorSetGroups(self, 7);
    if (self != NULL) {
        ActorSetFuncs(self, (ActorFunc)MapDoorUpdate, (ActorFunc)MapDoorEnd);
        self->mName = name;
        self->mIsOpen = 0;
        self->mMapName1 = MapNameOfBits(map1);
        self->mMapName2 = MapNameOfBits(map2);
        self->mMap1 = map1;
        self->mMap2 = map2;
        self->mMaps = map1 | map2;
        self->x40_ = 0;
        self->mNext = gMapDoors;
        gMapDoors = self;
    }
    return self;
}

void MapDoorSetIfAny(MapDoor* door, s32 isOpen) {
    if (gMapDoors != NULL) {
        MapDoorSet(door, isOpen);
    }
}

void MapDoorSetMaps(void* actor, s32 map1, s32 map2) {
    if (gMapDoors != NULL) {
        MapDoor* self = actor;

        self->mMapName1 = MapNameOfBits(map1);
        self->mMapName2 = MapNameOfBits(map2);
        self->mMap1 = map1;
        self->mMap2 = map2;
        self->mMaps = map1 | map2;
        MapDoorSet(self, self->mIsOpen);
    }
}

void MapDoorsHold(void) {
    MapDoor* door;

    if (!(gMapDoorsFlags & kMapDoorsHeld)) {
        gMapDoorsFlags |= kMapDoorsHeld;
        for (door = gMapDoors; door != NULL; door = door->mNext) {
            door->mIsOpenLater = door->mIsOpen;
        }
    }
}

void MapDoorsRelease(void) {
    MapDoor* door;

    if (gMapDoorsFlags & kMapDoorsHeld) {
        gMapDoorsFlags &= ~kMapDoorsHeld;
        for (door = gMapDoors; door != NULL; door = door->mNext) {
            door->mIsOpen = door->mIsOpenLater;
        }
    }
}

void MapDoorsClear(void) {
    gMapDoors = NULL;
    gMapDoorsFlags = 0;
}
