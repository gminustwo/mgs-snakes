#include "Engine/Pad.h"
#include "Game/SnakeActor.h"
#include "Game/TankCamera.h"

/* Two entries in the table of actors that make none: a script takes the pad away from the player and gives it back. */

void* PadSwitchOff(void) {
    PadOff(0);
    fn_7F02D178(0);
    fn_7F2BC084();
    return NULL;
}

void* PadSwitchOn(void) {
    PadOn(0);
    fn_7F02D178(1);
    fn_7F2BC0B8();
    return NULL;
}
