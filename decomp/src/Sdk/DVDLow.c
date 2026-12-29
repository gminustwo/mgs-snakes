#include "Sdk/DVDPriv.h"
#include "Sdk/Hardware.h"

/* The disk drive, one command at a time. */

/* gDiRegs */
enum { kStatus = 0, kCover = 1, kCommand = 2, kMemory = 5, kLength = 6, kControl = 7 };
/* kStatus and kCover hold each interrupt beside the bit to its right, which lets it through; writing 1 ends it */
enum { kStatusMasks = 0x2A, kStatusInterrupts = 0x54, kErrorInterrupt = 4, kDoneInterrupt = 0x10, kBreakInterrupt = 0x40 };
enum { kCoverMask = 2, kCoverInterrupt = 4 };
enum { kStart = 1, kStartDma = 3 };             /* kControl */

enum { kReset = 9 };                            /* gPiRegs */

#define TIMEOUT (TICKS_PER_SECOND * 10)
#define TIMEOUT_LONG (TICKS_PER_SECOND * 20)
enum { kLongRead = 0xA00000 };

/* What waits for the end of the command before it. */
enum { kEnd = -1, kRead = 1, kSeek = 2 };
typedef struct DVDLowCommand {
    s32 mKind;
    void* mTo;
    u32 mLength;
    u32 mOffset;                    /* 0x0C */
    DVDLowCallback mDone;
} DVDLowCommand;
CHECK_SIZEOF(DVDLowCommand, 0x14);

typedef struct DVDLowPlace {
    void* mTo;
    u32 mLength;
    u32 mOffset;
} DVDLowPlace;

static DVDLowCommand sCommands[3];
static OSAlarm sWaitAlarm;
static OSAlarm sTimeoutAlarm;
static OSAlarm sBreakAlarm;         /* never set */
static DVDLowPlace sLastRead;
static DVDLowPlace sThisRead;

static volatile s32 sFirstRead = 1;
static volatile s32 sStopAtNext;
static u32 sReadLength;
static DVDLowCallback sDone;
static DVDLowCallback sCoverDone;
static volatile s64 sResetTime;
static volatile u32 sWasReset;
static volatile s32 sWaitsForCover;
static s32 sBreaking;
static volatile u32 sSeekMode;      /* 0 to read at once, 1 to seek first where the drive needs it */
static u32 sSeekPlace;
static volatile s64 sReadEnd;
static s64 sReadStart;
static volatile s32 sReading;
static volatile s32 sNextCommand;

static void DVDLowReadNow(void* to, u32 length, u32 offset, DVDLowCallback done);

void DVDLowInitWA(void) {
    sNextCommand = 0;
    sCommands[0].mKind = kEnd;
    DVDLowSetWAType(0, 0);
    OSInitAlarm();
}

static inline s32 NextCommand(void) {
    s32 next = sNextCommand;
    if (sCommands[next].mKind == kRead) {
        sNextCommand++;
        DVDLowReadNow(sCommands[next].mTo, sCommands[next].mLength, sCommands[next].mOffset, sCommands[next].mDone);
        return 1;
    }
    if (sCommands[next].mKind == kSeek) {
        sNextCommand++;
        DVDLowSeek(sCommands[next].mOffset, sCommands[next].mDone);
        return 1;
    }
    return 0;
}

void DVDInterrupt(s16 interrupt, OSContext* context) {
    OSContext own;
    DVDLowCallback done;
    u32 why = 0;
    u32 status, masks, interrupts;

    if (sReading) {
        sReadEnd = OSGetSystemTime();
        sFirstRead = 0;
        sLastRead.mTo = sThisRead.mTo;
        sLastRead.mLength = sThisRead.mLength;
        sLastRead.mOffset = sThisRead.mOffset;
        if (sStopAtNext == 1) why |= kDvdStopped;
    }
    sReading = 0;
    sStopAtNext = 0;

    status = gDiRegs[kStatus];
    masks = status & kStatusMasks;
    interrupts = status & kStatusInterrupts & masks << 1;
    if (interrupts & kBreakInterrupt) why |= kDvdStopped;
    if (interrupts & kDoneInterrupt) why |= kDvdDone;
    if (interrupts & kErrorInterrupt) why |= kDvdError;
    if (why != 0) {
        sWasReset = 0;
        OSCancelAlarm(&sTimeoutAlarm);
    }
    gDiRegs[kStatus] = interrupts | masks;

    /* The cover seems to move right after a reset */
    if (sWasReset && OSGetSystemTime() - sResetTime < TICKS_OF_MS(200)) {
        status = gDiRegs[kCover];
        masks = status & kCoverMask;
        interrupts = status & kCoverInterrupt & masks << 1;
        if (interrupts & kCoverInterrupt) {
            if (sCoverDone != NULL) sCoverDone(kDvdCoverClosed);
            sCoverDone = NULL;
        }
        gDiRegs[kCover] = gDiRegs[kCover];
    } else if (sWaitsForCover) {
        status = gDiRegs[kCover];
        masks = status & kCoverMask;
        interrupts = status & kCoverInterrupt & masks << 1;
        if (interrupts & kCoverInterrupt) why |= kDvdCoverClosed;
        gDiRegs[kCover] = interrupts | masks;
        sWaitsForCover = 0;
    } else {
        gDiRegs[kCover] = 0;
    }

    if ((why & kDvdStopped) && !sBreaking) why &= ~kDvdStopped;
    if (why & kDvdDone) {
        if (NextCommand()) return;
    } else {
        sCommands[0].mKind = kEnd;
        sNextCommand = 0;
    }

    OSClearContext(&own);
    OSSetCurrentContext(&own);
    if (why != 0) {
        done = sDone;
        sDone = NULL;
        if (done != NULL) done(why);
        sBreaking = 0;
    }
    OSClearContext(&own);
    OSSetCurrentContext(context);
}

