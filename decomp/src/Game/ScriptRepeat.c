#include "Engine/Actor.h"
#include "Engine/Message.h"
#include "Engine/Script.h"
#include "Game/GameTask.h"

/* Calls a function of the script (or runs a block) every frame for a while, and another one at the end. */
typedef struct ScriptRepeat {
    ActorListEnd mActor;            /* 0x00  as much as an actor that has no owner needs */
    ScriptArgs mArgs;               /* 0x20  one: the frames that are left after this one */
    s32 mValues[2];                 /* 0x28 */
    s32 mFunction;                  /* 0x30  called every frame, 0: none; then */
    s32 mCode;                      /* 0x34  this is run */
    s32 mEndFunction;               /* 0x38  the same for the end */
    s32 mEndCode;                   /* 0x3C */
    s32 mTime;                      /* 0x40  0: until a message 0 */
    s32 mName;                      /* 0x44 */
} ScriptRepeat;
CHECK_SIZEOF(ScriptRepeat, 0x48);

static s32 ScriptRepeatIsStopped(ScriptRepeat* self) {
    Message* message;
    s32 count = MessagesFor(self->mName, &message);

    if (count != 0) {
        while (--count >= 0) {
            if (message->mWords[0] == 0) {
                return 1;
            }
            message++;
        }
    }
    return 0;
}

static void ScriptRepeatUpdate(ScriptRepeat* self) {
    if (ScriptRepeatIsStopped(self)) {
        ActorEnd(self);
        return;
    }
    self->mValues[0] = self->mTime - 1;
    if (self->mFunction != 0) {
        GameScriptCallInPlay(self->mFunction, &self->mArgs);
    } else if (self->mCode != 0) {
        GameScriptRunInPlay((char*)self->mCode, &self->mArgs);
    }
    if (self->mTime > 0 && --self->mTime <= 0) {
        ActorEnd(self);
    }
}

static void ScriptRepeatEnd(ScriptRepeat* self) {
    if (self->mEndFunction != 0) {
        GameScriptCallInPlay(self->mEndFunction, NULL);
    } else if (self->mEndCode != 0) {
        GameScriptRunInPlay((char*)self->mEndCode, NULL);
    }
}

void* NewScriptRepeat(s32 name) {
    ScriptRepeat* self = ActorNew(8, 0x2000, sizeof(ScriptRepeat), 0);

    if (self != NULL) {
        ActorSetFuncs(self, (ActorFunc)ScriptRepeatUpdate, (ActorFunc)ScriptRepeatEnd);
        self->mFunction = ScriptNumber('p', 0);
        self->mCode = ScriptNumber('e', 0);
        self->mEndFunction = ScriptNumber('R', 0);
        self->mEndCode = ScriptNumber('X', 0);
        self->mTime = ScriptNumber('t', 0);
        self->mArgs.mCount = 1;
        self->mArgs.mValues = self->mValues;
        self->mName = name;
    }
    return self;
}
