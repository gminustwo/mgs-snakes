#include "Engine/Script.h"
#include "Game/Situation.h"

/* A script command: its option v is the voice that calls when Snake is dead. */
s32 fn_7F235E20(void) {
    lbl_80556E1C = ScriptNumber('v', -1);
    return 0;
}
