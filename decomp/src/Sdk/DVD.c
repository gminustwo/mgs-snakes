#include "Runtime/String.h"
#include "Sdk/DVDPriv.h"
#include "Sdk/Hardware.h"

/* Runs the orders for the disc drive one after the other, and gets over what goes wrong: every step ends with an
   interrupt that starts the next one. */

enum {                              /* DVDCommandBlock::mCommand */
    kRead = 1,
    kSeek = 2,
    kChangeDisc = 3,
    kLoaderRead = 4,                /* these two before the disc is known */
    kReadDiscID = 5,
    kPlayStream = 6,
    kCancelStream = 7,
    kEndStream = 8,
    kStreamError = 9,
    kStreamPlayPlace = 10,
    kStreamStart = 11,
    kStreamLength = 12,
    kSetAudioBuffer = 13,
    kInquiry = 14,
    kLoaderChangeDisc = 15
};
enum {                              /* DVDCommandBlock::mStatus */
    kFailed = -1,
    kEnded = 0,
    kRunning = 1,
    kWaiting = 2,
    kCoverIsClosed = 3,
    kNoDisc = 4,
    kCoverIsOpen = 5,
    kWrongDisc = 6,
    kStoppedMotor = 7,
    kPaused = 8,
    kIgnored = 9,
    kCanceled = 10,
    kRetrying = 11
};
enum {                              /* what a callback gets in place of a length */
    kResultFailed = -1,
    kResultIgnored = -2,
    kResultCanceled = -3,
    kResultCoverClosed = -4
};

typedef void (*DVDState)(DVDCommandBlock* block);

static void UnknownCommand(DVDCommandBlock* block, DVDLowCallback done);
static void DVDStateReadFileTable(void);

static const char* sVersion = "<< Dolphin SDK - DVD\trelease build: Jul 23 2003 11:27:57 (0x2301) >>";

static DVDHeader sHeader __attribute__((aligned(32)));
static DVDDiskID sID __attribute__((aligned(32)));
static DVDCommandBlock sNoBlock;
static OSAlarm sResetAlarm;

static s32 sInvalidates = 1;
static void (*sOtherCommand)(DVDCommandBlock* block, DVDLowCallback done) = UnknownCommand;

OSThreadQueue gDvdWaiting;
static DVDCommandBlock* sBlock;
static DVDDiskID* sDiscID;
static OSBootInfo* sBoot;
static volatile s32 sPaused;
static volatile s32 sHasPaused;
static s32 sStreamEnds;
static s32 sFatal;
static volatile u32 sCommand;
static volatile u32 sCanceling;
static DVDCommandCallback sCancelDone;
static volatile u32 sResume;        /* how the next order starts after a canceled one */
static u32 sCancelError;            /* never set */
static u32 sLastError;
static volatile s32 sRetries;
static s32 sNeedsReset;
static s32 sFromBootRom;
static s32 sInited;
static DVDState sLastState;         /* what is tried again after an error */

static void DVDFileTableRead(u32 why);
static void DVDFailed(u32 why);
static void DVDTimedOut(void);
static void DVDStateGetError(void);
static void DVDGotError(u32 why);
static void DVDSeekedAgain(u32 why);
static void DVDGotErrorAgain(u32 why);
static void DVDStateRetry(void);
static void DVDStoppedToRetry(u32 why);
static void DVDStateCheckDisc(void);
static void DVDStateSetAudio(DVDCommandBlock* block);
static void DVDStateSetAudioFirst(DVDCommandBlock* block);
static void DVDAudioSetFirst(u32 why);
static void DVDStateReadHeader(DVDCommandBlock* block);
static void DVDStoppedWrongDisc(u32 why);
static void DVDHeaderRead(u32 why);
static void DVDAudioSet(u32 why);
static void DVDResetDone(OSAlarm* alarm, OSContext* context);
static void DVDStateCoverClosed(void);
static void DVDStateReadDiscID(DVDCommandBlock* block);
static void DVDDiscIDRead(u32 why);
static void DVDStateWaitForCover(void);
static void DVDCoverClosed(u32 why);
static void DVDStateReady(void);
static void DVDStateBusy(DVDCommandBlock* block);
static void DVDCommandDone(u32 why);

static void UnknownCommand(DVDCommandBlock* block, DVDLowCallback done) {}

