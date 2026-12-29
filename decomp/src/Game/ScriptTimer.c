#include "Engine/Actor.h"
#include "Engine/Memory.h"
#include "Engine/Message.h"
#include "Engine/Script.h"
#include "Engine/System.h"
#include "Game/Status.h"

/* The script's alarm clock: after a while it calls a function, which says how long it is until the next time, 0: never again. */

enum { kTimerValues = 8 };

typedef struct ScriptTimer {
    ActorListEnd mActor;            /* 0x00 */
    s32 mName;                      /* 0x20  messages to it are thrown away */
    ScriptArgs mArgs;               /* 0x24 */
    s32 mFunction;                  /* 0x2C  its name, or a block of code: the highest bit is set */
    s32 mTime;                      /* 0x30  frames that are left */
    s32 mIsOther;                   /* 0x34  "g"; nobody looks at it here */
    s32 mValues[kTimerValues];      /* 0x38  for mArgs */
} ScriptTimer;
CHECK_SIZEOF(ScriptTimer, 0x58);

static void ScriptTimerUpdate(ScriptTimer* self) {
    Message* message;
    s32 count, next;

    count = MessagesFor(self->mName, &message);
    while (count-- > 0) {
        switch (message->mWords[0]) {
        case 0:                     /* does nothing */
            break;
        }
        message++;
    }
    if (gGameStatus & 0x10000000) {
        self->mTime -= gFrameTicks;
    }
    if (--self->mTime <= 0) {
        if (self->mFunction & 0x80000000) {
            next = ScriptRun((char*)self->mFunction, &self->mArgs);
        } else {
            next = ScriptCall(self->mFunction, &self->mArgs);
        }
        if (next == 0) {
            ActorEnd(self);
        } else {
            self->mTime = next;
        }
    }
}

static void ScriptTimerEnd(ScriptTimer* self) {
}

/* time below 0: mIsOther */
static ScriptTimer* ScriptTimerMake(s32 function, ScriptArgs* args, s32 time) {
    ScriptTimer* self = ActorNew(4, 0x2000, sizeof(ScriptTimer), 0);

    if (self != NULL) {
        if (args == NULL) {
            self->mArgs.mCount = 0;
        } else {
            s32* from = args->mValues;
            s32* to;
            s32 i;
            s32 count;

            to = self->mArgs.mValues = self->mValues;
            count = *(u16*)&args->mCount;
            self->mArgs.mCount = count;
            for (i = 0; i < count; i++) {
                *to++ = *from++;
            }
        }
        if (time < 0) {
            time = -time;
            self->mIsOther = 1;
        } else {
            self->mIsOther = 0;
        }
        self->mTime = time;
        self->mFunction = function;
        ActorSetFuncs(self, (ActorFunc)ScriptTimerUpdate, (ActorFunc)ScriptTimerEnd);
    }
    return self;
}

/* The options: t the time, p a function or e code, g (not known), a up to eight values for it */
void* NewScriptTimer(s32 name, s32 where) {
    ScriptTimer* self;
    s32 time = 0;
    s32 function = 0;
    s32 count;
    s32 kind;
    s32 code;

    if (ScriptFind('t') != NULL) {
        time = ScriptNextNumber();
    }
    if (ScriptFind('p') != NULL) {
        function = ScriptNextNumber();
    }
    if (ScriptFind('e') != NULL) {
        ScriptRead(ScriptMore(), &kind, &code);
        function = code | 0x80000000;
    }
    if (ScriptFind('g') != NULL) {
        time = -time;
    }
    self = ScriptTimerMake(function, NULL, time);
    if (self != NULL) {
        self->mName = name;
        if (ScriptFind('a') != NULL) {
            self->mArgs.mValues = self->mValues;
            count = 0;
            do {
                if (ScriptMore() == NULL) {
                    break;
                }
                self->mArgs.mValues[count] = ScriptNextNumber();
                count++;
            } while (count < kTimerValues);
            self->mArgs.mCount = count;
        }
        ActorEndOn(self, name);
    }
    return self;
}

/* Runs a block of code "e" for each row of a table: "d" the values, "a" how many are in a row, "r" how many rows. */
s32 ForeachCommand(char* at) {
    ScriptArgs args;
    s32* values;
    s32 count, rows;
    s32 row;
    char* code;
    char* value;
    s32 i;

    ScriptFind('a');
    count = ScriptNextNumber();
    ScriptFind('r');
    rows = ScriptNextNumber();
    values = GV_AllocMemory(count * sizeof(s32));
    if (values == NULL) {
        return 0;
    }
    args.mCount = count;
    args.mValues = values;
    if (ScriptFind('e') == NULL) {
        GV_FreeMemory(values);
        return 0;
    }
    code = (char*)ScriptNextNumber();
    ScriptFind('d');
    value = ScriptMore();
    for (row = 0; row < rows; row++) {
        for (i = 0; i < count; i++) {
            values[i] = ScriptValue(value);
            value = ScriptMore();
        }
        ScriptRun(code, &args);
    }
    GV_FreeMemory(values);
    return 0;
}
