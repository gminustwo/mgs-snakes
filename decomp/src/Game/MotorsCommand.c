#include "Engine/GameState.h"
#include "Engine/Pad.h"
#include "Engine/Script.h"

/* A function of the scripts (the table at 7F46EA9C): 1: the controller can shake, and the player hasn't turned that off. */
s32 MotorsCommand(void) {
    if (gState->mFlags & 1) {
        return 0;
    }
    return PadHasMotor(ScriptNextNumber());
}
