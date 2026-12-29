#include "Engine/GameState.h"
#include "Engine/Resource.h"
#include "Engine/ScriptCode.h"

static s32 sScriptName;                             /* 805A16F4 */

static s32 ScriptLoadFile(void* data, s32 id) {
    if ((id & 0xFFFFFF) == sScriptName) {
        ScriptLoad(data);
    }
    return 1;
}

void ScriptSetName(s32 name) {
    sScriptName = name;
}

void ScriptInit(void) {
    ScriptClearStacks();
    GameStateClear();
    ScriptClearCommands();
    ScriptAddOwnCommands();
    ResourceSetLoader('g', ScriptLoadFile);
    ScriptSetName(0x180720);        /* "scenerio" */
}

void ScriptReset(void) {
    ScriptClearTemps();
}
