#include "Sdk/SI.h"

#include "Sdk/Hardware.h"
#include "Sdk/VI.h"

enum { kChannels = 4, kNoChannel = -1, kMaxBytes = 128 };
enum { kInterruptSI = 20 };

/* gSiRegs */
enum { kCommand = 0, kInputHigh = 1, kInputLow = 2, kPoll = 12, kControl = 13, kStatus = 14, kBuffer = 32 };
#define kSend 0x80000000                    /* kStatus: takes over the commands. kControl: clears the interrupt */
#define kDoneBits 0xC0000000                /* kControl: a transfer ended, and that makes an interrupt */
enum { kReadBits = 0x18000000, kReadInterrupt = 0x08000000, kTransferError = 0x20000000 };      /* kControl: they answered */
enum { kNoResponse = 0x8, kNew = 0x20, kOtherError = 0x4 };     /* a channel's bits of kStatus */

/* The type of what is plugged in: the answer to the command 0 in the upper 24 bits, below them one of these or an error */
enum { kTypeAsking = 0x80, kTypeUnknown = 0x40 };
enum {
    kTypeKind = 0x18000000, kTypeGameCube = 0x08000000,
    kTypeWireless = 0x80000000, kTypeReceived = 0x40000000, kTypeWaveBird = 0x02000000, kTypeNotStandard = 0x04000000,
    kTypeFixed = 0x100000, kTypeId = 0xCFFF00,      /* a wireless controller's number */
    kFixCommand = 0x4E000000
};

/* The transfer that runs */
typedef struct SIState {
    s32 mChannel;
    u32 mPoll;                      /* 0x04 */
    u32 mInputBytes;                /* 0x08 */
    u32* mInput;                    /* 0x0C */
    SICallback mDone;               /* 0x10 */
} SIState;
CHECK_SIZEOF(SIState, 0x14);

/* One that waits for its time or for the others */
typedef struct SIPacket {
    s32 mChannel;
    void* mOutput;                  /* 0x04 */
    u32 mOutputBytes;               /* 0x08 */
    void* mInput;                   /* 0x0C */
    u32 mInputBytes;                /* 0x10 */
    SICallback mDone;               /* 0x14 */
    s64 mTime;                      /* 0x18 */
} SIPacket;
CHECK_SIZEOF(SIPacket, 0x20);

typedef union SIControl {
    u32 mAll;
    struct {
        u32 mDone : 1;              /* an interrupt; writing 1 ends it */
        u32 mDoneInterrupt : 1;
        u32 mError : 1;
        u32 mRead : 1;
        u32 mReadInterrupt : 1;
        u32 : 4;
        u32 mOutputBytes : 7;       /* 0 stands for 128 */
        u32 : 1;
        u32 mInputBytes : 7;
        u32 : 5;
        u32 mChannel : 2;
        u32 mStart : 1;
    } mBits;
} SIControl;

#define kBusClock (*(volatile u32*)0x800000F8)
#define MS_TICKS(ms) ((ms) * (kBusClock / 4 / 1000))
#define US_TICKS(us) ((us) * (kBusClock / 4 / 125000) / 8)

static const char* sVersion = "<< Dolphin SDK - SI\trelease build: Apr 17 2003 12:33:19 (0x2301) >>";
static SIState sSI = {kNoChannel, 0, 0, NULL, NULL};
static u32 sTypes[kChannels] = {kNoResponse, kNoResponse, kNoResponse, kNoResponse};
static SIPacket sPackets[kChannels];
static OSAlarm sAlarms[kChannels];
static s64 sTypeTimes[kChannels];           /* when the type was asked for or known */
static s64 sTransferTimes[kChannels];       /* the end of the last transfer */
static SITypeCallback sTypeCallbacks[kChannels][4];
static SIPollingHandler sPollingHandlers[4];
static s32 sResponseIsNew[kChannels];
static u32 sResponses[kChannels][2];
static volatile u32 sResponseLines[kChannels];      /* the picture's line at which it came, from 1 */
static u32 sFixCommands[kChannels];
static u32 sAskAgain;                       /* the command 0, as SIInterrupt sends it, */
static u32 sAskType;                        /* and SIGetType */
u32 gSiFixChannels;                            /* bit 31 - n: the controller of channel n gets back the number it had before */

s32 SIBusy(void) { return sSI.mChannel != kNoChannel ? 1 : 0; }

s32 SIIsChannelBusy(s32 channel) { return sPackets[channel].mChannel != kNoChannel || sSI.mChannel == channel; }

