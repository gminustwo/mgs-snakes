#include "Game/Ground.h"

/* A place on the ground has a number: two zones (the lower byte the smaller one: on the border between them) and the map they are on. */

MapZone* ZoneAt(s32 map, s32 zone) {
    return &MapGround(map)->mZones[zone];
}

Ground* MapGround(s32 map) {
    return &gMaps->mGrounds[map];
}

s32 PlaceZone(s32 place) {
    return place & 0xFF;
}

s32 PlaceMap(s32 place) {
    return (place & 0xFF0000) >> 16;
}

MapZone* PlaceZoneAt(s32 place) {
    s32 map = PlaceMap(place);
    s32 zone = PlaceZone(place);

    return ZoneAt(map, zone);
}

s32 PlaceMake(s32 map, s32 zone1, s32 zone2) {
    if (zone2 < zone1) {
        s32 other = zone1;

        zone1 = zone2;
        zone2 = other;
    }
    return (zone1 & 0xFF) | (zone2 & 0xFF) << 8 | map << 16;
}

/* the number of a map from its bit */
s32 MapNumber(u32 bit) {
    s32 i;

    for (i = 0; i < 31; i++) {
        if (bit & 0x40000000) {
            return i;
        }
        bit <<= 1;
    }
    return 31;
}
