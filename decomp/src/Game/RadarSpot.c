#include "Engine/Actor.h"
#include "Engine/GameState.h"
#include "Engine/Message.h"
#include "Engine/Script.h"
#include "Game/Control.h"
#include "Game/Radar.h"

/* A place of the script's that the radar shows. With the option 'm' only while Snake has item 9 in his hand (a guess: the mine detector). */

typedef struct RadarSpot {
    struct Actor* mNext;            /* 0x000  an Actor's first fields */
    u8 mActor[0x1C];
    Control mControl;               /* 0x020 */
    u8 x100_[0xB0];
    RadarMark mMark;                /* 0x1B0 */
    s32 mName;                      /* 0x1D4 */
    s32 mMap;                       /* 0x1D8 */
    s32 mNeedsItem;                 /* 0x1DC */
    s32 mIsShown;                   /* 0x1E0  with mNeedsItem */
    s32 x1e4_;                      /* 0x1E4  1: the control's flag 0x10 is set (option 'n') */
    u8 x1e8_[8];
} RadarSpot;
CHECK_SIZEOF(RadarSpot, 0x1F0);

enum { kItemDetector = 9 };

/* 0: there is a message whose first word is 0. */
static s32 SpotStays(s32 name) {
    Message* message;
    s32 i, count;

    count = MessagesFor(name, &message);
    for (i = 0; i < count; i++) {
        switch (message->mWords[0]) {
        case 0:
            return 0;
        }
        message++;
    }
    return 1;
}

static void RadarSpotUpdate(RadarSpot* self) {
    switch (SpotStays(self->mName)) {
    case 0:
        self->x1e4_ = 1;
        self->mControl.mFlags |= 0x10;
        fn_7F024060(&self->mControl, 0);
        fn_7F023170(&self->mControl);
        ActorEnd(self);
        return;
    }
    if (self->x1e4_ != 1) {
        self->mControl.mFlags &= ~0x10;
    } else {
        self->mControl.mFlags |= 0x10;
    }
    if (self->mNeedsItem) {
        if (gState->mItem == kItemDetector) {
            if (self->mIsShown == 0) {
                self->mIsShown = 1;
                fn_7F03C1BC(&self->mMark, 1);
                fn_7F023170(&self->mControl);
            }
        } else if (self->mIsShown == 1) {
            self->mIsShown = 0;
            fn_7F03C1CC(&self->mMark, 1);
            fn_7F023170(&self->mControl);
        }
    }
}

static s32 RadarSpotInit(RadarSpot* self, s32 name, s32 map) {
    s32 above, below;

    self->mName = name;
    self->mMap = map;
    if (fn_7F022FB4(&self->mControl, name, 0, 2) < 0) {
        return -1;
    }
    fn_7F023EA8(&self->mControl);
    if (ScriptFind('p') != NULL) {
        self->mControl.mPosition.x = ScriptNextNumber();
        self->mControl.mPosition.y = ScriptNextNumber();
        self->mControl.mPosition.z = ScriptNextNumber();
        self->mControl.mPosition.w = 1.0f;
    }
    if (ScriptFind('m') != NULL) {
        self->mNeedsItem = 1;
        RadarAdd(&self->mMark, &self->mControl.mPosition, 1, self->mControl.mMapBit);
        fn_7F03C1CC(&self->mMark, 1);
    } else {
        self->mNeedsItem = 0;
        RadarAdd(&self->mMark, &self->mControl.mPosition, 1, self->mControl.mMapBit);
        fn_7F03C1BC(&self->mMark, 1);
    }
    if (ScriptFind('n') != NULL) {
        self->x1e4_ = 1;
    } else {
        self->x1e4_ = 0;
    }
    if (ScriptFind('h') != NULL) {
        above = ScriptNextNumber();
        below = ScriptNextNumber();
        fn_7F03C1DC(&self->mMark, above, below);
    }
    self->mIsShown = 0;
    fn_7F023170(&self->mControl);
    return 0;
}

static void RadarSpotEnd(RadarSpot* self) {
    fn_7F023E10(&self->mControl);
    RadarRemove(&self->mMark);
}

void* NewRadarSpot(s32 name, s32 map) {
    RadarSpot* self = ActorNew(4, 0x2000, sizeof(RadarSpot), 0);

    if (self != NULL) {
        ActorSetFuncs(self, (ActorFunc)RadarSpotUpdate, (ActorFunc)RadarSpotEnd);
        if (RadarSpotInit(self, name, map) < 0) {
            ActorEnd(self);
            return NULL;
        }
    }
    return self;
}
