#include "Engine/BootPad.h"
#include "Sdk/VI.h"

typedef struct Last {
    PADStatus mPads[4];
    u32 mRetrace;                   /* 0x30  when they were read last */
    u32 mResult;
} Last;

static Last sLast;

void BootPadsReset(u32 mask) {
    PADReset(mask);
}

u32 BootPadsRead(PADStatus* pads) {
    s32 i;
    u32 retrace = VIGetRetraceCount();
    Last* last = &sLast;
    if (last->mRetrace != retrace) {
        last->mRetrace = retrace;
        last->mResult = PADRead(last->mPads);
        if (last->mPads[0].err != 0 && last->mPads[0].err == -1) PADReset(0x80000000);
    }
    for (i = 0; i < 4; i++) pads[i] = last->mPads[i];
    return last->mResult;
}