void DVDInit(void) {
    u32* magic;
    if (sInited) return;
    OSRegisterVersion(sVersion);
    sInited = 1;
    DVDFsInit();
    DVDQueueClear();
    DVDLowInitWA();
    sBoot = (OSBootInfo*)0x80000000;
    sDiscID = (DVDDiskID*)0x80000000;
    OSSetInterruptHandler(0x15, DVDInterrupt);
    OSUnmaskInterrupts(0x400);
    OSInitThreadQueue(&gDvdWaiting);
    gDiRegs[0] = 0x2A;
    gDiRegs[1] = 0;
    magic = &sBoot->mMagic;
    if (*magic == 0xE5207C22) {
        OSReport("load fst\n");
        DVDLoadFileTable();
    } else if (*magic != 0x0D15EA5E) {
        sFromBootRom = 1;
    }
}

static void DVDStateReadFileTable(void) {
    sLastState = (DVDState)DVDStateReadFileTable;       /* takes no order: the frame is too small for one */
    if (sBoot->mFileTableMaxLength < sHeader.mTableLength)
        OSPanic("dvd.c", 650, "DVDChangeDisk(): FST in the new disc is too big.   ");
    DVDLowRead(sBoot->mFileTable, (sHeader.mTableLength + 31) & ~31, sHeader.mTable, DVDFileTableRead);
}

static void DVDFileTableRead(u32 why) {
    DVDCommandBlock* block;
    if (why == kDvdTimeout) {
        sBlock->mStatus = kFailed;
        DVDTimedOut();
        return;
    }
    if (why & kDvdDone) {
        sRetries = 0;
        DVDFsInit();
        block = sBlock;
        sBlock = &sNoBlock;
        block->mStatus = kEnded;
        if (block->mDone) block->mDone(0, block);
        DVDStateReady();
    } else {
        DVDStateGetError();
    }
}

static void DVDFailed(u32 why) {
    DVDCommandBlock* block;
    if (why == kDvdTimeout) {
        sBlock->mStatus = kFailed;
        DVDTimedOut();
        return;
    }
    DVDShowFatalMessage();
    sFatal = 1;
    block = sBlock;
    sBlock = &sNoBlock;
    if (block->mDone) block->mDone(kResultFailed, block);
    if (sCanceling) {
        sCanceling = 0;
        if (sCancelDone) sCancelDone(0, block);
    }
    DVDStateReady();
}

static void DVDTimedOut(void) {
    DVDStoreError(kErrorTimeout);
    DVDReset();
    DVDFailed(0);
}

static void DVDStateGetError(void) { DVDLowRequestError(DVDGotError); }

enum { kErrorOfState = 0, kErrorFatal = 1, kErrorRetry = 2, kErrorSeek = 3 };

static u32 DVDErrorKind(u32 error) {
    if (error == 0x20400) {
        sLastError = error;
        return kErrorFatal;
    }
    error &= 0xFFFFFF;
    if (error == 0x62800 || error == 0x23A00 || error == 0xB5A01) return kErrorOfState;
    sRetries++;
    if (sRetries == 2) {
        if (error == sLastError) {
            sLastError = error;
            return kErrorFatal;
        }
        sLastError = error;
        return kErrorRetry;
    }
    sLastError = error;
    if (error == 0x31100 || sBlock->mCommand == kReadDiscID) return kErrorRetry;
    return kErrorSeek;
}

/* Ends the running order if somebody wants to cancel it */
static inline s32 CheckCancel(u32 resume) {
    DVDCommandBlock* block;
    if (sCanceling) {
        sResume = resume;
        sCanceling = 0;
        block = sBlock;
        sBlock = &sNoBlock;
        block->mStatus = kCanceled;
        if (block->mDone) block->mDone(kResultCanceled, block);
        if (sCancelDone) sCancelDone(0, block);
        DVDStateReady();
        return 1;
    }
    return 0;
}

