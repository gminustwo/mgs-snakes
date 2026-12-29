#include "Engine/Script.h"

/* Fills an array of the script with the values that follow its name. */
s32 ArraySetCommand(char* at) {
    ScriptRef array;
    s32 i;

    ScriptNextRef(&array);
    for (i = 0; ScriptMore() != NULL; i++) {
        ScriptRefSet(&array, i, ScriptNextNumber());
    }
    return 0;
}