static u32 CompleteTransfer(void) {
    u32 status = gSiRegs[kStatus];
    u32 i;
    u32 count;
    u8* input;
    u32 last;
    gSiRegs[kControl] = (gSiRegs[kControl] | kSend) & ~1;
    if (sSI.mChannel != kNoChannel) {
        sTransferTimes[sSI.mChannel] = OSGetSystemTime();
        input = (u8*)sSI.mInput;
        count = sSI.mInputBytes / 4;
        for (i = 0; i < count; i++) {
            *(u32*)input = gSiRegs[kBuffer + i];
            input += 4;
        }
        count = sSI.mInputBytes & 3;
        if (count != 0) {
            last = gSiRegs[kBuffer + i];
            for (i = 0; i < count; i++) *input++ = (u8)(last >> ((3 - i) * 8));
        }
        if (gSiRegs[kControl] & kTransferError) {
            status >>= 8 * (kChannels - 1 - sSI.mChannel);
            status &= 0xF;
            if ((status & kNoResponse) && !(sTypes[sSI.mChannel] & kTypeAsking)) sTypes[sSI.mChannel] = kNoResponse;
            if (status == 0) status = kOtherError;
        } else {
            sTypeTimes[sSI.mChannel] = OSGetSystemTime();
            status = 0;
        }
        sSI.mChannel = kNoChannel;
    }
    return status;
}

static s32 Start(s32 channel, void* output, u32 outputBytes, void* input, u32 inputBytes, SICallback done);
static void TypeKnown(s32 channel, u32 error, OSContext* context);
static s32 KeepResponse(s32 channel);

/* The first one whose time has come, counted from the channel after this one */
static inline void StartWaiting(s32 channel) {
    s32 i;
    SIPacket* packet;
    for (i = 0; i < kChannels; i++) {
        channel++;
        channel %= kChannels;
        packet = &sPackets[channel];
        if (packet->mChannel != kNoChannel && packet->mTime <= OSGetSystemTime()) {
            if (Start(packet->mChannel, packet->mOutput, packet->mOutputBytes, packet->mInput, packet->mInputBytes, packet->mDone)) {
                OSCancelAlarm(&sAlarms[channel]);
                packet->mChannel = kNoChannel;
            }
            break;
        }
    }
}

static void SIInterrupt(s16 interrupt, OSContext* context) {
    u32 control = gSiRegs[kControl];
    s32 channel;
    u32 status;
    SICallback done;
    s32 i;
    u32 line;
    u32 every;
    if ((control & kDoneBits) == kDoneBits) {
        channel = sSI.mChannel;
        status = CompleteTransfer();
        done = sSI.mDone;
        sSI.mDone = NULL;
        StartWaiting(channel);
        if (done != NULL) done(channel, status, context);

        status = gSiRegs[kStatus];
        status &= 0xF000000 >> (8 * channel);
        gSiRegs[kStatus] = status;
        if (sTypes[channel] == kTypeAsking && !SIIsChannelBusy(channel)) {
            SITransfer(channel, &sAskAgain, 1, &sTypes[channel], 3, TypeKnown, US_TICKS(65));
        }
    }
    if ((control & kReadBits) == kReadBits) {
        line = VIGetCurrentLine() + 1;
        every = (sSI.mPoll & 0x03FF0000) >> 16;
        for (i = 0; i < kChannels; i++) {
            if (KeepResponse(i)) sResponseLines[i] = line;
        }
        for (i = 0; i < kChannels; i++) {
            if (!(sSI.mPoll & 0x80000000 >> (24 + i))) continue;
            if (sResponseLines[i] == 0 || sResponseLines[i] + every / 2 < line) return;    /* not all of them yet */
        }
        for (i = 0; i < kChannels; i++) sResponseLines[i] = 0;
        for (i = 0; i < 4; i++) {
            if (sPollingHandlers[i] != NULL) sPollingHandlers[i](interrupt, context);
        }
    }
}

static s32 SetReadInterrupt(s32 on) {
    s32 enabled = OSDisableInterrupts();
    s32 before;
    u32 control = gSiRegs[kControl];
    s32 i;
    before = control & kReadInterrupt ? 1 : 0;
    if (on) {
        control |= kReadInterrupt;
        for (i = 0; i < kChannels; i++) sResponseLines[i] = 0;
    } else {
        control &= ~kReadInterrupt;
    }
    control &= ~(0x80000000 | 1);
    gSiRegs[kControl] = control;
    OSRestoreInterrupts(enabled);
    return before;
}

