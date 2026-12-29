#ifndef GAME_SPOTS_H
#define GAME_SPOTS_H

#include "Engine/Math.h"

/* Lists of places that something is to find, each with a number. The lists themselves are on a list and have numbers too. */

typedef struct Spot {
    Vec4 mPosition;                 /* 0x00 */
    s32 mPlace;                     /* 0x10  see Game/Ground.h */
    s32 mValue;                     /* 0x14 */
    u16 mNumber;                    /* 0x18 */
    struct Spot* mNext;             /* 0x1C */
} Spot;
CHECK_SIZEOF(Spot, 0x20);

typedef struct SpotList {
    Spot* mFirst;                   /* 0x00 */
    Spot* mLast;                    /* 0x04 */
    u16 mCount;                     /* 0x08 */
    u16 mNextNumber;                /* 0x0A */
    s32 mValue;                     /* 0x0C */
    u16 mNumber;                    /* 0x10 */
    struct SpotList* mNext;         /* 0x14 */
} SpotList;
CHECK_SIZEOF(SpotList, 0x18);

typedef struct SpotLists {
    SpotList* mFirst;               /* 0x0 */
    SpotList* mLast;                /* 0x4 */
    u16 mCount;                     /* 0x8 */
    u16 mNextNumber;                /* 0xA */
} SpotLists;

extern SpotList gCommonSpots;                                   /* 80556E30 */
extern SpotLists gSpotLists;                                    /* 80556E48 */

void SpotListsInit(void);                                       /* 7F022518 */
SpotList* SpotListGet(s32 number);                              /* 7F02255C */
void SpotListInit(SpotList* list, s32 value);                   /* 7F022594 */
void SpotListAdd(SpotList* list);                               /* 7F0225B4 */
void SpotListRemove(SpotList* list);                            /* 7F022618 */
Spot* SpotGet(SpotList* list, s32 number);                      /* 7F0226A0 */
void SpotAdd(SpotList* list, Spot* spot);                       /* 7F0226C8 */
void SpotRemove(SpotList* list, Spot* spot);                    /* 7F022724 */
void SpotInit(Spot* spot, Vec4* at, s32 place, s32 value);      /* 7F0227A8 */
Spot* CommonSpotGet(s32 number);                                /* 7F022860  of the first list, which is always there */
void CommonSpotAdd(Spot* spot);                                 /* 7F02288C */
void CommonSpotRemove(Spot* spot);                              /* 7F0228B8 */
s32 PlaceMapBit(s32 place);                                     /* 7F0228E4 */

#endif
