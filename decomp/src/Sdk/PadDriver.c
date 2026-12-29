#include "Runtime/String.h"
#include "Sdk/OS.h"
#include "Sdk/PAD.h"
#include "Sdk/SI.h"

enum { kPads = 4, kNoChannel = 32 };
enum { kErrors = 0xF };             /* of a transfer's status */
enum { kFine = 0, kNoController = -1, kNotReady = -2, kTransfer = -3 };     /* PADStatus::err */

/* What answers on a channel (SIGetType). */
#define kTypeWireless 0x80000000
#define kTypeReceived 0x40000000    /* the receiver has heard of its controller */
#define kTypeNoMotor 0x20000000
#define kTypeMask 0x18000000
#define kTypeConsole 0x08000000     /* one for this console */
#define kTypeNoController 0x04000000
#define kTypeStandard 0x01000000
#define kTypeFixed 0x00100000       /* the receiver is bound to one controller */
#define kTypeOther 0x00080000
#define kTypeLite 0x00040000

enum { kAnalogModes = 0x700 };
enum { kCommandPoll = 0x400000, kCommandProbe = 0x4D000000 };

/* Notes of the console in low memory. */
enum { kNoMotors = 0x20, kNoRecalibration = 0x40 };
#ifdef __MWERKS__
u16 gPadFixMode : 0x800030E0;       /* 14 bits that tell this console from its neighbors */
u8 gPadNotes : 0x800030E3;
#else
#define gPadFixMode (*(u16*)0x800030E0)
#define gPadNotes (*(u8*)0x800030E3)
static inline s32 __cntlzw(u32 bits) { return bits != 0 ? __builtin_clz(bits) : 32; }
#endif


#define PAD_BIT(channel) (0x80000000U >> (channel))

typedef void (*PadMakeStatus)(s32 channel, PADStatus* status, u32* data);

static void PadTypeCallback(s32 channel, u32 type);
static void PadMakeStatus0(s32 channel, PADStatus* status, u32* data);
static void PadMakeStatus1(s32 channel, PADStatus* status, u32* data);
static void PadMakeStatus2(s32 channel, PADStatus* status, u32* data);
static s32 PadOnReset(s32 last);

static const char* sVersion = "<< Dolphin SDK - PAD\trelease build: Aug  6 2003 04:30:02 (0x2301) >>";
static s32 sInitialized;
static u32 sEnabledBits;
static u32 sResettingBits;
static u32 sRecalibrateBits;
static u32 sWaitingBits;            /* receivers without a controller so far */
static u32 sCheckingBits;           /* and those that were asked again */
static u32 sPendingBits;            /* could not be asked: once more with the next PADRead */
static u32 sNoOriginBits;           /* say that their resting position doesn't count; nobody reads it */
static s32 sResettingChannel = kNoChannel;
static u32 sStickPatchBits = 0xF0000000;
static u32 sAnalogMode = 0x300;
static u32 sSpec = 5;
static PadMakeStatus sMakeStatus = PadMakeStatus2;
static u32 sReadOriginCommand = 0x41000000;
static u32 sCalibrateCommand = 0x42000000;
static PADSamplingCallback sSamplingCallback;
static s32 sRecalibrated;
u32 gPadForcedSpec;

static u32 sTypes[kPads];
static PADStatus sOrigins[kPads];
static u32 sProbeCommands[kPads];

static OSResetFunction sResetFunction = {PadOnReset, 127, NULL, NULL};

static inline void ResetNext(void) {
    u32 bit;
    sResettingChannel = __cntlzw(sResettingBits);
    if (sResettingChannel != kNoChannel) {
        bit = PAD_BIT(sResettingChannel);
        sResettingBits &= ~bit;
        memset(&sOrigins[sResettingChannel], 0, sizeof(PADStatus));
        SIGetTypeAsync(sResettingChannel, PadTypeCallback);
    }
}

static inline void EnablePad(s32 channel) {
    u32 bit = PAD_BIT(channel);
    u32 data[2];
    sEnabledBits |= bit;
    SIGetResponse(channel, data);
    SISetCommand(channel, sAnalogMode | kCommandPoll);
    SIEnablePolling(sEnabledBits);
}

static inline void DisablePad(s32 channel) {
    s32 enabled;
    u32 bit = PAD_BIT(channel);
    enabled = OSDisableInterrupts();
    SIDisablePolling(bit);
    sEnabledBits &= ~bit;
    sWaitingBits &= ~bit;
    sCheckingBits &= ~bit;
    sPendingBits &= ~bit;
    sNoOriginBits &= ~bit;
    OSSetWirelessId(channel, 0);
    OSRestoreInterrupts(enabled);
}