s32 SIRegisterPollingHandler(SIPollingHandler handler) {
    s32 enabled = OSDisableInterrupts();
    s32 i;
    for (i = 0; i < 4; i++) {
        if (sPollingHandlers[i] == handler) {
            OSRestoreInterrupts(enabled);
            return 1;
        }
    }
    for (i = 0; i < 4; i++) {
        if (sPollingHandlers[i] == NULL) {
            sPollingHandlers[i] = handler;
            SetReadInterrupt(1);
            OSRestoreInterrupts(enabled);
            return 1;
        }
    }
    OSRestoreInterrupts(enabled);
    return 0;
}

s32 SIUnregisterPollingHandler(SIPollingHandler handler) {
    s32 enabled = OSDisableInterrupts();
    s32 i;
    for (i = 0; i < 4; i++) {
        if (sPollingHandlers[i] == handler) {
            sPollingHandlers[i] = NULL;
            for (i = 0; i < 4; i++) {
                if (sPollingHandlers[i] != NULL) break;
            }
            if (i == 4) SetReadInterrupt(0);
            OSRestoreInterrupts(enabled);
            return 1;
        }
    }
    OSRestoreInterrupts(enabled);
    return 0;
}

void SIInit(void) {
    OSRegisterVersion(sVersion);
    sPackets[0].mChannel = sPackets[1].mChannel = sPackets[2].mChannel = sPackets[3].mChannel = kNoChannel;
    sSI.mPoll = 0;
    SISetSamplingRate(0);
    while (gSiRegs[kControl] & 1) {}
    gSiRegs[kControl] = kSend;
    OSSetInterruptHandler(kInterruptSI, SIInterrupt);
    OSUnmaskInterrupts(0x800);
    SIGetType(0);
    SIGetType(1);
    SIGetType(2);
    SIGetType(3);
}

static s32 Start(s32 channel, void* output, u32 outputBytes, void* input, u32 inputBytes, SICallback done) {
    s32 enabled = OSDisableInterrupts();
    u32 status;
    u32 count;
    u32 i;
    SIControl control;
    if (sSI.mChannel != kNoChannel) {
        OSRestoreInterrupts(enabled);
        return 0;
    }

    status = gSiRegs[kStatus];
    status &= 0xF000000 >> (8 * channel);
    gSiRegs[kStatus] = status;
    sSI.mChannel = channel;
    sSI.mDone = done;
    sSI.mInputBytes = inputBytes;
    sSI.mInput = input;

    count = (outputBytes + 3) / 4;
    for (i = 0; i < count; i++) gSiRegs[kBuffer + i] = ((u32*)output)[i];

    control.mAll = gSiRegs[kControl];
    control.mBits.mDone = 1;
    control.mBits.mDoneInterrupt = done != NULL ? 1 : 0;
    control.mBits.mOutputBytes = outputBytes == kMaxBytes ? 0 : outputBytes;
    control.mBits.mInputBytes = inputBytes == kMaxBytes ? 0 : inputBytes;
    control.mBits.mChannel = channel;
    control.mBits.mStart = 1;
    gSiRegs[kControl] = control.mAll;
    OSRestoreInterrupts(enabled);
    return 1;
}

u32 SIGetStatus(s32 channel) {
    s32 enabled = OSDisableInterrupts();
    u32 status = gSiRegs[kStatus];
    s32 shift;
    shift = 8 * (kChannels - 1 - channel);
    status >>= shift;
    if (status & kNoResponse) {
        if (!(sTypes[channel] & kTypeAsking)) sTypes[channel] = kNoResponse;
    }
    OSRestoreInterrupts(enabled);
    return status;
}

void SISetCommand(s32 channel, u32 command) { gSiRegs[3 * channel + kCommand] = command; }

void SITransferCommands(void) { gSiRegs[kStatus] = kSend; }

u32 SISetXY(u32 lines, u32 times) {
    u32 poll = lines << 16;
    s32 enabled;
    poll |= times << 8;
    enabled = OSDisableInterrupts();
    sSI.mPoll &= ~0x3FFFF00;
    sSI.mPoll |= poll;
    poll = sSI.mPoll;
    gSiRegs[kPoll] = poll;
    OSRestoreInterrupts(enabled);
    return poll;
}

