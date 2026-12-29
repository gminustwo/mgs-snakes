#include "Engine/Actor.h"
#include "Engine/Script.h"
#include "Game/GameTask.h"
#include "Game/SnakeActor.h"

/* Calls a function of the script when the lowest bit of Snake's status (gSnakeStatus) is set, and another one when it goes. */
typedef struct ScriptOnStatus {
    ActorListEnd mActor;            /* 0x00  as much as an actor that has no owner needs */
    s32 mName;                      /* 0x20 */
    s32 mMap;                       /* 0x24 */
    s32 mEnterFunction;             /* 0x28  0: none */
    s32 mLeaveFunction;             /* 0x2C */
    s32 mWasSet;                    /* 0x30 */
} ScriptOnStatus;
CHECK_SIZEOF(ScriptOnStatus, 0x34);

static void ScriptOnStatusUpdate(ScriptOnStatus* self) {
    if (self->mEnterFunction > 0 && self->mWasSet == 0 && SnakeSharedHas(1)) {
        GameScriptCallInPlay(self->mEnterFunction, NULL);
    }
    if (self->mLeaveFunction > 0 && self->mWasSet != 0 && !SnakeSharedHas(1)) {
        GameScriptCallInPlay(self->mLeaveFunction, NULL);
    }
    self->mWasSet = SnakeSharedHas(1);
}

static void ScriptOnStatusEnd(ScriptOnStatus* self) {
}

static s32 ScriptOnStatusInit(ScriptOnStatus* self, s32 name, s32 map) {
    self->mName = name;
    self->mMap = map;
    self->mEnterFunction = 0;
    self->mLeaveFunction = 0;
    if (ScriptFind('e') != NULL) {
        self->mEnterFunction = ScriptNextNumber();
    }
    if (ScriptFind('l') != NULL) {
        self->mLeaveFunction = ScriptNextNumber();
    }
    self->mWasSet = SnakeSharedHas(1);
    return 0;
}

void* NewScriptOnStatus(s32 name, s32 map) {
    ScriptOnStatus* self = ActorNew(8, 0x2000, sizeof(ScriptOnStatus), 0);

    if (self != NULL) {
        ActorSetFuncs(self, (ActorFunc)ScriptOnStatusUpdate, (ActorFunc)ScriptOnStatusEnd);
        if (ScriptOnStatusInit(self, name, map) < 0) {
            ActorEnd(self);
            return NULL;
        }
    }
    return self;
}