static void DVDGotError(u32 why) {
    u32 error;
    u32 state;
    u32 resume;
    u32 kind;
    if (why == kDvdTimeout) {
        sBlock->mStatus = kFailed;
        DVDTimedOut();
        return;
    }
    if (why & kDvdError) {
        sBlock->mStatus = kFailed;
        DVDStoreError(kErrorFromPort);
        DVDLowStopMotor(DVDFailed);
        return;
    }
    error = gDiRegs[8];
    state = error & 0xFF000000;
    kind = DVDErrorKind(error);
    if (kind == kErrorFatal) {
        sBlock->mStatus = kFailed;
        DVDStoreError(error);
        DVDLowStopMotor(DVDFailed);
        return;
    }
    if (kind == kErrorRetry || kind == kErrorSeek) resume = 0;
    else if (state == 0x1000000) resume = 4;
    else if (state == 0x2000000) resume = 6;
    else if (state == 0x3000000) resume = 3;
    else resume = 5;
    if (CheckCancel(resume)) return;

    if (kind == kErrorRetry) {
        DVDStoreError(error);
        DVDStateRetry();
    } else if (kind == kErrorSeek) {
        if ((error & 0xFFFFFF) == 0x31100) DVDLowSeek(sBlock->mOffset, DVDSeekedAgain);
        else sLastState(sBlock);
    } else if (state == 0x1000000) {
        sBlock->mStatus = kCoverIsOpen;
        DVDStateWaitForCover();
    } else if (state == 0x2000000) {
        sBlock->mStatus = kCoverIsClosed;
        DVDStateCoverClosed();
    } else if (state == 0x3000000) {
        sBlock->mStatus = kNoDisc;
        DVDStateWaitForCover();
    } else {
        sBlock->mStatus = kFailed;
        DVDStoreError(kErrorFromPort);
        DVDLowStopMotor(DVDFailed);
    }
}

static void DVDSeekedAgain(u32 why) {
    if (why == kDvdTimeout) {
        sBlock->mStatus = kFailed;
        DVDTimedOut();
        return;
    }
    if (why & kDvdDone) DVDStateRetry();
    else DVDLowRequestError(DVDGotErrorAgain);
}

static void DVDGotErrorAgain(u32 why) {
    if (why == kDvdTimeout) {
        sBlock->mStatus = kFailed;
        DVDTimedOut();
        return;
    }
    sBlock->mStatus = kFailed;
    if (why & kDvdError) {
        DVDStoreError(kErrorFromPort);
        DVDLowStopMotor(DVDFailed);
    } else {
        DVDStoreError(gDiRegs[8]);
        DVDLowStopMotor(DVDFailed);
    }
}

static void DVDStateRetry(void) { DVDLowStopMotor(DVDStoppedToRetry); }

static void DVDStoppedToRetry(u32 why) {
    if (why == kDvdTimeout) {
        sBlock->mStatus = kFailed;
        DVDTimedOut();
        return;
    }
    if (why & kDvdError) {
        sBlock->mStatus = kFailed;
        DVDStoreError(kErrorFromPort);
        DVDLowStopMotor(DVDFailed);
        return;
    }
    sRetries = 0;
    if (sCommand == kLoaderRead || sCommand == kReadDiscID || sCommand == kSetAudioBuffer ||
        sCommand == kLoaderChangeDisc) {
        sNeedsReset = 1;
    }
    if (!CheckCancel(2)) {
        sBlock->mStatus = kRetrying;
        DVDStateWaitForCover();
    }
}

static void DVDStateCheckDisc(void) {
    switch (sCommand) {
    case kChangeDisc:
        if (DVDCompareDiskID(&sID, sBlock->mDisk)) {
            memcpy(sDiscID, &sID, sizeof(DVDDiskID));
            sBlock->mStatus = kRunning;
            DCInvalidateRange(&sHeader, sizeof(DVDHeader));
            sLastState = DVDStateSetAudioFirst;
            DVDStateSetAudioFirst(sBlock);
        } else {
            DVDLowStopMotor(DVDStoppedWrongDisc);
        }
        break;
    default:
        if (memcmp(&sID, sDiscID, sizeof(DVDDiskID))) {
            DVDLowStopMotor(DVDStoppedWrongDisc);
        } else {
            sLastState = DVDStateSetAudio;
            DVDStateSetAudio(sBlock);
        }
        break;
    }
}

static void DVDStateSetAudio(DVDCommandBlock* block) { DVDLowAudioBufferConfig(sDiscID->mStreaming, 10, DVDAudioSet); }

static void DVDStateSetAudioFirst(DVDCommandBlock* block) { DVDLowAudioBufferConfig(sDiscID->mStreaming, 10, DVDAudioSetFirst); }

static void DVDAudioSetFirst(u32 why) {
    if (why == kDvdTimeout) {
        sBlock->mStatus = kFailed;
        DVDTimedOut();
        return;
    }
    if (why & kDvdDone) {
        sRetries = 0;
        DVDStateReadHeader(sBlock);
    } else {
        DVDStateGetError();
    }
}