u32 SIEnablePolling(u32 poll) {
    s32 enabled;
    u32 channels;
    if (poll == 0) return sSI.mPoll;
    enabled = OSDisableInterrupts();
    poll >>= 24;
    channels = poll >> 4 & 0xF;
    sSI.mPoll &= ~channels;
    poll &= channels | 0x3FFFFF0;
    poll &= ~0x3FFFF00;
    sSI.mPoll |= poll;
    poll = sSI.mPoll;
    gSiRegs[kStatus] = kSend;
    gSiRegs[kPoll] = poll;
    OSRestoreInterrupts(enabled);
    return poll;
}

u32 SIDisablePolling(u32 poll) {
    s32 enabled;
    if (poll == 0) return sSI.mPoll;
    enabled = OSDisableInterrupts();
    poll >>= 24;
    poll &= 0xF0;
    poll = sSI.mPoll & ~poll;
    gSiRegs[kPoll] = poll;
    sSI.mPoll = poll;
    OSRestoreInterrupts(enabled);
    return poll;
}

/* Copies what the channel answered, if that is new */
static s32 KeepResponse(s32 channel) {
    if (SIGetStatus(channel) & kNew) {
        sResponses[channel][0] = gSiRegs[3 * channel + kInputHigh];
        sResponses[channel][1] = gSiRegs[3 * channel + kInputLow];
        sResponseIsNew[channel] = 1;
        return 1;
    }
    return 0;
}

s32 SIGetResponse(s32 channel, u32* data) {
    s32 isNew;
    s32 enabled = OSDisableInterrupts();
    KeepResponse(channel);
    isNew = sResponseIsNew[channel];
    sResponseIsNew[channel] = 0;
    if (isNew) {
        data[0] = sResponses[channel][0];
        data[1] = sResponses[channel][1];
    }
    OSRestoreInterrupts(enabled);
    return isNew;
}

static void SIAlarm(OSAlarm* alarm, OSContext* context) {
    s32 channel = alarm - sAlarms;
    SIPacket* packet = &sPackets[channel];
    if (packet->mChannel != kNoChannel) {
        if (Start(packet->mChannel, packet->mOutput, packet->mOutputBytes, packet->mInput, packet->mInputBytes, packet->mDone)) {
            packet->mChannel = kNoChannel;
        }
    }
}

s32 SITransfer(s32 channel, void* output, u32 outputBytes, void* input, u32 inputBytes, SICallback done, s64 delay) {
    SIPacket* packet = &sPackets[channel];
    s32 enabled = OSDisableInterrupts();
    s64 now;
    s64 time;
    if (packet->mChannel != kNoChannel || sSI.mChannel == channel) {
        OSRestoreInterrupts(enabled);
        return 0;
    }
    now = OSGetSystemTime();
    if (delay == 0) {
        time = now;
    } else {
        time = sTransferTimes[channel] + delay;
    }
    if (now < time) {
        delay = time - now;
        OSSetAlarm(&sAlarms[channel], delay, SIAlarm);
    } else if (Start(channel, output, outputBytes, input, inputBytes, done)) {
        OSRestoreInterrupts(enabled);
        return 1;
    }
    packet->mChannel = channel;
    packet->mOutput = output;
    packet->mOutputBytes = outputBytes;
    packet->mInput = input;
    packet->mInputBytes = inputBytes;
    packet->mDone = done;
    packet->mTime = time;
    OSRestoreInterrupts(enabled);
    return 1;
}

static inline void CallTypeCallbacks(s32 channel) {
    u32 type = sTypes[channel];
    s32 i;
    SITypeCallback callback;
    for (i = 0; i < 4; i++) {
        callback = sTypeCallbacks[channel][i];
        if (callback != NULL) {
            sTypeCallbacks[channel][i] = NULL;
            callback(channel, type);
        }
    }
}