static void PadUpdateOrigin(s32 channel) {
    PADStatus* origin;
    u32 bit = PAD_BIT(channel);
    origin = &sOrigins[channel];
    switch (sAnalogMode & kAnalogModes) {
    case 0x000:
    case 0x500:
    case 0x600:
    case 0x700:
        origin->triggerL &= ~15;
        origin->triggerR &= ~15;
        origin->analogA &= ~15;
        origin->analogB &= ~15;
        break;
    case 0x100:
        origin->substickX &= ~15;
        origin->substickY &= ~15;
        origin->analogA &= ~15;
        origin->analogB &= ~15;
        break;
    case 0x200:
        origin->substickX &= ~15;
        origin->substickY &= ~15;
        origin->triggerL &= ~15;
        origin->triggerR &= ~15;
        break;
    case 0x300:
        break;
    case 0x400:
        break;
    }
    origin->stickX -= 128;
    origin->stickY -= 128;
    origin->substickX -= 128;
    origin->substickY -= 128;
    if (sStickPatchBits & bit) {
        if (origin->stickX > 64 && (SIGetType(channel) & 0xFFFF0000) == kSiStandard) origin->stickX = 0;
    }
}

static void PadOriginCallback(s32 channel, u32 status, OSContext* context) {
    if (!(status & kErrors)) {
        PadUpdateOrigin(sResettingChannel);
        EnablePad(sResettingChannel);
    }
    ResetNext();
}

static void PadOriginUpdateCallback(s32 channel, u32 status, OSContext* context) {
    if (!(sEnabledBits & PAD_BIT(channel))) return;
    if (!(status & kErrors)) PadUpdateOrigin(channel);
    if (status & 8) DisablePad(channel);
}

static void PadProbeCallback(s32 channel, u32 status, OSContext* context) {
    if (!(status & kErrors)) {
        EnablePad(sResettingChannel);
        sWaitingBits |= PAD_BIT(sResettingChannel);
    }
    ResetNext();
}

static void PadTypeCallback(s32 unused, u32 type) {
    u32 bit;
    u32 recalibrate;
    s32 sent = 1;
    bit = PAD_BIT(sResettingChannel);
    recalibrate = sRecalibrateBits & bit;
    sRecalibrateBits &= ~bit;
    if (type & kErrors) {
        ResetNext();
        return;
    }
    type &= ~0xFF;
    sTypes[sResettingChannel] = type;
    if ((type & kTypeMask) != kTypeConsole || !(type & kTypeStandard)) {
        ResetNext();
        return;
    }
    if (sSpec < 2) {
        EnablePad(sResettingChannel);
        ResetNext();
        return;
    }
    if (!(type & kTypeWireless) || (type & kTypeNoController)) {
        if (recalibrate) {
            sent = SITransfer(sResettingChannel, &sCalibrateCommand, 3, &sOrigins[sResettingChannel], 10, PadOriginCallback, 0);
        } else {
            sent = SITransfer(sResettingChannel, &sReadOriginCommand, 1, &sOrigins[sResettingChannel], 10, PadOriginCallback, 0);
        }
    } else if ((type & kTypeFixed) && !(type & kTypeOther) && !(type & kTypeLite)) {
        if (type & kTypeReceived) {
            sent = SITransfer(sResettingChannel, &sReadOriginCommand, 1, &sOrigins[sResettingChannel], 10, PadOriginCallback, 0);
        } else {
            sent = SITransfer(sResettingChannel, &sProbeCommands[sResettingChannel], 3, &sOrigins[sResettingChannel], 8, PadProbeCallback, 0);
        }
    }
    if (!sent) {
        sPendingBits |= bit;
        ResetNext();
    }
}

static void PadReceiveCheckCallback(s32 channel, u32 type) {
    u32 kind;
    u32 bit = PAD_BIT(channel);
    if (!(sEnabledBits & bit)) return;
    sWaitingBits &= ~bit;
    sCheckingBits &= ~bit;
    kind = type & ~0xFF;
    if (!(type & kErrors) && (kind & kTypeWireless) && (kind & kTypeFixed) && (kind & kTypeReceived) && !(kind & kTypeNoController) &&
        !(kind & kTypeOther) && !(kind & kTypeLite)) {
        SITransfer(channel, &sReadOriginCommand, 1, &sOrigins[channel], 10, PadOriginUpdateCallback, 0);
    } else {
        DisablePad(channel);
    }
}