static void DVDAlarmForWA(OSAlarm* alarm, OSContext* context) { NextCommand(); }

static void DVDAlarmForTimeout(OSAlarm* alarm, OSContext* context) {
    OSContext own;
    DVDLowCallback done;

    OSMaskInterrupts(0x400);
    OSClearContext(&own);
    OSSetCurrentContext(&own);
    done = sDone;
    sDone = NULL;
    if (done != NULL) done(kDvdTimeout);
    OSClearContext(&own);
    OSSetCurrentContext(context);
}

static inline void StartTimeout(u32 ticks) {
    OSCreateAlarm(&sTimeoutAlarm);
    OSSetAlarm(&sTimeoutAlarm, ticks, DVDAlarmForTimeout);
}

static void DVDLowReadNow(void* to, u32 length, u32 offset, DVDLowCallback done) {
    sStopAtNext = 0;
    sDone = done;
    sReading = 1;
    sReadStart = OSGetSystemTime();
    gDiRegs[kCommand] = 0xA8000000;
    gDiRegs[kCommand + 1] = offset / 4;
    gDiRegs[kCommand + 2] = length;
    gDiRegs[kMemory] = (u32)(to);
    gDiRegs[kLength] = length;
    sReadLength = length;
    gDiRegs[kControl] = kStartDma;
    if (length > kLongRead) StartTimeout(TIMEOUT_LONG);
    else StartTimeout(TIMEOUT);
}

static void DVDLowSeekTwice(void* to, u32 length, u32 offset, DVDLowCallback done) {
    u32 place;
    if ((offset & ~0x7FFF) == 0) place = 0;
    else place = (offset & ~0x7FFF) + sSeekPlace;
    sCommands[0].mKind = kSeek;
    sCommands[0].mOffset = place;
    sCommands[0].mDone = done;
    sCommands[1].mKind = kRead;
    sCommands[1].mTo = to;
    sCommands[1].mLength = length;
    sCommands[1].mOffset = offset;
    sCommands[1].mDone = done;
    sCommands[2].mKind = kEnd;
    sNextCommand = 0;
    DVDLowSeek(place, done);
}

/* Whether the drive has not read that far ahead already. Blocks are 32 KB. */
#define BLOCK(place) ((place) >> 15)
static inline s32 IsFar(const DVDLowPlace* read, const DVDLowPlace* last) {
    u32 end, block, ahead;
    block = BLOCK(read->mOffset);
    end = BLOCK(last->mOffset + last->mLength - 1);
    ahead = (DVDGetCurrentDiskID()->mStreaming ? 1 : 0) ? 5 : 15;
    if (block > end - 2 || block < end + ahead + 3) return 1;
    return 0;
}

static inline void WaitThenRead(void* to, u32 length, u32 offset, DVDLowCallback done, s64 ticks) {
    sCommands[0].mKind = kRead;
    sCommands[0].mTo = to;
    sCommands[0].mLength = length;
    sCommands[0].mOffset = offset;
    sCommands[0].mDone = done;
    sCommands[1].mKind = kEnd;
    sNextCommand = 0;
    OSCreateAlarm(&sWaitAlarm);
    OSSetAlarm(&sWaitAlarm, ticks, DVDAlarmForWA);
}

s32 DVDLowRead(void* to, u32 length, u32 offset, DVDLowCallback done) {
    gDiRegs[kLength] = length;
    sThisRead.mTo = to;
    sThisRead.mLength = length;
    sThisRead.mOffset = offset;
    if (sSeekMode == 0) {
        sCommands[0].mKind = kEnd;
        sNextCommand = 0;
        DVDLowReadNow(to, length, offset, done);
    } else if (sSeekMode == 1) {
        if (sFirstRead) {
            DVDLowSeekTwice(to, length, offset, done);
        } else if (!IsFar(&sThisRead, &sLastRead)) {
            sCommands[0].mKind = kEnd;
            sNextCommand = 0;
            DVDLowReadNow(to, length, offset, done);
        } else {
            /* It begins in the block where the last one ended, or in the one behind it */
            u32 end = BLOCK(sLastRead.mOffset + sLastRead.mLength - 1);
            if (end == BLOCK(sThisRead.mOffset) || end + 1 == BLOCK(sThisRead.mOffset)) {
                s64 passed = OSGetSystemTime() - sReadEnd;
                if (TICKS_OF_MS(5) < passed) {
                    sCommands[0].mKind = kEnd;
                    sNextCommand = 0;
                    DVDLowReadNow(to, length, offset, done);
                } else {
                    WaitThenRead(to, length, offset, done, TICKS_OF_MS(5) - passed + TICKS_OF_US(500));
                }
            } else {
                DVDLowSeekTwice(to, length, offset, done);
            }
        }
    }
    return 1;
}