/* The answer to the command 0 came. A wireless controller is told its number, which the console keeps in its settings. */
static void TypeKnown(s32 channel, u32 error, OSContext* context) {
    u32 type;
    u32 bit;
    s32 fix;
    u32 id;
    sTypes[channel] &= ~kTypeAsking;
    sTypes[channel] |= error;
    sTypeTimes[channel] = OSGetSystemTime();
    type = sTypes[channel];
    bit = 0x80000000 >> channel;
    fix = gSiFixChannels & bit;
    gSiFixChannels &= ~bit;

    if ((error & 0xF) || (type & kTypeKind) != kTypeGameCube || !(type & kTypeWireless) || (type & kTypeNotStandard)) {
        OSSetWirelessId(channel, 0);
        CallTypeCallbacks(channel);
        return;
    }
    id = (u32)OSGetWirelessId(channel) << 8;
    if (fix && (id & kTypeFixed)) {
        sFixCommands[channel] = kFixCommand | (id & kTypeId) | kTypeFixed;
        sTypes[channel] = kTypeAsking;
        SITransfer(channel, &sFixCommands[channel], 3, &sTypes[channel], 3, TypeKnown, 0);
        return;
    }
    if (type & kTypeFixed) {
        if ((id & kTypeId) != (type & kTypeId)) {
            if (!(id & kTypeFixed)) {
                id = type & kTypeId;
                id |= kTypeFixed;
                OSSetWirelessId(channel, (u16)(id >> 8));
            }
            sFixCommands[channel] = kFixCommand | id;
            sTypes[channel] = kTypeAsking;
            SITransfer(channel, &sFixCommands[channel], 3, &sTypes[channel], 3, TypeKnown, 0);
            return;
        }
    } else if (type & kTypeReceived) {
        id = type & kTypeId;
        id |= kTypeFixed;
        OSSetWirelessId(channel, (u16)(id >> 8));
        sFixCommands[channel] = kFixCommand | id;
        sTypes[channel] = kTypeAsking;
        SITransfer(channel, &sFixCommands[channel], 3, &sTypes[channel], 3, TypeKnown, 0);
        return;
    } else {
        OSSetWirelessId(channel, 0);
    }
    CallTypeCallbacks(channel);
}

u32 SIGetType(s32 channel) {
    s32 enabled = OSDisableInterrupts();
    u32 type = sTypes[channel];
    s64 age = OSGetSystemTime() - sTypeTimes[channel];
    if (sSI.mPoll & 0x80 >> channel) {
        if (type != kNoResponse) {
            sTypeTimes[channel] = OSGetSystemTime();
            OSRestoreInterrupts(enabled);
            return type;
        }
        type = sTypes[channel] = kTypeAsking;
    } else if (age <= MS_TICKS(50) && type != kNoResponse) {
        OSRestoreInterrupts(enabled);
        return type;
    } else if (age <= MS_TICKS(75)) {
        sTypes[channel] = kTypeAsking;
    } else {
        type = sTypes[channel] = kTypeAsking;
    }
    sTypeTimes[channel] = OSGetSystemTime();
    SITransfer(channel, &sAskType, 1, &sTypes[channel], 3, TypeKnown, US_TICKS(65));
    OSRestoreInterrupts(enabled);
    return type;
}

u32 SIGetTypeAsync(s32 channel, SITypeCallback callback) {
    s32 enabled = OSDisableInterrupts();
    u32 type = SIGetType(channel);
    s32 i;
    if (sTypes[channel] & kTypeAsking) {
        for (i = 0; i < 4; i++) {
            if (sTypeCallbacks[channel][i] == callback) break;
            if (sTypeCallbacks[channel][i] == NULL) {
                sTypeCallbacks[channel][i] = callback;
                break;
            }
        }
    } else {
        callback(channel, type);
    }
    OSRestoreInterrupts(enabled);
    return type;
}

u32 SIDecodeType(u32 type) {
    u32 error = type & 0xFF;
    type &= ~0xFF;
    if (error & kNoResponse) return kNoResponse;
    if (error & 0x47) return kTypeUnknown;
    if (error) return kTypeAsking;

    if ((type & kTypeKind) == 0) {          /* not made for this console */
        switch ((s32)(type & 0xFFFF0000)) {
        case 0x00040000:
        case 0x00010000:
        case 0x00020000:
        case 0x02000000:
        case 0x05000000:
            return type & 0xFFFF0000;
        }
        return kTypeUnknown;
    }
    if ((type & kTypeKind) != kTypeGameCube) return kTypeUnknown;
    switch ((s32)(type & 0xFFFF0000)) {
    case 0x09000000:
    case 0x08000000:
        return type & 0xFFFF0000;
    }
    if ((type & 0xFFE00000) == 0x08200000) return 0x08200000;
    if ((type & kTypeWireless) && !(type & kTypeNotStandard)) {
        if ((type & 0x8B100000) == 0x8B100000) return 0x8B100000;
        if (!(type & kTypeWaveBird)) return 0x88000000;
    }
    if ((type & 0x09000000) == 0x09000000) return 0x09000000;
    return kTypeUnknown;
}

u32 SIProbe(s32 channel) { return SIDecodeType(SIGetType(channel)); }