static void DVDStateReadHeader(DVDCommandBlock* block) { DVDLowRead(&sHeader, sizeof(DVDHeader), kDvdHeaderPlace, DVDHeaderRead); }

static void DVDStoppedWrongDisc(u32 why) {
    if (why == kDvdTimeout) {
        sBlock->mStatus = kFailed;
        DVDTimedOut();
        return;
    }
    if (why & kDvdError) {
        sBlock->mStatus = kFailed;
        DVDStoreError(kErrorFromPort);
        DVDLowStopMotor(DVDFailed);
        return;
    }
    sRetries = 0;
    if (!CheckCancel(1)) {
        sBlock->mStatus = kWrongDisc;
        DVDStateWaitForCover();
    }
}

static void DVDHeaderRead(u32 why) {
    if (why == kDvdTimeout) {
        sBlock->mStatus = kFailed;
        DVDTimedOut();
        return;
    }
    if (why & kDvdDone) {
        sRetries = 0;
        sLastState = (DVDState)DVDStateReadFileTable;
        DVDStateReadFileTable();
    } else {
        DVDStateGetError();
    }
}

static void DVDAudioSet(u32 why) {
    if (why == kDvdTimeout) {
        sBlock->mStatus = kFailed;
        DVDTimedOut();
        return;
    }
    if (why & kDvdDone) {
        sRetries = 0;
        if (!CheckCancel(0)) {
            sBlock->mStatus = kRunning;
            DVDStateBusy(sBlock);
        }
    } else {
        DVDStateGetError();
    }
}

static void DVDResetDone(OSAlarm* alarm, OSContext* context) {
    DVDReset();
    DCInvalidateRange(&sID, sizeof(DVDDiskID));
    sLastState = DVDStateReadDiscID;
    DVDStateReadDiscID(sBlock);
}

static void DVDStateCoverClosed(void) {
    DVDCommandBlock* block;
    switch (sCommand) {
    case kLoaderRead:
    case kReadDiscID:
    case kSetAudioBuffer:
    case kLoaderChangeDisc:
        DVDQueueClear();
        block = sBlock;
        sBlock = &sNoBlock;
        if (block->mDone) block->mDone(kResultCoverClosed, block);
        DVDStateReady();
        break;
    default:
        DVDReset();
        OSCreateAlarm(&sResetAlarm);
        OSSetAlarm(&sResetAlarm, TICKS_OF_MS(1150), DVDResetDone);
        break;
    }
}

static void DVDStateReadDiscID(DVDCommandBlock* block) { DVDLowReadDiskID(&sID, DVDDiscIDRead); }

static void DVDDiscIDRead(u32 why) {
    if (why == kDvdTimeout) {
        sBlock->mStatus = kFailed;
        DVDTimedOut();
        return;
    }
    if (why & kDvdDone) {
        sRetries = 0;
        DVDStateCheckDisc();
    } else {
        DVDStateGetError();
    }
}

static void DVDStateWaitForCover(void) { DVDLowWaitCoverClose(DVDCoverClosed); }

static void DVDCoverClosed(u32 why) {
    gDiRegs[1] = 0;
    sBlock->mStatus = kCoverIsClosed;
    DVDStateCoverClosed();
}

static void DVDStateReady(void) {
    DVDCommandBlock* block;
    if (!DVDQueueHasAny()) {
        sBlock = NULL;
        return;
    }
    if (sPaused) {
        sHasPaused = 1;
        sBlock = NULL;
        return;
    }
    sBlock = DVDQueuePop();
    if (sFatal) {
        sBlock->mStatus = kFailed;
        block = sBlock;
        sBlock = &sNoBlock;
        if (block->mDone) block->mDone(kResultFailed, block);
        DVDStateReady();
        return;
    }
    sCommand = sBlock->mCommand;
    if (sResume) {
        switch (sResume) {
        case 2:
            sBlock->mStatus = kRetrying;
            DVDStateWaitForCover();
            break;
        case 3:
            sBlock->mStatus = kNoDisc;
            DVDStateWaitForCover();
            break;
        case 4:
            sBlock->mStatus = kCoverIsOpen;
            DVDStateWaitForCover();
            break;
        case 1:
        case 6:
        case 7:
            sBlock->mStatus = kCoverIsClosed;
            DVDStateCoverClosed();
            break;
        case 5:
            sBlock->mStatus = kFailed;
            DVDStoreError(sCancelError);
            DVDLowStopMotor(DVDFailed);
            break;
        }
        sResume = 0;
        return;
    }
    sBlock->mStatus = kRunning;
    DVDStateBusy(sBlock);
}

