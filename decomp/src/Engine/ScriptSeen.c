#include "Engine/ObjectDraw.h"
#include "Engine/Script.h"
#include "Engine/Transform.h"

/* A script function: does one of the channels (option c, their bits) see a point (p) or anything in a box (b, two corners)? */

s32 ScriptIsSeen(void) {
    Vec4 point;
    Vec4 max;
    Vec4 min;
    s32 channels = 0;
    s32 missed;

    if (ScriptFind('c') != NULL) {
        channels = ScriptNextNumber();
    }
    if (ScriptFind('p') != NULL) {
        point.x = ScriptNextNumber();
        point.y = ScriptNextNumber();
        point.z = ScriptNextNumber();
        point.w = 1.0f;
        missed = ChannelsMissPoint(&point, channels);
        return (channels & missed) != channels;
    }
    if (ScriptFind('b') != NULL) {
        max.x = ScriptNextNumber();
        max.y = ScriptNextNumber();
        max.z = ScriptNextNumber();
        max.w = 1.0f;
        min.x = ScriptNextNumber();
        min.y = ScriptNextNumber();
        min.z = ScriptNextNumber();
        min.w = 1.0f;
        missed = ChannelsMissBox((Matrix*)&kIdentity, &max, &min, channels);
        return (channels & missed) != channels;
    }
    return 0;
}
