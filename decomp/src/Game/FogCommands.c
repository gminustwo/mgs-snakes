#include "Engine/Actor.h"
#include "Engine/Script.h"
#include "Engine/View.h"
#include "Game/FogCommands.h"
#include "Game/FogFade.h"

/* Script commands for the fog of a stage. */

/* What was set last. */
static u8 sColor[3];
static f32 sStart = 1310720.0f;
static f32 sEnd = 1376256.0f;

/* Options: c the color, n where it begins, f where it hides all, z: nothing is drawn farther away, t the time. */
void* FogCommandSet(void) {
    u8 red = sColor[0], green = sColor[1], blue = sColor[2];
    f32 start, end;
    s32 time;

    if (ScriptFind('c')) {
        red = ScriptNextNumber();
        green = ScriptNextNumber();
        blue = ScriptNextNumber();
    }
    start = sStart;
    sColor[0] = red;
    sColor[1] = green;
    sColor[2] = blue;
    if (ScriptFind('n')) {
        start = ScriptNextNumber();
    }
    sStart = start;
    end = sEnd;
    if (ScriptFind('f')) {
        end = ScriptNextNumber();
    }
    sEnd = end;
    if (ScriptFind('z')) {
        ViewSetDepth(50.0f, 10000.0f + end);
    }
    time = 0;
    if (ScriptFind('t')) {
        time = ScriptNextNumber();
    }
    gFogIsOn = 0;
    gFogIsOff = 0;
    lbl_8059F250 = 0;
    lbl_8059F254 = 0.0f;
    lbl_8059F258 = 0.0f;
    return NewFogFade(red, green, blue, time, start, end);
}

/* Options: n, f the same, by default as they are now. An f of 0 takes the range back. */
void* FogCommandRange(void) {
    f32 start = gFogStart;
    f32 end = gFogEnd;

    if (ScriptFind('n')) {
        start = ScriptNextNumber();
    }
    if (ScriptFind('f')) {
        end = ScriptNextNumber();
    }
    if (0.0f == end) {
        lbl_8059F250 = 0;
        lbl_8059F254 = 0.0f;
        lbl_8059F258 = 0.0f;
    } else {
        lbl_8059F250 = 1;
        lbl_8059F254 = start;
        lbl_8059F258 = end;
    }
    return NULL;
}
