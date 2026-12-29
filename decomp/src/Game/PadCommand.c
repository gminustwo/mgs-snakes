#include "Engine/Script.h"
#include "Engine/Pad.h"
#include "Game/GameTask.h"

/* The script's command for the pads: takes buttons away from the player, or gives them back. */


void PadCommand(char* at) {
    s32 pad;

    if (ScriptFind('w')) {
        pad = ScriptNextNumber();
    } else {
        pad = 0;
    }
    if (ScriptFind('r')) {
        PadOffByScript(pad);
        PadOffCommand();
        return;
    }
    if (ScriptFind('m')) {
        PadMaskOutByScript(pad, ScriptNextNumber());
        return;
    }
    if (ScriptFind('p')) {
        PadPress(pad, ScriptNextNumber());
        return;
    }
    if (ScriptFind('c')) {
        if (ScriptMore() == NULL) {
            PadOnByScript(pad, 0);
            PadOnCommand();
        } else {
            s32 what = ScriptNextNumber();

            PadOnByScript(pad, what);
            if (what == 0 || (what & 1)) {
                PadOnCommand();
            }
        }
    }
}