s32 PADReset(u32 mask) {
    s32 enabled;
    u32 disable;
    u32 keep;
    enabled = OSDisableInterrupts();
    mask |= sPendingBits;
    sPendingBits = 0;
    mask &= ~(sWaitingBits | sCheckingBits);
    sResettingBits |= mask;
    disable = sResettingBits & sEnabledBits;
    keep = ~mask;
    sEnabledBits &= keep;
    sNoOriginBits &= keep;
    if (sSpec == 4) sRecalibrateBits |= mask;
    SIDisablePolling(disable);
    if (sResettingChannel == kNoChannel) ResetNext();
    OSRestoreInterrupts(enabled);
    return 1;
}

s32 PADRecalibrate(u32 mask) {
    s32 enabled;
    u32 disable;
    u32 keep;
    enabled = OSDisableInterrupts();
    mask |= sPendingBits;
    sPendingBits = 0;
    mask &= ~(sWaitingBits | sCheckingBits);
    sResettingBits |= mask;
    disable = sResettingBits & sEnabledBits;
    keep = ~mask;
    sEnabledBits &= keep;
    sNoOriginBits &= keep;
    if (!(gPadNotes & kNoRecalibration)) sRecalibrateBits |= mask;
    SIDisablePolling(disable);
    if (sResettingChannel == kNoChannel) ResetNext();
    OSRestoreInterrupts(enabled);
    return 1;
}

s32 PADInit(void) {
    s32 i;
    s64 time;
    if (sInitialized) return 1;
    OSRegisterVersion(sVersion);
    if (gPadForcedSpec != 0) PADSetSpec(gPadForcedSpec);
    sInitialized = 1;
    if (gSiFixChannels != 0) {
        time = OSGetTime();
        gPadFixMode = (u16)(((time & 0xFFFF) + (time >> 16 & 0xFFFF) + (time >> 32 & 0xFFFF) + (time >> 48 & 0xFFFF)) & 0x3FFF);
        sRecalibrateBits = 0xF0000000;
    }
    for (i = 0; i < kPads; i++) sProbeCommands[i] = kCommandProbe | i << 22 | (gPadFixMode & 0x3FFF) << 8;
    SIRefreshSamplingRate();
    OSRegisterResetFunction(&sResetFunction);
    return PADReset(0xF0000000);
}

u32 PADRead(PADStatus* status) {
    s32 enabled;
    s32 i;
    u32 bit;
    u32 motors;
    u32 data[2];
    u32 on;
    enabled = OSDisableInterrupts();
    motors = 0;
    for (i = 0; i < kPads; i++, status++) {
        bit = PAD_BIT(i);
        if (sPendingBits & bit) {
            PADReset(0);
            status->err = kNotReady;
            memset(status, 0, 10);
            continue;
        }
        if ((sResettingBits & bit) || sResettingChannel == i) {
            status->err = kNotReady;
            memset(status, 0, 10);
            continue;
        }
        on = sEnabledBits & bit;
        if (!on) {
            status->err = kNoController;
            memset(status, 0, 10);
            continue;
        }
        if (SIIsChannelBusy(i)) {
            status->err = kTransfer;
            memset(status, 0, 10);
            continue;
        }
        if (SIGetStatus(i) & 8) {
            SIGetResponse(i, data);
            if (sWaitingBits & bit) {
                status->err = kFine;
                memset(status, 0, 10);
                if (!(sCheckingBits & bit)) {
                    sCheckingBits |= bit;
                    SIGetTypeAsync(i, PadReceiveCheckCallback);
                }
                continue;
            }
            DisablePad(i);
            status->err = kNoController;
            memset(status, 0, 10);
            continue;
        }
        if (!(SIGetType(i) & kTypeNoMotor)) motors |= bit;
        if (!SIGetResponse(i, data)) {
            status->err = kTransfer;
            memset(status, 0, 10);
            continue;
        }
        if (data[0] & 0x80000000) {
            status->err = kTransfer;
            memset(status, 0, 10);
            continue;
        }
        sMakeStatus(i, status, data);
        if (status->button & 0x2000) {              /* its resting position is a new one */
            status->err = kTransfer;
            memset(status, 0, 10);
            SITransfer(i, &sReadOriginCommand, 1, &sOrigins[i], 10, PadOriginUpdateCallback, 0);
        } else {
            status->err = kFine;
            status->button &= ~0x80;
        }
    }
    OSRestoreInterrupts(enabled);
    return motors;
}