enum { kMostAtOnce = 0x80000 };     /* bytes the drive reads in one go */

static void DVDStateBusy(DVDCommandBlock* block) {
    DVDCommandBlock* done;
    sLastState = DVDStateBusy;
    switch (block->mCommand) {
    case kReadDiscID:
        gDiRegs[1] = gDiRegs[1];
        block->mPartLength = sizeof(DVDDiskID);
        DVDLowReadDiskID(block->mTo, DVDCommandDone);
        break;
    case kRead:
    case kLoaderRead:
        if (block->mLength == 0) {
            done = sBlock;
            sBlock = &sNoBlock;
            done->mStatus = kEnded;
            if (done->mDone) done->mDone(0, done);
            DVDStateReady();
            break;
        }
        gDiRegs[1] = gDiRegs[1];
        block->mPartLength = block->mLength - block->mDoneLength > kMostAtOnce ? kMostAtOnce : block->mLength - block->mDoneLength;
        DVDLowRead((u8*)block->mTo + block->mDoneLength, block->mPartLength, block->mOffset + block->mDoneLength,
                   DVDCommandDone);
        break;
    case kSeek:
        gDiRegs[1] = gDiRegs[1];
        DVDLowSeek(block->mOffset, DVDCommandDone);
        break;
    case kChangeDisc:
        DVDLowStopMotor(DVDCommandDone);
        break;
    case kLoaderChangeDisc:
        DVDLowStopMotor(DVDCommandDone);
        break;
    case kPlayStream:
        gDiRegs[1] = gDiRegs[1];
        if (sStreamEnds) {
            sBlock->mPartLength = 0;
            DVDLowRequestAudioStatus(0, DVDCommandDone);
        } else {
            sBlock->mPartLength = 1;
            DVDLowAudioStream(0, block->mLength, block->mOffset, DVDCommandDone);
        }
        break;
    case kCancelStream:
        gDiRegs[1] = gDiRegs[1];
        DVDLowAudioStream(0x10000, 0, 0, DVDCommandDone);
        break;
    case kEndStream:
        gDiRegs[1] = gDiRegs[1];
        sStreamEnds = 1;
        DVDLowAudioStream(0, 0, 0, DVDCommandDone);
        break;
    case kStreamError:
        gDiRegs[1] = gDiRegs[1];
        DVDLowRequestAudioStatus(0, DVDCommandDone);
        break;
    case kStreamPlayPlace:
        gDiRegs[1] = gDiRegs[1];
        DVDLowRequestAudioStatus(0x10000, DVDCommandDone);
        break;
    case kStreamStart:
        gDiRegs[1] = gDiRegs[1];
        DVDLowRequestAudioStatus(0x20000, DVDCommandDone);
        break;
    case kStreamLength:
        gDiRegs[1] = gDiRegs[1];
        DVDLowRequestAudioStatus(0x30000, DVDCommandDone);
        break;
    case kSetAudioBuffer:
        gDiRegs[1] = gDiRegs[1];
        DVDLowAudioBufferConfig(block->mOffset, block->mLength, DVDCommandDone);
        break;
    case kInquiry:
        gDiRegs[1] = gDiRegs[1];
        block->mPartLength = 0x20;
        DVDLowInquiry(block->mTo, DVDCommandDone);
        break;
    default:
        sOtherCommand(block, DVDCommandDone);
        break;
    }
}

#define IsReading(command) ((command) == kRead || (command) == kLoaderRead || (command) == kReadDiscID || (command) == kInquiry)

/* Numbers of more commands that read or ask; none are used. */
static u32 sMoreReads[1] = {0xFFFFFFFF};
static u32 sMoreQuestions[3] = {0xFFFFFFFF, 0xFFFFFFFF, 0xFFFFFFFF};

static inline s32 Reads(u32 command) {
    u32 i;
    if (IsReading(command)) return 1;
    for (i = 0; i < 1; i++) {
        if (command == sMoreReads[i]) return 1;
    }
    return 0;
}

static inline s32 Asks(u32 command) {
    u32 i;
    if (command == kStreamError || command == kStreamPlayPlace || command == kStreamStart || command == kStreamLength) return 1;
    for (i = 0; i < 3; i++) {
        if (command == sMoreQuestions[i]) return 1;
    }
    return 0;
}

