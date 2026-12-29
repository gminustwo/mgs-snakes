#include "Game/GameTask.h"
#include "Game/ScriptEvents.h"


static s32 sFunctions[kScriptEvents];                       /* 80556608  0: none */

void ScriptEventsClear(void) {
    s32 i;

    for (i = 0; i < kScriptEvents; i++) {
        sFunctions[i] = 0;
    }
}

s32 ScriptEventCall(s32 event) {
    return ScriptEventCallWith(event, NULL);
}

s32 ScriptEventCallWith(s32 event, ScriptArgs* args) {
    s32 result = sFunctions[event];

    if (result > 0) {
        result = GameScriptCall(result, args);
    }
    return result;
}

s32 ScriptEventsCommand(char* at) {
    if (ScriptFind('l') != NULL) {
        sFunctions[kScriptEventL] = ScriptNextNumber();
    }
    if (ScriptFind('r') != NULL) {
        sFunctions[kScriptEventR] = ScriptNextNumber();
    }
    if (ScriptFind('g') != NULL) {
        sFunctions[kScriptEventG] = ScriptNextNumber();
    }
    if (ScriptFind('c') != NULL) {
        sFunctions[kScriptEventC] = ScriptNextNumber();
    }
    if (ScriptFind('i') != NULL) {
        sFunctions[kScriptEventI] = ScriptNextNumber();
    }
    if (ScriptFind('w') != NULL) {
        sFunctions[kScriptEventW] = ScriptNextNumber();
    }
    if (ScriptFind('e') != NULL) {
        sFunctions[kScriptEventE] = ScriptNextNumber();
    }
    if (ScriptFind('d') != NULL) {
        sFunctions[kScriptEventD] = ScriptNextNumber();
    }
    if (ScriptFind('a') != NULL) {
        sFunctions[kScriptEventA] = ScriptNextNumber();
    }
    if (ScriptFind('s') != NULL) {
        sFunctions[kScriptEventS] = ScriptNextNumber();
    }
    if (ScriptFind('q') != NULL) {
        sFunctions[kScriptEventQ] = ScriptNextNumber();
    }
    return 0;
}
