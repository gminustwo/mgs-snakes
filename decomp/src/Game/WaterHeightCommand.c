#include "Engine/Script.h"
#include "Game/Situation.h"

/* The script's command that says how high the water of a stage stands ('l') and what lbl_80556DE8 is ('s'). */

s32 WaterHeightCommand(char* at) {
    lbl_80556DEC = ScriptNumber('l', 0);
    if (ScriptFind('s') != NULL) {
        lbl_80556DE8 = ScriptNextNumber();
    }
    return 0;
}
