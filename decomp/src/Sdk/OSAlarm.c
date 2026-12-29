#include "Sdk/DVD.h"
#include "Sdk/OSRegisters.h"
#include "Sdk/PPCArch.h"

enum { kDecrementer = 8 };              /* the exception */

static struct {
    OSAlarm* mFirst;                    /* sorted by time */
    OSAlarm* mLast;
} sQueue;

static s32 OnReset(s32 last);
static OSResetFunction sReset = {OnReset, 0xFFFFFFFF};

static void OnDecrementer(u8 exception, OSContext* context);

/* Lets the decrementer run out when the alarm is due. */
static inline void SetTimer(OSAlarm* alarm) {
    s64 left = alarm->mTime - OSGetSystemTime();
    if (left < 0) {
        PPCMtdec(0);
    } else if (left < 0x80000000LL) {
        PPCMtdec((u32)left);
    } else {
        PPCMtdec(0x7FFFFFFF);
    }
}

void OSInitAlarm(void) {
    if (OSGetExceptionHandler(kDecrementer) != OnDecrementer) {
        sQueue.mFirst = sQueue.mLast = NULL;
        OSSetExceptionHandler(kDecrementer, OnDecrementer);
        OSRegisterResetFunction(&sReset);
    }
}

void OSCreateAlarm(OSAlarm* alarm) {
    alarm->mHandler = NULL;
    alarm->x4_ = 0;
}

static void Insert(OSAlarm* alarm, s64 time, OSAlarmHandler handler) {
    OSAlarm* next;
    OSAlarm* prev;

    if (0 < alarm->mPeriod) {
        s64 now = OSGetSystemTime();
        time = alarm->mStart;
        if (alarm->mStart < now) time += alarm->mPeriod * ((now - alarm->mStart) / alarm->mPeriod + 1);
    }
    alarm->mHandler = handler;
    alarm->mTime = time;

    for (next = sQueue.mFirst; next != NULL; next = next->mNext) {
        if (next->mTime <= time) continue;
        alarm->mPrev = next->mPrev;
        next->mPrev = alarm;
        alarm->mNext = next;
        prev = alarm->mPrev;
        if (prev != NULL) {
            prev->mNext = alarm;
        } else {
            sQueue.mFirst = alarm;
            SetTimer(alarm);
        }
        return;
    }
    alarm->mNext = NULL;
    prev = sQueue.mLast;
    sQueue.mLast = alarm;
    alarm->mPrev = prev;
    if (prev != NULL) {
        prev->mNext = alarm;
    } else {
        sQueue.mFirst = sQueue.mLast = alarm;
        SetTimer(alarm);
    }
}

void OSSetAlarm(OSAlarm* alarm, s64 delay, OSAlarmHandler handler) {
    s32 enabled = OSDisableInterrupts();
    alarm->mPeriod = 0;
    Insert(alarm, OSGetSystemTime() + delay, handler);
    OSRestoreInterrupts(enabled);
}

void OSCancelAlarm(OSAlarm* alarm) {
    OSAlarm* next;
    s32 enabled = OSDisableInterrupts();
    if (alarm->mHandler == NULL) {
        OSRestoreInterrupts(enabled);
        return;
    }
    next = alarm->mNext;
    if (next == NULL) {
        sQueue.mLast = alarm->mPrev;
    } else {
        next->mPrev = alarm->mPrev;
    }
    if (alarm->mPrev != NULL) {
        alarm->mPrev->mNext = next;
    } else {
        sQueue.mFirst = next;
        if (next != NULL) SetTimer(next);
    }
    alarm->mHandler = NULL;
    OSRestoreInterrupts(enabled);
}

static void Expire(u8 exception, OSContext* context) {
    OSAlarm* alarm;
    OSAlarm* next;
    OSAlarmHandler handler;
    s64 now;
    OSContext own;                      /* the handler's */

    now = OSGetSystemTime();
    alarm = sQueue.mFirst;
    if (alarm == NULL) {
        OSLoadContext(context);
#ifndef __MWERKS__
        return;                         /* the game's OSLoadContext never comes back, the stand-in does */
#endif
    }
    if (now < alarm->mTime) {
        SetTimer(alarm);
        OSLoadContext(context);
#ifndef __MWERKS__
        return;
#endif
    }

    next = alarm->mNext;
    sQueue.mFirst = next;
    if (next == NULL) {
        sQueue.mLast = NULL;
    } else {
        next->mPrev = NULL;
    }

    handler = alarm->mHandler;
    alarm->mHandler = NULL;
    if (0 < alarm->mPeriod) Insert(alarm, 0, handler);
    if (sQueue.mFirst != NULL) SetTimer(sQueue.mFirst);

    OSDisableScheduler();
    OSClearContext(&own);
    OSSetCurrentContext(&own);
    handler(alarm, context);
    OSClearContext(&own);
    OSSetCurrentContext(context);
    OSEnableScheduler();
    OSReschedule();
    OSLoadContext(context);
}

#ifdef __MWERKS__
static asm void OnDecrementer(register u8 exception, register OSContext* context) {
    nofralloc
    SAVE_REGISTERS(context)
    stwu r1, -8(r1)
    b Expire
}
#else
static void OnDecrementer(u8 exception, OSContext* context) { Expire(exception, context); }     /* a stand-in: keeps no registers */
#endif

/* The last time, cancels all of them but the disc drive's. */
static s32 OnReset(s32 last) {
    OSAlarm* alarm;
    OSAlarm* next;
    if (last) {
        for (alarm = sQueue.mFirst, next = alarm != NULL ? alarm->mNext : NULL; alarm != NULL;
             alarm = next, next = alarm != NULL ? alarm->mNext : NULL) {
            if (!DVDIsOwnAlarm(alarm)) OSCancelAlarm(alarm);
        }
    }
    return 1;
}
