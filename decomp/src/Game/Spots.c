#include "Game/Ground.h"
#include "Game/Map.h"
#include "Game/Spots.h"


enum { kNumbers = 60000 };          /* then they begin again */

void SpotListsInit(void) {
    SpotLists* lists = &gSpotLists;
    SpotList* list = &gCommonSpots;

    lists->mFirst = list;
    lists->mLast = list;
    lists->mCount = 1;
    lists->mNextNumber = 1;
    list->mFirst = NULL;
    list->mLast = NULL;
    list->mCount = 0;
    list->mNextNumber = 0;
    list->mValue = 1;
    list->mNumber = 0;
}

SpotList* SpotListGet(s32 number) {
    SpotList* list;

    for (list = gSpotLists.mFirst; list != NULL; list = list->mNext) {
        if (list->mNumber == number) {
            return list;
        }
    }
    return NULL;
}

void SpotListInit(SpotList* list, s32 value) {
    list->mFirst = NULL;
    list->mLast = NULL;
    list->mCount = 0;
    list->mNextNumber = 0;
    list->mValue = value;
    list->mNumber = 0;
}

void SpotListAdd(SpotList* list) {
    SpotLists* lists = &gSpotLists;

    if (lists->mFirst == NULL) {
        lists->mFirst = list;
    } else {
        lists->mLast->mNext = list;
    }
    list->mNext = NULL;
    list->mNumber = lists->mNextNumber;
    lists->mLast = list;
    lists->mCount++;
    lists->mNextNumber++;
    if (lists->mNextNumber > kNumbers) {
        lists->mNextNumber = 0;
    }
}

void SpotListRemove(SpotList* list) {
    SpotLists* lists = &gSpotLists;
    SpotList* at = lists->mFirst;

    if (at == list) {
        lists->mFirst = list->mNext;
        lists->mCount--;
        if (lists->mFirst == NULL) {
            lists->mLast = NULL;
        }
        return;
    }
    while (at->mNext != NULL) {
        if (at->mNext == list) {
            lists->mCount--;
            at->mNext = list->mNext;
            if (list->mNext == NULL) {
                lists->mLast = at;
            }
            return;
        }
        at = at->mNext;
    }
}

Spot* SpotGet(SpotList* list, s32 number) {
    Spot* spot;

    for (spot = list->mFirst; spot != NULL; spot = spot->mNext) {
        if (spot->mNumber == number) {
            return spot;
        }
    }
    return NULL;
}

void SpotAdd(SpotList* list, Spot* spot) {
    if (list->mFirst == NULL) {
        list->mFirst = spot;
    } else {
        list->mLast->mNext = spot;
    }
    spot->mNext = NULL;
    spot->mNumber = list->mNextNumber;
    list->mLast = spot;
    list->mCount++;
    list->mNextNumber++;
    if (list->mNextNumber > kNumbers) {
        list->mNextNumber = 0;
    }
}

/* When the last one goes, mLast still points at it. */
void SpotRemove(SpotList* list, Spot* spot) {
    Spot* at = list->mFirst;
    Spot* next;

    if (spot == NULL) {
        return;
    }
    if (at == spot) {
        list->mFirst = spot->mNext;
        list->mCount--;
        if (spot->mNext == NULL) {
            list->mLast = spot;
        }
        return;
    }
    while ((next = at->mNext) != NULL) {
        if (next == spot) {
            at->mNext = spot->mNext;
            list->mCount--;
            if (list->mLast == next) {
                list->mLast = at;
            }
            return;
        }
        at = next;
    }
}

void SpotInit(Spot* spot, Vec4* at, s32 place, s32 value) {
    s32 zone;
    s32 map;
    s32 other;

    spot->mPosition = *at;
    zone = PlaceZone(place);
    if (fn_7F10377C(PlaceMapBit(place), at, zone)) {
        spot->mPlace = place;
    } else {
        fn_7F103FE4(at, &map, &other);
        spot->mPlace = PlaceMake(map, other, other);
    }
    spot->mValue = value;
    spot->mNext = NULL;
}

Spot* CommonSpotGet(s32 number) {
    return SpotGet(&gCommonSpots, number);
}

void CommonSpotAdd(Spot* spot) {
    SpotAdd(&gCommonSpots, spot);
}

void CommonSpotRemove(Spot* spot) {
    SpotRemove(&gCommonSpots, spot);
}

s32 PlaceMapBit(s32 place) {
    return MapBit((place >> 16) & 0xFF);
}