void PADControlMotor(s32 port, u32 command) {
    s32 enabled;
    u32 bit;
    enabled = OSDisableInterrupts();
    bit = PAD_BIT(port);
    if ((sEnabledBits & bit) && !(SIGetType(port) & kTypeNoMotor)) {
        if (sSpec < 2 && command == 2) command = 0;
        if (gPadNotes & kNoMotors) command = 0;
        SISetCommand(port, kCommandPoll | sAnalogMode | (command & 3));
        SITransferCommands();
    }
    OSRestoreInterrupts(enabled);
}

void PADSetSpec(u32 spec) {
    gPadForcedSpec = 0;
    switch ((s32)spec) {
    case 0:
        sMakeStatus = PadMakeStatus0;
        break;
    case 1:
        sMakeStatus = PadMakeStatus1;
        break;
    case 2:
    case 3:
    case 4:
    case 5:
        sMakeStatus = PadMakeStatus2;
        break;
    }
    sSpec = spec;
}

static void PadMakeStatus0(s32 channel, PADStatus* status, u32* data) {
    status->button = 0;
    status->button |= (data[0] >> 16) & 0x0008 ? 0x0100 : 0;
    status->button |= (data[0] >> 16) & 0x0020 ? 0x0200 : 0;
    status->button |= (data[0] >> 16) & 0x0100 ? 0x0400 : 0;
    status->button |= (data[0] >> 16) & 0x0001 ? 0x0800 : 0;
    status->button |= (data[0] >> 16) & 0x0010 ? 0x1000 : 0;
    status->stickX = (s8)(data[1] >> 16);
    status->stickY = (s8)(data[1] >> 24);
    status->substickX = (s8)(data[1]);
    status->substickY = (s8)(data[1] >> 8);
    status->triggerL = (u8)(data[0] >> 8);
    status->triggerR = (u8)(data[0]);
    status->analogA = 0;
    status->analogB = 0;
    if (status->triggerL >= 170) status->button |= 0x40;
    if (status->triggerR >= 170) status->button |= 0x20;
    status->stickX -= 128;
    status->stickY -= 128;
    status->substickX -= 128;
    status->substickY -= 128;
}

static void PadMakeStatus1(s32 channel, PADStatus* status, u32* data) {
    status->button = 0;
    status->button |= (data[0] >> 16) & 0x0080 ? 0x0100 : 0;
    status->button |= (data[0] >> 16) & 0x0100 ? 0x0200 : 0;
    status->button |= (data[0] >> 16) & 0x0020 ? 0x0400 : 0;
    status->button |= (data[0] >> 16) & 0x0010 ? 0x0800 : 0;
    status->button |= (data[0] >> 16) & 0x0200 ? 0x1000 : 0;
    status->stickX = (s8)(data[1] >> 16);
    status->stickY = (s8)(data[1] >> 24);
    status->substickX = (s8)(data[1]);
    status->substickY = (s8)(data[1] >> 8);
    status->triggerL = (u8)(data[0] >> 8);
    status->triggerR = (u8)(data[0]);
    status->analogA = 0;
    status->analogB = 0;
    if (status->triggerL >= 170) status->button |= 0x40;
    if (status->triggerR >= 170) status->button |= 0x20;
    status->stickX -= 128;
    status->stickY -= 128;
    status->substickX -= 128;
    status->substickY -= 128;
}

/* Without its resting position, and without running over. */
static inline s8 FromOriginS8(s8 value, s8 origin) {
    if (origin > 0) {
        s8 least = (s8)(origin - 128);
        if (value < least) value = least;
    } else if (origin < 0) {
        s8 most = (s8)(origin + 127);
        if (most < value) value = most;
    }
    return value -= origin;
}

static inline u8 FromOriginU8(u8 value, u8 origin) {
    if (value < origin) value = origin;
    return value -= origin;
}

