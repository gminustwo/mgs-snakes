#include "Sdk/Hardware.h"
#include "Sdk/OS.h"

/* The console's reset button. It bounces, so a press counts after 100 microseconds, and a release after 40 milliseconds. */

enum { kButtonUp = 0x10000 };       /* gPiRegs[0] */

#ifdef __MWERKS__
u8 gPressEvery : 0x800030E3;                /* the lowest five bits: act as if it were pressed after so many minutes (for tests) */
#else
#define gPressEvery (*(u8*)0x800030E3)
#endif

#define TICKS_OF_US(us) ((us) * (TICKS_PER_SECOND / 125000) / 8)
#define TICKS_OF_MS(ms) ((ms) * (TICKS_PER_SECOND / 1000))

typedef void (*ResetButtonCallback)(void);


static ResetButtonCallback sCallback;
static s32 sDown;
static s32 sState;                          /* the last answer */
static s64 sHeldUp;                         /* since when; 0: it was never let go */
static s64 sHeldDown;

void ResetButtonInterrupt(s16 interrupt, OSContext* context) {
    ResetButtonCallback callback;

    sHeldDown = OSGetSystemTime();
    while (OSGetSystemTime() - sHeldDown < TICKS_OF_US(100) && !(gPiRegs[0] & kButtonUp)) {}
    if (!(gPiRegs[0] & kButtonUp)) {
        sState = sDown = 1;
        OSMaskInterrupts(0x200);
        if (sCallback != NULL) {
            callback = sCallback;
            sCallback = NULL;
            callback();
        }
    }
    gPiRegs[0] = 2;
}

s32 OSGetResetButtonState(void) {
    s32 enabled = OSDisableInterrupts();
    s32 state;
    s64 now = OSGetSystemTime();

    if (!(gPiRegs[0] & kButtonUp)) {
        if (!sDown) {
            sDown = 1;
            state = sHeldUp != 0 ? 1 : 0;
            sHeldDown = now;
        } else {
            state = sHeldUp != 0 || TICKS_OF_US(100) < now - sHeldDown ? 1 : 0;
        }
    } else if (sDown) {
        sDown = 0;
        state = sState;
        if (state) sHeldUp = now;
        else sHeldUp = 0;
    } else if (sHeldUp != 0 && now - sHeldUp < TICKS_OF_MS(40)) {
        state = 1;
    } else {
        state = 0;
        sHeldUp = 0;
    }
    sState = state;
    if (gPressEvery & 0x1F) {
        s64 wait = (gPressEvery & 0x1F) * 60;
        s64 first = gOSStartTime + wait * TICKS_PER_SECOND;

        if (first < now) {
            now -= first;
            now /= TICKS_PER_SECOND;
            now /= 2;
            if ((now & 1) == 0) state = 1;
            else state = 0;
        }
    }
    OSRestoreInterrupts(enabled);
    return state;
}
