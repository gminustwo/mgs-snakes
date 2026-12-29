#include "Engine/Script.h"
#include "Game/GuardTools.h"

/* Reading an option's values into arrays, and a script's function with one argument. */

s32 fn_7F174A8C(char* at, s32* out) {
    s32 count = 0;

    while (ScriptMore() != NULL) {
        *out = ScriptNextNumber();
        out++;
        count++;
    }
    return count;
}

/* The first value goes to first, the others to out; returns how many others, -1: not even the first. */
s32 ScriptFirstAndRest(s32* first, s32* out) {
    s32 count = 0;

    *first = 0;
    if (ScriptMore() == NULL) {
        return -1;
    }
    *first = ScriptNextNumber();
    while (ScriptMore() != NULL) {
        *out = ScriptNextNumber();
        out++;
        count++;
    }
    return count;
}

/* name 0: nothing */
void ScriptCallWith(s32 name, s32 value) {
    ScriptArgs args;

    args.mCount = 1;
    args.mValues = &value;
    fn_7F174790(name, &args);
}
