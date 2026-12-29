#ifndef GAME_SCRIPTEVENTS_H
#define GAME_SCRIPTEVENTS_H

#include "Engine/Script.h"

/* Functions of the stage's script that the game calls when something happens. The script sets them with a command. */

/* The names are the option letters of that command; what most of them stand for is open. */
enum {
    kScriptEventL,
    kScriptEventR,
    kScriptEventG,
    kScriptEventC,
    kScriptEventI,
    kScriptEventW,
    kScriptEventE,
    kScriptEventD,
    kScriptEventA,
    kScriptEventS,
    kScriptEventQ,
    kScriptEvents
};

void ScriptEventsClear(void);                               /* 7F017340 */
s32 ScriptEventCall(s32 event);                             /* 7F017368 */
s32 ScriptEventCallWith(s32 event, ScriptArgs* args);       /* 7F01738C */
s32 ScriptEventsCommand(char* at);                          /* 7F0173C4 */

#endif
