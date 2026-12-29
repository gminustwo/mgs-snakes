#include "Engine/Script.h"
#include "Game/ScriptLists.h"

s32 ScriptListShorts(char* at, s16* to) {
    s32 count = 0;

    for (;;) {
        at = ScriptMore();
        if (at == NULL) {
            break;
        }
        *to = ScriptValue(at);
        to++;
        count++;
    }
    return count;
}

s32 ScriptListInts(char* at, s32* to) {
    s32 count = 0;

    for (;;) {
        at = ScriptMore();
        if (at == NULL) {
            break;
        }
        *to = ScriptValue(at);
        to++;
        count++;
    }
    return count;
}