s32 DVDLowSeek(u32 offset, DVDLowCallback done) {
    sDone = done;
    sStopAtNext = 0;
    gDiRegs[kCommand] = 0xAB000000;
    gDiRegs[kCommand + 1] = offset / 4;
    gDiRegs[kControl] = kStart;
    StartTimeout(TIMEOUT);
    return 1;
}

s32 DVDLowWaitCoverClose(DVDLowCallback done) {
    sDone = done;
    sWaitsForCover = 1;
    sStopAtNext = 0;
    gDiRegs[kCover] = kCoverMask;
    return 1;
}

s32 DVDLowReadDiskID(void* to, DVDLowCallback done) {
    sDone = done;
    sStopAtNext = 0;
    gDiRegs[kCommand] = 0xA8000040;
    gDiRegs[kCommand + 1] = 0;
    gDiRegs[kCommand + 2] = 32;
    gDiRegs[kMemory] = (u32)(to);
    gDiRegs[kLength] = 32;
    gDiRegs[kControl] = kStartDma;
    StartTimeout(TIMEOUT);
    return 1;
}

s32 DVDLowStopMotor(DVDLowCallback done) {
    sDone = done;
    sStopAtNext = 0;
    gDiRegs[kCommand] = 0xE3000000;
    gDiRegs[kControl] = kStart;
    StartTimeout(TIMEOUT);
    return 1;
}

s32 DVDLowRequestError(DVDLowCallback done) {
    sDone = done;
    sStopAtNext = 0;
    gDiRegs[kCommand] = 0xE0000000;
    gDiRegs[kControl] = kStart;
    StartTimeout(TIMEOUT);
    return 1;
}

s32 DVDLowInquiry(void* to, DVDLowCallback done) {
    sDone = done;
    sStopAtNext = 0;
    gDiRegs[kCommand] = 0x12000000;
    gDiRegs[kCommand + 2] = 32;
    gDiRegs[kMemory] = (u32)(to);
    gDiRegs[kLength] = 32;
    gDiRegs[kControl] = kStartDma;
    StartTimeout(TIMEOUT);
    return 1;
}

s32 DVDLowAudioStream(u32 command, u32 length, u32 offset, DVDLowCallback done) {
    sDone = done;
    sStopAtNext = 0;
    gDiRegs[kCommand] = command | 0xE1000000;
    gDiRegs[kCommand + 1] = offset / 4;
    gDiRegs[kCommand + 2] = length;
    gDiRegs[kControl] = kStart;
    StartTimeout(TIMEOUT);
    return 1;
}

s32 DVDLowRequestAudioStatus(u32 command, DVDLowCallback done) {
    sDone = done;
    sStopAtNext = 0;
    gDiRegs[kCommand] = command | 0xE2000000;
    gDiRegs[kControl] = kStart;
    StartTimeout(TIMEOUT);
    return 1;
}

s32 DVDLowAudioBufferConfig(s32 on, u32 size, DVDLowCallback done) {
    sDone = done;
    sStopAtNext = 0;
    gDiRegs[kCommand] = 0xE4000000 | (on ? 0x10000 : 0) | size;
    gDiRegs[kControl] = kStart;
    StartTimeout(TIMEOUT);
    return 1;
}

void DVDLowReset(void) {
    u32 reset;
    s64 start;
    gDiRegs[kCover] = kCoverMask;
    reset = gPiRegs[kReset];
    gPiRegs[kReset] = (reset & ~4) | 1;
    start = OSGetSystemTime();
    while (OSGetSystemTime() - start < TICKS_OF_US(12)) {}
    gPiRegs[kReset] = reset | 5;
    sWasReset = 1;
    sResetTime = OSGetSystemTime();
}

s32 DVDLowBreak(void) {
    sStopAtNext = 1;
    sBreaking = 1;
    return 1;
}

DVDLowCallback DVDLowClearCallback(void) {
    DVDLowCallback old;
    gDiRegs[kCover] = 0;
    old = sDone;
    sWaitsForCover = 0;
    sDone = NULL;
    return old;
}

void DVDLowSetWAType(u32 mode, u32 place) {
    s32 enabled = OSDisableInterrupts();
    sSeekMode = mode;
    sSeekPlace = place;
    OSRestoreInterrupts(enabled);
}

/* Whether an alarm is one of this file's; for what clears all others before the console starts again (a guess). */
s32 DVDLowIsOwnAlarm(const OSAlarm* alarm) {
    if (alarm == &sBreakAlarm) return 1;
    if (alarm == &sTimeoutAlarm) return 1;
    return 0;
}