static void DVDCommandDone(u32 why) {
    DVDCommandBlock* block;
    u32 result;
    if (why == kDvdTimeout) {
        sBlock->mStatus = kFailed;
        DVDTimedOut();
        return;
    }
    if (sCommand == kChangeDisc || sCommand == kLoaderChangeDisc) {
        if (why & kDvdError) {
            sBlock->mStatus = kFailed;
            DVDStoreError(kErrorFromPort);
            DVDLowStopMotor(DVDFailed);
            return;
        }
        sRetries = 0;
        if (sCommand == kLoaderChangeDisc) sNeedsReset = 1;
        if (!CheckCancel(7)) {
            sBlock->mStatus = kStoppedMotor;
            DVDStateWaitForCover();
        }
        return;
    }
    if (Reads(sCommand)) sBlock->mDoneLength += sBlock->mPartLength - gDiRegs[6];

    if (why & kDvdStopped) {
        sCanceling = 0;
        block = sBlock;
        sBlock = &sNoBlock;
        block->mStatus = kCanceled;
        if (block->mDone) block->mDone(kResultCanceled, block);
        if (sCancelDone) sCancelDone(0, block);
        DVDStateReady();
        return;
    }
    if (why & kDvdDone) {
        sRetries = 0;
        if (CheckCancel(0)) return;
        if (Reads(sCommand)) {
            if (sBlock->mDoneLength != sBlock->mLength) {
                DVDStateBusy(sBlock);
                return;
            }
            block = sBlock;
            sBlock = &sNoBlock;
            block->mStatus = kEnded;
            if (block->mDone) block->mDone(block->mDoneLength, block);
            DVDStateReady();
        } else if (Asks(sCommand)) {
            if (sCommand == kStreamStart || sCommand == kStreamPlayPlace) result = gDiRegs[8] << 2;
            else result = gDiRegs[8];
            block = sBlock;
            sBlock = &sNoBlock;
            block->mStatus = kEnded;
            if (block->mDone) block->mDone(result, block);
            DVDStateReady();
        } else if (sCommand == kPlayStream) {
            if (sBlock->mPartLength == 0) {
                if (gDiRegs[8] & 1) {
                    block = sBlock;
                    sBlock = &sNoBlock;
                    block->mStatus = kIgnored;
                    if (block->mDone) block->mDone(kResultIgnored, block);
                    DVDStateReady();
                } else {
                    sStreamEnds = 0;
                    sBlock->mPartLength = 1;
                    DVDLowAudioStream(0, sBlock->mLength, sBlock->mOffset, DVDCommandDone);
                }
            } else {
                block = sBlock;
                sBlock = &sNoBlock;
                block->mStatus = kEnded;
                if (block->mDone) block->mDone(0, block);
                DVDStateReady();
            }
        } else {
            block = sBlock;
            sBlock = &sNoBlock;
            block->mStatus = kEnded;
            if (block->mDone) block->mDone(0, block);
            DVDStateReady();
        }
        return;
    }
    if (sCommand == kInquiry) {
        sBlock->mStatus = kFailed;
        DVDStoreError(kErrorFromPort);
        DVDLowStopMotor(DVDFailed);
        return;
    }
    if (IsReading(sCommand) && sBlock->mDoneLength == sBlock->mLength) {
        if (CheckCancel(0)) return;
        block = sBlock;
        sBlock = &sNoBlock;
        block->mStatus = kEnded;
        if (block->mDone) block->mDone(block->mDoneLength, block);
        DVDStateReady();
        return;
    }
    DVDStateGetError();
}

static inline s32 Give(s32 priority, DVDCommandBlock* block) {
    s32 enabled;
    s32 result;
    if (sInvalidates && IsReading(block->mCommand)) DCInvalidateRange(block->mTo, block->mLength);
    enabled = OSDisableInterrupts();
    block->mStatus = kWaiting;
    result = DVDQueuePush(priority, block);
    if (sBlock == NULL && !sPaused) DVDStateReady();
    OSRestoreInterrupts(enabled);
    return result;
}

s32 DVDReadAbsAsyncPrio(DVDCommandBlock* block, void* to, s32 size, u32 offset, DVDCommandCallback done, s32 priority) {
    s32 result;
    block->mCommand = kRead;
    block->mTo = to;
    block->mLength = size;
    block->mOffset = offset;
    block->mDoneLength = 0;
    block->mDone = done;
    result = Give(priority, block);
    return result;
}

