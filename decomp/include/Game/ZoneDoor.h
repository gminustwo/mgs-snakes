#ifndef GAME_ZONEDOOR_H
#define GAME_ZONEDOOR_H

#include "Game/Control.h"

/* What guards that go from zone to zone (Game/Ground.h) have to know of: doors between two zones, and who occupies a zone. */

typedef s32 (*ZoneDoorFunc)(s32 r3, s32 r4, s32 r5, void* data);

typedef struct ZoneDoor {
    u32 mPlace1;                    /* 0x00  the places on both sides */
    u32 mPlace2;                    /* 0x04 */
    Vec4 mPosition;                 /* 0x08 */
    s32 mAngle;                     /* 0x18 */
    s32 mFlags;                     /* 0x1C  0x41, 0x1001 */
    s16 x20_;                       /* 0x20 */
    s16 mNumber;                    /* 0x22  counts the doors made */
    ZoneDoorFunc mFunc;             /* 0x24  who comes to the door asks this */
    void* mData;                    /* 0x28 */
    struct ZoneDoor* mNext;         /* 0x2C */
} ZoneDoor;
CHECK_SIZEOF(ZoneDoor, 0x30);

typedef struct ZoneUser {
    Control* mControl;              /* 0x00  it is where this one is */
    u32 mPlace;                     /* 0x04  or here */
    s32 mGroups;                    /* 0x08 */
    s16 mKinds;                     /* 0x0C  bits */
    s16 mNumber;                    /* 0x0E */
    struct ZoneUser* mNext;         /* 0x10 */
} ZoneUser;
CHECK_SIZEOF(ZoneUser, 0x14);

void ZoneDoorsInit(void);                                           /* 7F01C9EC */
ZoneDoor* ZoneDoorOnWay(u32 from, u32 to);                          /* 7F01CA18  the first door on the way */
ZoneDoor* ZoneDoorAt(u32 place);                                    /* 7F01CB00 */
ZoneDoor* ZoneDoorBetween(u32 place, u32 other);                    /* 7F01CB44 */
void ZoneDoorSet(ZoneDoor* door, u32 place1, u32 place2, const Vec4* position, s32 angle, s32 flags, s32 x20);     /* 7F01CBA0 */
void ZoneDoorSetFunc(void* data, ZoneDoor* door, ZoneDoorFunc fn);  /* 7F01CBE8 */
void ZoneDoorAdd(ZoneDoor* door);                                   /* 7F01CBF4 */
void ZoneDoorRemove(ZoneDoor* door);                                /* 7F01CC74 */
s32 ZoneDoorAsk(ZoneDoor* door, s32 r4, s32 r5, s32 r6);            /* 7F01CD24  -1: it has no function */

void ZoneUserSet(ZoneUser* user, Control* control, u32 place, s32 groups, s32 kinds);      /* 7F01CD70 */
void ZoneUserAdd(ZoneUser* user);                                   /* 7F01CD8C */
void ZoneUserRemove(ZoneUser* user);                                /* 7F01CDE0 */
/* Who is at a place: groups and kinds are bits of which one must fit, 0: any will do. */
ZoneUser* ZoneUserAt(u32 place, s32 groups, s32 kinds);             /* 7F01CEC0 */
ZoneUser* ZoneUserAtBut(u32 place, s32 groups, s32 kinds, const Control* but);             /* 7F01D0F8 */

s32 ZoneIsMarked(s32 place);                                        /* 7F01CF00 */
/* The first marked zone on the way, -1: none, 0: there is no way. The second one looks for the way as fn_7F102F98 does. */
s32 ZoneMarkedOnWay(u32 from, u32 to);                              /* 7F01CF28 */
s32 ZoneMarkedOnWay2(u32 from, u32 to);                             /* 7F01D010 */

#endif
