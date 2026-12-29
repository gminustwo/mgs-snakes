#include "Sdk/Hardware.h"
#include "Sdk/OS.h"

/* The time base counts a quarter of the bus clock, 40.5 million a second, from the year 2000 on. */

enum { kDaysPerYear = 365, kDaysPerWeek = 7, kMonths = 12, kSecondsPerDay = 86400, kDaysTo2000 = 0xB2575 };

#ifdef __MWERKS__
s64 gTimeCorrection : 0x800030D8;           /* what setting the clock has changed */
#else
#define gTimeCorrection (*(s64*)0x800030D8)
#endif

#ifdef __MWERKS__
asm s64 OSGetTime(void) {
    nofralloc
again:
    mftbu r3
    mftb r4, 268
    mftbu r5
    cmpw r3, r5
    bne again
    blr
}

asm u32 OSGetTick(void) {
    nofralloc
    mftb r3, 268
    blr
}
#else
u32 OSGetTick(void) {
    u32 low;
    __asm__ volatile("mftb %0" : "=r"(low));
    return low;
}

s64 OSGetTime(void) {
    u32 high, low, again;
    do {
        __asm__ volatile("mftbu %0" : "=r"(high));
        low = OSGetTick();
        __asm__ volatile("mftbu %0" : "=r"(again));
    } while (high != again);
    return (s64)((u64)high << 32 | low);
}
#endif

s64 OSGetSystemTime(void) {
    s64* correction = &gTimeCorrection;
    s32 enabled = OSDisableInterrupts();
    s64 time = *correction + OSGetTime();

    OSRestoreInterrupts(enabled);
    return time;
}

/* The days of the year before each month. */
static s32 sYearDays[kMonths] = {0, 31, 59, 90, 120, 151, 181, 212, 243, 273, 304, 334};
static s32 sLeapYearDays[kMonths] = {0, 31, 60, 91, 121, 152, 182, 213, 244, 274, 305, 335};

static inline s32 IsLeapYear(s32 year) {
    return (year % 4 == 0 && year % 100 != 0) || year % 400 == 0;
}

static inline s32 LeapDaysBefore(s32 year) {
    if (year < 1) return 0;
    return (year + 3) / 4 - (year - 1) / 100 + (year - 1) / 400;
}

/* Days since the first of January of the year 0. */
#ifdef __MWERKS__
#pragma auto_inline off
#endif
static void DaysToDate(s32 days, OSCalendarTime* to) {
    s32 year;
    s32 before;
    s32* months;
    s32 month;

    to->mWeekDay = (days + 6) % kDaysPerWeek;
    for (year = days / kDaysPerYear; days < (before = year * kDaysPerYear + LeapDaysBefore(year)); year--) {}
    days -= before;
    to->mYear = year;
    to->mYearDay = days;
    months = IsLeapYear(year) ? sLeapYearDays : sYearDays;
    for (month = kMonths; days < months[--month];) {}
    to->mMonth = month;
    to->mDay = days - months[month] + 1;
}
#ifdef __MWERKS__
#pragma auto_inline on
#endif

void OSTicksToCalendarTime(s64 time, OSCalendarTime* to) {
    s32 seconds;
    s32 days;
    s64 rest = time % TICKS_PER_SECOND;

    if (rest < 0) rest += TICKS_PER_SECOND;
    to->mMicro = (s32)(rest * 8 / (TICKS_PER_SECOND / 125000) % 1000);
    to->mMilli = (s32)(rest / (TICKS_PER_SECOND / 1000) % 1000);
    time -= rest;
    days = (s32)(time / TICKS_PER_SECOND / kSecondsPerDay + kDaysTo2000);
    seconds = (s32)(time / TICKS_PER_SECOND % kSecondsPerDay);
    if (seconds < 0) {
        days--;
        seconds += kSecondsPerDay;
    }
    DaysToDate(days, to);
    to->mHour = seconds / 60 / 60;
    to->mMinute = seconds / 60 % 60;
    to->mSecond = seconds % 60;
}