s32 DVDLoaderReadAsync(DVDCommandBlock* block, void* to, s32 size, u32 offset, DVDCommandCallback done) {
    s32 result;
    block->mCommand = kLoaderRead;
    block->mTo = to;
    block->mLength = size;
    block->mOffset = offset;
    block->mDoneLength = 0;
    block->mDone = done;
    result = Give(2, block);
    return result;
}

s32 DVDReadDiskID(DVDCommandBlock* block, DVDDiskID* id, DVDCommandCallback done) {
    s32 result;
    block->mCommand = kReadDiscID;
    block->mTo = id;
    block->mLength = sizeof(DVDDiskID);
    block->mOffset = 0;
    block->mDoneLength = 0;
    block->mDone = done;
    result = Give(2, block);
    return result;
}

s32 DVDCancelStreamAsync(DVDCommandBlock* block, DVDCommandCallback done) {
    s32 result;
    block->mCommand = kCancelStream;
    block->mDone = done;
    result = Give(1, block);
    return result;
}

s32 DVDChangeDiskAsync(DVDCommandBlock* block, DVDDiskID* id, DVDCommandCallback done) {
    s32 result;
    if (id->mCompany[0] == '\0') {
        OSReport("DVDChangeDiskAsync(): You can't specify NULL to company name.  \n");
        OSPanic("dvd.c", 2874, "");
    }
    block->mCommand = kChangeDisc;
    block->mDisk = id;
    block->mDone = done;
    DCInvalidateRange(sBoot->mFileTable, sBoot->mFileTableMaxLength);
    result = Give(2, block);
    return result;
}

s32 DVDInquiryAsync(DVDCommandBlock* block, void* to, DVDCommandCallback done) {
    s32 result;
    block->mCommand = kInquiry;
    block->mTo = to;
    block->mLength = 0x20;
    block->mDoneLength = 0;
    block->mDone = done;
    result = Give(2, block);
    return result;
}

void DVDReset(void) {
    DVDLowReset();
    gDiRegs[0] = 0x2A;
    gDiRegs[1] = gDiRegs[1];
    sNeedsReset = 0;
    sResume = 0;
}

s32 DVDGetCommandBlockStatus(const DVDCommandBlock* block) {
    s32 enabled;
    s32 status;
    enabled = OSDisableInterrupts();
    if (block->mStatus == kCoverIsClosed) status = kRunning;
    else status = block->mStatus;
    OSRestoreInterrupts(enabled);
    return status;
}

s32 DVDGetDriveStatus(void) {
    s32 enabled;
    s32 status;
    enabled = OSDisableInterrupts();
    if (sFatal) status = kFailed;
    else if (sHasPaused) status = kPaused;
    else if (sBlock == NULL) status = kEnded;
    else if (sBlock == &sNoBlock) status = kEnded;
    else status = DVDGetCommandBlockStatus(sBlock);
    OSRestoreInterrupts(enabled);
    return status;
}

s32 DVDSetAutoInvalidation(s32 on) {
    s32 before = sInvalidates;
    sInvalidates = on;
    return before;
}

void DVDResume(void) {
    s32 enabled;
    enabled = OSDisableInterrupts();
    sPaused = 0;
    if (sHasPaused) {
        sHasPaused = 0;
        DVDStateReady();
    }
    OSRestoreInterrupts(enabled);
}

s32 DVDCancelAsync(DVDCommandBlock* block, DVDCommandCallback done) {
    s32 enabled;
    DVDCommandBlock* old;
    DVDLowCallback waits;
    enabled = OSDisableInterrupts();
    switch (block->mStatus) {
    case kFailed:
    case kEnded:
    case kCanceled:
        if (done) done(0, block);
        break;
    case kRunning:
        if (sCanceling) {
            OSRestoreInterrupts(enabled);
            return 0;
        }
        sCanceling = 1;
        sCancelDone = done;
        if (block->mCommand == kLoaderRead || block->mCommand == kRead) DVDLowBreak();
        break;
    case kWaiting:
        DVDQueueRemove(block);
        block->mStatus = kCanceled;
        if (block->mDone) block->mDone(kResultCanceled, block);
        if (done) done(0, block);
        break;
    case kCoverIsClosed:
        switch (block->mCommand) {
        case kLoaderRead:
        case kReadDiscID:
        case kSetAudioBuffer:
        case kLoaderChangeDisc:
            if (done) done(0, block);
            break;
        default:
            if (sCanceling) {
                OSRestoreInterrupts(enabled);
                return 0;
            }
            sCanceling = 1;
            sCancelDone = done;
            break;
        }
        break;
    case kNoDisc:
    case kCoverIsOpen:
    case kWrongDisc:
    case kStoppedMotor:
    case kRetrying:
        waits = DVDLowClearCallback();
        if (waits != DVDCoverClosed) {
            OSRestoreInterrupts(enabled);
            return 0;
        }
        if (block->mStatus == kNoDisc) sResume = 3;
        if (block->mStatus == kCoverIsOpen) sResume = 4;
        if (block->mStatus == kWrongDisc) sResume = 1;
        if (block->mStatus == kRetrying) sResume = 2;
        if (block->mStatus == kStoppedMotor) sResume = 7;
        old = sBlock;
        sBlock = &sNoBlock;
        block->mStatus = kCanceled;
        if (block->mDone) block->mDone(kResultCanceled, block);
        if (done) done(0, block);
        DVDStateReady();
        break;
    }
    OSRestoreInterrupts(enabled);
    return 1;
}

