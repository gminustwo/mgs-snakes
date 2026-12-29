#include "Engine/Actor.h"
#include "Engine/Script.h"
#include "Game/CameraWork.h"
#include "Game/Control.h"
#include "Game/Ground.h"

/* Keeps a number that says whether Snake's place is in a map other than 0. Nothing left in the game reads it. The names are guesses. */

typedef struct PlaceWatch {
    Actor* mNext;                   /* 0x00  an Actor's first fields */
    u8 mActor[0x1C];
    s32 mMap;                       /* 0x20 */
    s32 mName;                      /* 0x24 */
    Actor* mWatcher;                /* 0x28  another actor, on an earlier list */
} PlaceWatch;
CHECK_SIZEOF(PlaceWatch, 0x2C);

enum { kWatchedMaps = 3 };

s32 lbl_80555F78;                   /* only cleared */
s32 lbl_80555F7C;                   /* which of the maps it is; 1: the place has a map, 0: it has none */
u16 lbl_80555F80[4];                /* nobody writes these */


static void PlaceWatchLook(void) {
    if (gPause == 0) {
        lbl_80555F78 = 0;
        if (gControls[0]->mName != 0 && FirstPersonFlag[0] == 0) {
            if (((lbl_80580B20 >> 16) & 0xFF) != 0) {
                lbl_80555F7C = 1;
            } else {
                lbl_80555F7C = 0;
            }
        }
    }
}

static void WatcherUpdate(void* self) {
    PlaceWatchLook();
}

static void WatcherEnd(void* self) {
}

static Actor* NewWatcher(void) {
    Actor* self = ActorNew(1, 0x2000, 0x20, 0);

    if (self != NULL) {
        ActorSetFuncs(self, WatcherUpdate, WatcherEnd);
    }
    return self;
}

static void PlaceWatchUpdate(PlaceWatch* self) {
}

static void PlaceWatchEnd(PlaceWatch* self) {
    if (self->mWatcher != NULL) {
        ActorEnd(self->mWatcher);
    }
}

static s32 PlaceWatchInit(PlaceWatch* self, s32 name, s32 map) {
    s32 i;

    if (ScriptFind('n') != NULL) {
        ScriptValue(ScriptMore());
        ScriptValue(ScriptMore());
        ScriptValue(ScriptMore());
    }
    if (ScriptFind('m') != NULL) {
        ScriptValue(ScriptMore());
    }
    MapSetCurrent(map);
    self->mMap = map;
    self->mName = name;
    for (i = 0; i < kWatchedMaps; i++) {
        if (map == lbl_80555F80[i]) {
            lbl_80555F7C = i;
        }
    }
    self->mWatcher = NewWatcher();
    return 0;
}

void* NewPlaceWatch(s32 name, s32 map) {
    PlaceWatch* self = ActorNew(6, 0x2000, sizeof(PlaceWatch), 0);

    if (self != NULL) {
        ActorSetFuncs(self, (ActorFunc)PlaceWatchUpdate, (ActorFunc)PlaceWatchEnd);
        if (PlaceWatchInit(self, name, map) < 0) {
            ActorEnd(self);
            return NULL;
        }
    }
    return self;
}
