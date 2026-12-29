#include "Engine/Actor.h"
#include "Engine/Math.h"
#include "Engine/Script.h"
#include "Game/Map.h"
#include "Game/Rat.h"
#include "Game/Raven.h"

/* Puts something to places of the script's in a random order: a guess is a hunt for something that lies elsewhere every time. The first
   place is the rat's (Game/RatThief.c): a rat that is a thief gets the script's function 'h', else that is called with the place at once.
   Each other place goes to a function of the script's, with how wide it is. */

typedef struct Place {
    s16 x, y, z;
    s16 mSize;                      /* 0x6 */
} Place;

static void ShuffledPlacesUpdate(Actor* self) {
}

static void ShuffledPlacesEnd(Actor* self) {
}

static void CallWithPlace(s32 script, Place* place) {
    ScriptArgs args;
    s32 values[4];

    values[0] = place->x;
    values[1] = place->y;
    values[2] = place->z;
    values[3] = place->mSize;
    args.mCount = 4;
    args.mValues = values;
    ScriptCall(script, &args);
}

static void ShuffledPlacesInit(s32 map) {
    s32 order[16];                  /* the game has no check that the script gives no more */
    Place places[16];
    s32 i, k, turns, swap;
    s32 first, count, isThief, route;
    s32 third, second, restK, restL, thirdDone;
    s32 restG;
    char* at;

    turns = fn_7F0688B8() % 256;
    for (i = 0; i < turns; i++) {
        RandomUnsigned(0x1000);
    }
    isThief = 0;
    route = 0;
    count = 0;
    first = 0;
    third = 0;
    second = 0;
    restK = 0;
    restL = 0;
    thirdDone = 0;
    MapOfBits(map);
    if (ScriptFind('m') != NULL) {
        isThief = ScriptNextNumber();
    }
    if (ScriptFind('c') != NULL) {
        while ((at = ScriptMore()) != NULL) {
            places[count].x = ScriptValue(at);
            places[count].y = ScriptNextNumber();
            places[count].z = ScriptNextNumber();
            count++;
        }
    }
    for (i = 0; i < count; i++) {
        order[i] = i;
    }
    for (i = 0; i < count; i++) {
        k = RandomUnsigned(0x1000) % count;
        swap = order[i];
        order[i] = order[k];
        order[k] = swap;
    }
    if (ScriptFind('h') != NULL) {
        first = ScriptNextNumber();
    }
    if (ScriptFind('i') != NULL) {
        third = ScriptNextNumber();
    }
    if (ScriptFind('j') != NULL) {
        second = ScriptNextNumber();
    }
    if (ScriptFind('k') != NULL) {
        restK = ScriptNextNumber();
    }
    if (ScriptFind('l') != NULL) {
        restL = ScriptNextNumber();
    }
    if (ScriptFind('g') != NULL) {
        restG = ScriptNextNumber();
    }
    if (ScriptFind('b') != NULL) {
        ScriptNextNumber();
    }
    if (ScriptFind('r') != NULL) {
        route = ScriptNextNumber();
    }
    for (i = 0; i < count; i++) {
        switch (i) {
        case 0:
            if (isThief == 1) {
                NewRatThief(0x646162, map, route, isThief, first);
            } else {
                Place* place = &places[order[i]];

                if (place->y > -10 && place->z > -18010) {
                    place->mSize = 500;
                } else if (place->z > 5990) {
                    if (place->z > 7000) {
                        place->mSize = 1000;
                    } else {
                        place->mSize = 500;
                    }
                } else if (place->x > 11990 && place->z > -4010) {
                    place->mSize = 1000;
                } else {
                    place->mSize = 1000;
                }
                NewRatThief(0x646162, map, route, isThief, first);
                CallWithPlace(first, place);
            }
            break;
        case 1:
            places[order[i]].mSize = 500;
            CallWithPlace(second, &places[order[i]]);
            break;
        case 2:
            if (!thirdDone) {
                thirdDone = 1;
                places[order[i]].mSize = 500;
                CallWithPlace(third, &places[order[i]]);
            }
            break;
        default:
            k = RandomUnsigned(3);
            if (k == 0) {
                places[order[i]].mSize = 500;
                CallWithPlace(restG, &places[order[i]]);
            } else if (k == 1) {
                places[order[i]].mSize = 500;
                CallWithPlace(restL, &places[order[i]]);
            } else {
                places[order[i]].mSize = 500;
                CallWithPlace(restK, &places[order[i]]);
            }
            break;
        }
    }
}

void* NewShuffledPlaces(s32 name, s32 map) {
    Actor* self = ActorNew(6, 0x2000, 0x20, 0);     /* no more than an Actor's first fields */

    if (self != NULL) {
        ActorSetFuncs(self, (ActorFunc)ShuffledPlacesUpdate, (ActorFunc)ShuffledPlacesEnd);
        ShuffledPlacesInit(map);
        ActorEnd(self);
    }
    return self;
}