static void PadMakeStatus2(s32 channel, PADStatus* status, u32* data) {
    PADStatus* origin;
    status->button = (u16)(data[0] >> 16) & 0x3FFF;
    status->stickX = (s8)(data[0] >> 8);
    status->stickY = (s8)(data[0]);
    switch (sAnalogMode & kAnalogModes) {
    case 0x000:
    case 0x500:
    case 0x600:
    case 0x700:
        status->substickX = (s8)(data[1] >> 24);
        status->substickY = (s8)(data[1] >> 16);
        status->triggerL = (u8)((data[1] >> 12 & 15) << 4);
        status->triggerR = (u8)((data[1] >> 8 & 15) << 4);
        status->analogA = (u8)((data[1] >> 4 & 15) << 4);
        status->analogB = (u8)((data[1] & 15) << 4);
        break;
    case 0x100:
        status->substickX = (s8)((data[1] >> 28 & 15) << 4);
        status->substickY = (s8)((data[1] >> 24 & 15) << 4);
        status->triggerL = (u8)(data[1] >> 16);
        status->triggerR = (u8)(data[1] >> 8);
        status->analogA = (u8)((data[1] >> 4 & 15) << 4);
        status->analogB = (u8)((data[1] & 15) << 4);
        break;
    case 0x200:
        status->substickX = (s8)((data[1] >> 28 & 15) << 4);
        status->substickY = (s8)((data[1] >> 24 & 15) << 4);
        status->triggerL = (u8)((data[1] >> 20 & 15) << 4);
        status->triggerR = (u8)((data[1] >> 16 & 15) << 4);
        status->analogA = (u8)(data[1] >> 8);
        status->analogB = (u8)(data[1]);
        break;
    case 0x300:
        status->substickX = (s8)(data[1] >> 24);
        status->substickY = (s8)(data[1] >> 16);
        status->triggerL = (u8)(data[1] >> 8);
        status->triggerR = (u8)(data[1]);
        status->analogA = 0;
        status->analogB = 0;
        break;
    case 0x400:
        status->substickX = (s8)(data[1] >> 24);
        status->substickY = (s8)(data[1] >> 16);
        status->triggerL = 0;
        status->triggerR = 0;
        status->analogA = (u8)(data[1] >> 8);
        status->analogB = (u8)(data[1]);
        break;
    }
    status->stickX -= 128;
    status->stickY -= 128;
    status->substickX -= 128;
    status->substickY -= 128;

    if ((sTypes[channel] & 0xFFFF0000) == kSiStandard && ((status->button & 0x80) ^ 0x80)) {
        sNoOriginBits |= PAD_BIT(channel);
        status->stickX = 0;
        status->stickY = 0;
        status->substickX = 0;
        status->substickY = 0;
        return;
    }
    sNoOriginBits &= ~PAD_BIT(channel);
    origin = &sOrigins[channel];
    status->stickX = FromOriginS8(status->stickX, origin->stickX);
    status->stickY = FromOriginS8(status->stickY, origin->stickY);
    status->substickX = FromOriginS8(status->substickX, origin->substickX);
    status->substickY = FromOriginS8(status->substickY, origin->substickY);
    status->triggerL = FromOriginU8(status->triggerL, origin->triggerL);
    status->triggerR = FromOriginU8(status->triggerR, origin->triggerR);
}

static inline int IsIdle(void) { return sResettingBits == 0 && sResettingChannel == kNoChannel && !SIBusy(); }

static s32 PadOnReset(s32 last) {
    int idle;
    if (sSamplingCallback != NULL) PADSetSamplingCallback(NULL);
    if (!last) {
        idle = IsIdle();
        if (!sRecalibrated && idle) {
            sRecalibrated = PADRecalibrate(0xF0000000);
            return 0;
        }
        return idle;
    }
    sRecalibrated = 0;
    return 1;
}

static void PadSampled(s16 interrupt, OSContext* context) {
    OSContext own;
    if (sSamplingCallback != NULL) {
        OSClearContext(&own);
        OSSetCurrentContext(&own);
        sSamplingCallback();
        OSClearContext(&own);
        OSSetCurrentContext(context);
    }
}

PADSamplingCallback PADSetSamplingCallback(PADSamplingCallback callback) {
    PADSamplingCallback old = sSamplingCallback;
    sSamplingCallback = callback;
    if (callback != NULL) SIRegisterPollingHandler(PadSampled);
    else SIUnregisterPollingHandler(PadSampled);
    return old;
}

s32 PADDisableRecalibration(s32 disable) {
    s32 enabled;
    int was;                        /* truth values are int */
    enabled = OSDisableInterrupts();
    was = gPadNotes & kNoRecalibration ? 1 : 0;
    gPadNotes &= ~kNoRecalibration;
    if (disable) gPadNotes |= kNoRecalibration;
    OSRestoreInterrupts(enabled);
    return was;
}
