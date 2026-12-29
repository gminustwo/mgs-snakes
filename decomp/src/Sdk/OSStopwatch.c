#include "Sdk/OS.h"

void OSInitStopwatch(OSStopwatch* watch, const char* name) {
    watch->mName = name;
    watch->mTotal = 0;
    watch->mCount = 0;
    watch->mShortest = 0x00000000FFFFFFFF;
    watch->mLongest = 0;
}

void OSStartStopwatch(OSStopwatch* watch) {
    watch->mRuns = 1;
    watch->mStart = OSGetTime();
}

void OSStopStopwatch(OSStopwatch* watch) {
    s64 time;

    if (watch->mRuns) {
        time = OSGetTime() - watch->mStart;
        watch->mTotal += time;
        watch->mRuns = 0;
        watch->mCount++;
        if (watch->mLongest < time) watch->mLongest = time;
        if (time < watch->mShortest) watch->mShortest = time;
    }
}

s64 OSCheckStopwatch(OSStopwatch* watch) {
    s64 total = watch->mTotal;

    if (watch->mRuns) total += OSGetTime() - watch->mStart;
    return total;
}

void OSResetStopwatch(OSStopwatch* watch) {
    OSInitStopwatch(watch, watch->mName);
}
