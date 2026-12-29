#ifndef GAME_MAPDOOR_H
#define GAME_MAPDOOR_H

#include "Engine/Actor.h"

/* A door between two maps: while it is open, who sees one of them sees the other too. It has no children, and its own fields where those of
   other actors would be. */
typedef struct MapDoor {
    ActorListEnd mActor;            /* 0x00 */
    struct MapDoor* mNext;          /* 0x20 */
    s32 mName;                      /* 0x24  its messages: 0 shut, 1 open */
    s32 mIsOpen;                    /* 0x28 */
    s32 mMapName1;                  /* 0x2C */
    s32 mMapName2;                  /* 0x30 */
    s32 mMap1;                      /* 0x34  their bits */
    s32 mMap2;                      /* 0x38 */
    s32 mMaps;                      /* 0x3C  both */
    s32 x40_;                       /* 0x40  the option "p" */
    s32 mIsKept;                    /* 0x44  "t": can't be shut while the doors are held */
    s32 mIsOpenLater;               /* 0x48  mIsOpen for when they are let go */
} MapDoor;
CHECK_SIZEOF(MapDoor, 0x4C);

s32 MapDoorsJoin(s32 maps);         /* 7F01C030  adds what can be seen through open doors */
s32 MapDoorsJoinAgain(s32 maps);    /* 7F01C108 */
void MapDoorSet(MapDoor* door, s32 isOpen);                     /* 7F01C084 */
void* NewMapDoor(s32 name);                                     /* 7F01C278 */
void* NewMapDoorBetween(s32 name, s32 map1, s32 map2);          /* 7F01C30C */
void MapDoorSetIfAny(MapDoor* door, s32 isOpen);                /* 7F01C3D0 */
void MapDoorSetMaps(void* actor, s32 map1, s32 map2);         /* 7F01C400 */
void MapDoorsHold(void);                                        /* 7F01C474 */
void MapDoorsRelease(void);                                     /* 7F01C4B8 */
void MapDoorsClear(void);                                       /* 7F01C4FC */

#endif
