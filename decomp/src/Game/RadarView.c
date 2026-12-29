#include "Game/Control.h"
#include "Game/Radar.h"

/* What many actors use of their radar mark and their control. A guess: functions of headers, kept once, in the file that used them first;
 * fn_7F041A9C in Game/Ocelot.c is another one. */

void fn_7F03C1BC(RadarMark* mark, s32 flags) {
    mark->mFlags |= flags;
}

void fn_7F03C1CC(RadarMark* mark, s32 flags) {
    mark->mFlags &= ~flags;
}

void fn_7F03C1DC(RadarMark* mark, f32 above, f32 below) {
    mark->x1c_ = 2.0f / (above - below);
    mark->x18_ = -(above + below) / 2.0f * mark->x1c_;
}

s32 fn_7F03C214(Control* control, u32 name) {
    ControlZones* zones = (ControlZones*)control;
    u32* at;
    s32 count;

    if (control != NULL) {
        count = zones->mCount;
        at = zones->mNames;
        while (--count >= 0) {
            if ((*at & 0xFFFFFF) == name) {
                return 1;
            }
            at++;
        }
    }
    return 0;
}
