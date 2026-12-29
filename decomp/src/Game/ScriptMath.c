#include "Engine/Math.h"
#include "Engine/Script.h"

/* Functions of the script that calculate. Angles are 4096 to a turn, and so is a result of 1. */

static f32 AngleSine(s32 angle) {
    angle = angle << 20 >> 20;
    if (angle > 0x400) {
        angle = 0x800 - angle;
    }
    if (angle < -0x400) {
        angle = -0x800 - angle;
    }
    return sinf(3.1415927f * angle / 2048.0f);
}

/* A check whose text is thrown away (a guess) */
s32 CheckCommand(char* at) {
    if (ScriptNextNumber() == 0) {
        ScriptNextString();
    }
    return 0;
}

s32 SinCommand(char* at) {
    return (s32)(4096.0f * AngleSine(ScriptNextNumber()));
}

s32 CosCommand(char* at) {
    return (s32)(4096.0f * AngleSine(ScriptNextNumber() + 0x400));
}

s32 AtanCommand(char* at) {
    s32 x = ScriptNextNumber();
    s32 y = ScriptNextNumber();

    return (s32)(2048.0f * Atan2F(y, x) / 3.1415927f) & 0xFFF;
}

/* how far it is from one angle to another */
s32 AngleBetweenCommand(char* at) {
    s32 from = ScriptNextNumber();
    s32 way = (ScriptNextNumber() - from) & 0xFFF;

    way = way <= 0x800 ? way : way - 0x1000;
    return way < 0 ? -way : way;
}

s32 AbsCommand(char* at) {
    s32 x = ScriptNextNumber();

    return x < 0 ? -x : x;
}
