#include "Engine/Actor.h"
#include "Engine/GameState.h"
#include "Engine/Message.h"
#include "Engine/Script.h"
#include "Engine/System.h"
#include "Game/ItemPanels.h"
#include "Game/Items.h"
#include "Game/RationFreeze.h"

/* Rations freeze in a cold place and thaw when Snake holds them. Messages say where he is. (What it is about is a guess.) */

typedef struct RationFreeze {
    ActorListEnd mActor;            /* 0x00  without an actor's children */
    s32 mName;                      /* 0x20  where the messages go */
    s32 mMap;                       /* 0x24 */
    s32 mState;                     /* 0x28  kept in gState->x15b4_ over the stages, */
    s32 mTime;                      /* 0x2C  and this in x15b6_: how long until the next state */
    s32 mWish;                      /* 0x30  the last message */
    s32 mLength;                    /* 0x34  how long it takes to freeze */
    u8 x38_[0x1C];
    s32 mNumber;                    /* 0x54  the script's "p" */
} RationFreeze;
CHECK_SIZEOF(RationFreeze, 0x58);

enum { kWarm, kFreezes, kFrozen, kThaws, kNotRead };        /* mState */
enum { kWishStop, kWishCold, kWishFrozen, kWishWarm };      /* mWish */
enum { kRation = 1 };
enum { kStep = 50, kThawTime = 15 };                        /* frames in one of mTime; how many of these */

#define SET_STATE(self, state) gState->x15b4_ = (self)->mState = (state)
#define SET_TIME(self, time)                \
    (self)->mTime = (time);                 \
    gState->x15b6_ = (self)->mTime

static void RationFreezeUpdate(RationFreeze* self) {
    Message* message;
    s32 i;

    i = MessagesFor(self->mName, &message);
    if (i > 0) {
        for (; i > 0; i--) {
            switch (message->mWords[0]) {
            case kWishStop:
                self->mWish = kWishStop;
                break;
            case kWishCold:
                self->mWish = kWishCold;
                break;
            case kWishFrozen:
                SET_STATE(self, kFrozen);
                self->mTime = -1;
                break;
            case kWishWarm:
                self->mWish = kWishWarm;
                break;
            }
            message++;
        }
    }
    switch (self->mState) {
    case kWarm:
        fn_7F19A960(kPanelRationFrozen);
        if (self->mWish == kWishStop || self->mWish == kWishWarm) {
            SET_TIME(self, self->mLength);
            SET_STATE(self, kWarm);
            ActorEnd(self);
        } else if (gState->mItem != kRation && ItemCount(kRation) > 0 && (self->mWish == kWishCold || self->mWish == kWishFrozen)) {
            SET_STATE(self, kFreezes);
            SET_TIME(self, self->mLength);
        }
        break;
    case kFreezes:
        if (self->mWish == kWishStop || self->mWish == kWishWarm) {
            SET_TIME(self, self->mLength);
            SET_STATE(self, kWarm);
            ActorEnd(self);
        } else if (gPause == 0) {
            if (ItemCount(kRation) > 0) {
                if (gFrames % kStep == 0) {
                    SET_TIME(self, self->mTime - 1);
                }
                if (self->mTime < 0) {
                    SET_STATE(self, kFrozen);
                }
                if (gState->mItem == kRation) {
                    SET_TIME(self, self->mLength);
                    SET_STATE(self, kWarm);
                }
            } else {
                SET_TIME(self, self->mLength);
                SET_STATE(self, kWarm);
            }
        }
        break;
    case kFrozen:
        fn_7F19A94C(kPanelRationFrozen);
        if (gState->mItem == kRation || self->mWish == kWishWarm) {
            SET_STATE(self, kThaws);
            SET_TIME(self, kThawTime);
        }
        break;
    case kThaws:
        if (gPause == 0) {
            if (gFrames % kStep == 0) {
                SET_TIME(self, self->mTime - 1);
            }
            if (self->mTime < 0) {
                SET_STATE(self, kWarm);
                SET_TIME(self, self->mLength);
            }
            if (gState->mItem != kRation && ItemCount(kRation) > 0 && (self->mWish == kWishCold || self->mWish == kWishFrozen)) {
                SET_STATE(self, kFrozen);
            }
        }
        /* and on */
    case kNotRead:
        if (gState->mDifficulty == 10) {
            SET_STATE(self, kWarm);
            ActorEnd(self);
        } else {
            self->mTime = gState->x15b6_;
            self->mState = gState->x15b4_;
        }
        break;
    }
}

static void RationFreezeEnd(RationFreeze* self) {
}

static s32 RationFreezeInit(RationFreeze* self, s32 name, s32 map) {
    self->mName = name;
    self->mMap = map;
    if (ScriptFind('s') != NULL) {
        self->mLength = ScriptNextNumber();
    } else {
        self->mLength = 480;
    }
    if (ScriptFind('p') != NULL) {
        self->mNumber = ScriptNextNumber();
    }
    self->mState = kNotRead;
    return 0;
}

void* NewRationFreeze(s32 name, s32 map) {
    RationFreeze* self = ActorNew(10, 0x2000, sizeof(RationFreeze), 0xA1);

    if (self != NULL) {
        ActorSetFuncs(self, (ActorFunc)RationFreezeUpdate, (ActorFunc)RationFreezeEnd);
        if (RationFreezeInit(self, name, map) < 0) {
            ActorEnd(self);
            return NULL;
        }
    }
    return self;
}
