#include "Sdk/Hardware.h"
#include "Sdk/SI.h"
#include "Sdk/VI.h"

/* How often the controllers are asked, for a time between two answers of 0 to 11 ms */
typedef struct Rate {
    u16 mLines;             /* of the picture, from one time to the next */
    u8 mTimes;              /* in each picture */
} Rate;
CHECK_SIZEOF(Rate, 4);

enum { kNumRates = 12 };
enum { kViClock = 54 };     /* gViRegs; bit 0: twice as fast, for progressive pictures */

static u32 sMilliseconds;

static Rate sRates60[kNumRates] = {
    {246, 2}, {15, 18}, {30, 9}, {44, 6}, {52, 5}, {65, 4}, {87, 3}, {87, 3}, {87, 3}, {131, 2}, {131, 2}, {131, 2}
};
static Rate sRates50[kNumRates] = {
    {296, 2}, {15, 21}, {29, 11}, {45, 7}, {52, 6}, {63, 5}, {78, 4}, {104, 3}, {104, 3}, {104, 3}, {104, 3}, {156, 2}
};

void SISetSamplingRate(u32 milliseconds) {
    Rate* rates;
    s32 enabled;
    if (milliseconds > kNumRates - 1) milliseconds = kNumRates - 1;
    enabled = OSDisableInterrupts();
    sMilliseconds = milliseconds;
    switch ((s32)VIGetTvFormat()) {
    case kViNtsc:
    case kViMpal:
    case kViEurgb60:
        rates = sRates60;
        break;
    case kViPal:
        rates = sRates50;
        break;
    default:
        OSReport("SISetSamplingRate: unknown TV format. Use default.");
        milliseconds = 0;
        rates = sRates60;
        break;
    }
    SISetXY((gViRegs[kViClock] & 1 ? 2 : 1) * rates[milliseconds].mLines, rates[milliseconds].mTimes);
    OSRestoreInterrupts(enabled);
}

void SIRefreshSamplingRate(void) { SISetSamplingRate(sMilliseconds); }