static void DVDCanceled(s32 result, DVDCommandBlock* block);

s32 DVDCancel(DVDCommandBlock* block) {
    s32 enabled;
    s32 status;
    u32 command;
    if (!DVDCancelAsync(block, DVDCanceled)) return -1;
    enabled = OSDisableInterrupts();
    while (1) {
        status = ((volatile DVDCommandBlock*)block)->mStatus;
        if (status == kEnded || status == kFailed || status == kCanceled) break;
        if (status == kCoverIsClosed) {
            command = ((volatile DVDCommandBlock*)block)->mCommand;
            if (command == kLoaderRead || command == kReadDiscID || command == kSetAudioBuffer || command == kLoaderChangeDisc)
                break;
        }
        OSSleepThread(&gDvdWaiting);
    }
    OSRestoreInterrupts(enabled);
    return 0;
}

static void DVDCanceled(s32 result, DVDCommandBlock* block) { OSWakeupThread(&gDvdWaiting); }

DVDDiskID* DVDGetCurrentDiskID() { return (DVDDiskID*)(0x80000000); }

s32 DVDCheckDisk(void) {
    s32 enabled;
    s32 result;
    s32 status;
    u32 cover;
    enabled = OSDisableInterrupts();
    if (sFatal) status = kFailed;
    else if (sHasPaused) status = kPaused;
    else if (sBlock == NULL) status = kEnded;
    else if (sBlock == &sNoBlock) status = kEnded;
    else status = sBlock->mStatus;
    switch (status) {
    case kRunning:
    case kIgnored:
    case kCanceled:
    case kWaiting:
        result = 1;
        break;
    case kFailed:
    case kRetrying:
    case kStoppedMotor:
    case kCoverIsClosed:
    case kNoDisc:
    case kCoverIsOpen:
    case kWrongDisc:
        result = 0;
        break;
    case kEnded:
    case kPaused:
        cover = gDiRegs[1];
        if ((cover >> 2 & 1) || (cover & 1)) result = 0;
        else if (sResume) result = 0;
        else result = 1;
        break;
    }
    OSRestoreInterrupts(enabled);
    return result;
}

static inline void Pause(void) {
    s32 enabled;
    enabled = OSDisableInterrupts();
    sPaused = 1;
    if (sBlock == NULL) sHasPaused = 1;
    OSRestoreInterrupts(enabled);
}

static inline void CancelAll(DVDCommandCallback done) {
    s32 enabled;
    DVDCommandBlock* block;
    enabled = OSDisableInterrupts();
    Pause();
    while ((block = DVDQueuePop()) != NULL) DVDCancelAsync(block, NULL);
    if (sBlock) DVDCancelAsync(sBlock, done);
    else if (done) done(0, NULL);
    DVDResume();
    OSRestoreInterrupts(enabled);
}

void DVDPrepareForReset(DVDCommandCallback done) {
    s32 enabled;
    enabled = OSDisableInterrupts();
    DVDQueueClear();
    if (sCanceling) {
        sCancelDone = done;
    } else {
        if (sBlock) sBlock->mDone = NULL;
        CancelAll(done);
    }
    OSRestoreInterrupts(enabled);
}

/* Whether an alarm is the disk drive's; for what clears all others before the console starts again (a guess). */
s32 DVDIsOwnAlarm(const OSAlarm* alarm) {
    if (alarm == &sResetAlarm) return 1;
    return DVDLowIsOwnAlarm(alarm);
}
