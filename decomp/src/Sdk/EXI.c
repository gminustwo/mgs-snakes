#include "Sdk/EXI.h"

#include "Runtime/String.h"
#include "Sdk/Hardware.h"
#include "Sdk/UART.h"

enum { kNumChannels = 3, kRegisters = 5, kMostWaiting = 3 };

/* One channel's registers */
enum { kStatus, kDmaAddress, kDmaSize, kControl, kImmediate };
#define REG(channel, name) gExiRegs[(channel) * kRegisters + (name)]

enum {                                      /* kStatus */
    kDeviceMask = 0x1, kDeviceInterrupt = 0x2, kTransferMask = 0x4, kTransferInterrupt = 0x8,
    kFrequency = 0x70, kSelected = 0x380,
    kCardMask = 0x400, kCardInterrupt = 0x800, kCardThere = 0x1000,
    kMasks = kDeviceMask | kTransferMask | kCardMask,
    kKeepStatus = kMasks | kFrequency | kSelected       /* all but the interrupts, which writing 1 ends */
};

typedef struct EXIWaiting {
    u32 mDevice;
    EXICallback mCallback;
} EXIWaiting;

typedef struct EXIChannel {
    EXICallback mDeviceCallback;            /* 0x00 */
    EXICallback mTransferCallback;          /* 0x04 */
    EXICallback mCardCallback;              /* 0x08  when the card is pulled out */
    volatile u32 mState;                    /* 0x0C */
    s32 mReadSize;                          /* 0x10  of a short transfer that reads */
    u8* mReadData;                          /* 0x14 */
    u32 mDevice;                            /* 0x18  the one it is locked for */
    u32 mId;                                /* 0x1C  what the card said it is */
    s32 mIdTime;                            /* 0x20  gCardTimes of that card, 0: not asked yet */
    s32 mNumWaiting;                        /* 0x24 */
    EXIWaiting mWaiting[kMostWaiting];      /* 0x28  for the lock */
} EXIChannel;
CHECK_SIZEOF(EXIChannel, 0x40);

static const char* sVersion = "<< Dolphin SDK - EXI\trelease build: Apr 17 2003 12:33:17 (0x2301) >>";
static EXIChannel sExi[kNumChannels];
static u32 sSerialPort1Id;                  /* what the device on the first serial port said */

/* Kept in low memory: since when a card is in the slot, in tenths of a second, and what a development console said of itself. */
#ifdef __MWERKS__
s32 gCardTimes[2] : 0x800030C0;
#else
#define gCardTimes ((s32*)0x800030C0)
#endif
#define kDeviceCode (*(u16*)0x800030E6)

/* Interrupts 9 to 16: device, transfer and card of the channels */
#define DEVICE_BIT(channel) (0x400000u >> (channel) * 3)
#define TRANSFER_BIT(channel) (0x200000u >> (channel) * 3)
#define CARD_BIT(channel) (0x100000u >> (channel) * 3)
#define ALL_BITS(channel) (0x700000u >> (channel) * 3)
#define CARD_BITS(channel) (0x500000u >> (channel) * 3)
enum { kDebuggerInterrupt = 25, kDebuggerBit = 0x40 };

u32 EXIClearInterrupts(s32 channel, s32 device, s32 transfer, s32 card);

static void UpdateInterruptMask(s32 channel, EXIChannel* exi) {
    EXIChannel* third = &sExi[2];
    switch (channel) {
    case 0:                                 /* the third channel's device reports here */
        if ((exi->mDeviceCallback == NULL && third->mDeviceCallback == NULL) || (exi->mState & kExiLocked)) {
            OSMaskInterrupts(0x410000);
        } else {
            OSUnmaskInterrupts(0x410000);
        }
        break;
    case 1:
        if (exi->mDeviceCallback == NULL || (exi->mState & kExiLocked)) {
            OSMaskInterrupts(0x80000);
        } else {
            OSUnmaskInterrupts(0x80000);
        }
        break;
    case 2:
        if (OSGetInterruptHandler(kDebuggerInterrupt) == NULL || (exi->mState & kExiLocked)) {
            OSMaskInterrupts(kDebuggerBit);
        } else {
            OSUnmaskInterrupts(kDebuggerBit);
        }
        break;
    }
}

static inline void Finish(s32 channel) {
    EXIChannel* exi = &sExi[channel];
    u8* data;
    u32 word;
    s32 i;
    s32 size;
    if (exi->mState & kExiBusy) {
        if ((exi->mState & kExiImmediate) && (size = exi->mReadSize) != 0) {
            data = exi->mReadData;
            word = REG(channel, kImmediate);
            for (i = 0; i < size; i++) *data++ = (u8)(word >> (3 - i) * 8);
        }
        exi->mState &= ~kExiBusy;
    }
}

s32 EXIImm(s32 channel, void* data, s32 size, u32 type, EXICallback done) {
    EXIChannel* exi = &sExi[channel];
    s32 enabled = OSDisableInterrupts();
    if ((exi->mState & kExiBusy) || !(exi->mState & kExiSelected)) {
        OSRestoreInterrupts(enabled);
        return 0;
    }
    exi->mTransferCallback = done;
    if (exi->mTransferCallback != NULL) {
        EXIClearInterrupts(channel, 0, 1, 0);
        OSUnmaskInterrupts(TRANSFER_BIT(channel));
    }
    exi->mState |= kExiImmediate;
    if (type != kExiRead) {
        u32 word = 0;
        long i;
        for (i = 0; i < size; i++) word |= ((u8*)data)[i] << (3 - i) * 8;
        REG(channel, kImmediate) = word;
    }
    exi->mReadData = data;
    exi->mReadSize = type != kExiWrite ? size : 0;
    REG(channel, kControl) = type << 2 | 1 | (size - 1) << 4;
    OSRestoreInterrupts(enabled);
    return 1;
}

s32 EXIImmEx(s32 channel, void* data, s32 size, u32 type) {
    s32 part;
    while (size != 0) {
        part = size < 4 ? size : 4;
        if (!EXIImm(channel, data, part, type, NULL)) return 0;
        if (!EXISync(channel)) return 0;
        data = (u8*)data + part;
        size -= part;
    }
    return 1;
}

s32 EXIDma(s32 channel, void* data, s32 size, u32 type, EXICallback done) {
    EXIChannel* exi = &sExi[channel];
    s32 enabled = OSDisableInterrupts();
    if ((exi->mState & kExiBusy) || !(exi->mState & kExiSelected)) {
        OSRestoreInterrupts(enabled);
        return 0;
    }
    exi->mTransferCallback = done;
    if (exi->mTransferCallback != NULL) {
        EXIClearInterrupts(channel, 0, 1, 0);
        OSUnmaskInterrupts(TRANSFER_BIT(channel));
    }
    exi->mState |= kExiDma;
    REG(channel, kDmaAddress) = (u32)data & 0x03FFFFE0;
    REG(channel, kDmaSize) = size;
    REG(channel, kControl) = type << 2 | 3;
    OSRestoreInterrupts(enabled);
    return 1;
}

s32 EXISync(s32 channel) {
    EXIChannel* exi = &sExi[channel];
    s32 ok = 0;
    s32 enabled;
    while (exi->mState & kExiSelected) {
        if (!(REG(channel, kControl) & 1)) {
            enabled = OSDisableInterrupts();
            if (exi->mState & kExiSelected) {
                Finish(channel);
                /* These answers count only on a console with the right device code. */
                if (OSGetDIConfig() != 0xFF || (OSGetConsoleType() & 0xF0000000) == 0x20000000 || exi->mReadSize != 4
                    || (REG(channel, kStatus) & kFrequency)
                    || (REG(channel, kImmediate) != 0x01010000 && REG(channel, kImmediate) != 0x05070000
                        && REG(channel, kImmediate) != 0x04220001)
                    || kDeviceCode == 0x8200) {
                    ok = 1;
                }
            }
            OSRestoreInterrupts(enabled);
            break;
        }
    }
    return ok;
}

u32 EXIClearInterrupts(s32 channel, s32 device, s32 transfer, s32 card) {
    u32 status;
    u32 old;
    old = status = REG(channel, kStatus);
    status &= kKeepStatus;
    if (device) status |= kDeviceInterrupt;
    if (transfer) status |= kTransferInterrupt;
    if (card) status |= kCardInterrupt;
    REG(channel, kStatus) = status;
    return old;
}

EXICallback EXISetExiCallback(s32 channel, EXICallback callback) {
    EXIChannel* exi = &sExi[channel];
    EXICallback old;
    s32 enabled = OSDisableInterrupts();
    old = exi->mDeviceCallback;
    exi->mDeviceCallback = callback;
    if (channel != 2) {
        UpdateInterruptMask(channel, exi);
    } else {
        UpdateInterruptMask(0, &sExi[0]);
    }
    OSRestoreInterrupts(enabled);
    return old;
}

/* Whether a card is in the slot, and that for some time */
static s32 IsThere(s32 channel) {
    EXIChannel* exi = &sExi[channel];
    s32 enabled;
    s32 there;
    u32 status;
    s32 now;
    if (channel == 2) return 1;

    there = 1;
    enabled = OSDisableInterrupts();
    status = REG(channel, kStatus);
    if (!(exi->mState & kExiAttached)) {
        if (status & kCardInterrupt) {      /* pulled out in between */
            EXIClearInterrupts(channel, 0, 0, 1);
            gCardTimes[channel] = exi->mIdTime = 0;
        }
        if (status & kCardThere) {
            now = (s32)(OSGetTime() / (gBusClock / 4 / 1000) / 100) + 1;
            if (gCardTimes[channel] == 0) gCardTimes[channel] = now;
            if (now - gCardTimes[channel] < 3) there = 0;
        } else {
            gCardTimes[channel] = exi->mIdTime = 0;
            there = 0;
        }
    } else if (!(status & kCardThere) || (status & kCardInterrupt)) {
        gCardTimes[channel] = exi->mIdTime = 0;
        there = 0;
    }
    OSRestoreInterrupts(enabled);
    return there;
}

s32 EXIProbe(s32 channel) {
    EXIChannel* exi = &sExi[channel];
    s32 there;
    u32 id;
    there = IsThere(channel);
    if (there && exi->mIdTime == 0) there = EXIGetID(channel, 0, &id) ? 1 : 0;
    return there;
}

s32 EXIProbeEx(s32 channel) {
    if (EXIProbe(channel)) return 1;
    if (gCardTimes[channel] != 0) return 0;
    return -1;
}

static inline s32 Attach(s32 channel, EXICallback pulledOut) {
    EXIChannel* exi = &sExi[channel];
    s32 enabled = OSDisableInterrupts();
    if ((exi->mState & kExiAttached) || !IsThere(channel)) {
        OSRestoreInterrupts(enabled);
        return 0;
    }
    EXIClearInterrupts(channel, 1, 0, 0);
    exi->mCardCallback = pulledOut;
    OSUnmaskInterrupts(CARD_BIT(channel));
    exi->mState |= kExiAttached;
    OSRestoreInterrupts(enabled);
    return 1;
}

s32 EXIAttach(s32 channel, EXICallback pulledOut) {
    EXIChannel* exi = &sExi[channel];
    s32 enabled;
    s32 done;
    EXIProbe(channel);
    enabled = OSDisableInterrupts();
    if (exi->mIdTime == 0) {
        OSRestoreInterrupts(enabled);
        return 0;
    }
    done = Attach(channel, pulledOut);
    OSRestoreInterrupts(enabled);
    return done;
}

s32 EXIDetach(s32 channel) {
    EXIChannel* exi = &sExi[channel];
    s32 enabled = OSDisableInterrupts();
    if (!(exi->mState & kExiAttached)) {
        OSRestoreInterrupts(enabled);
        return 1;
    }
    if ((exi->mState & kExiLocked) && exi->mDevice == 0) {
        OSRestoreInterrupts(enabled);
        return 0;
    }
    exi->mState &= ~kExiAttached;
    OSMaskInterrupts(CARD_BITS(channel));
    OSRestoreInterrupts(enabled);
    return 1;
}

s32 EXISelect(s32 channel, u32 device, u32 frequency) {
    EXIChannel* exi = &sExi[channel];
    u32 status;
    s32 enabled = OSDisableInterrupts();
    if ((exi->mState & kExiSelected)
        || (channel != 2
            && ((device == 0 && !(exi->mState & kExiAttached) && !IsThere(channel)) || !(exi->mState & kExiLocked)
                || exi->mDevice != device))) {
        OSRestoreInterrupts(enabled);
        return 0;
    }
    exi->mState |= kExiSelected;
    status = REG(channel, kStatus);
    status &= kMasks;
    status |= (1 << device) << 7 | frequency << 4;
    REG(channel, kStatus) = status;
    if (exi->mState & kExiAttached) {
        switch (channel) {
        case 0: OSMaskInterrupts(CARD_BIT(0)); break;
        case 1: OSMaskInterrupts(CARD_BIT(1)); break;
        }
    }
    OSRestoreInterrupts(enabled);
    return 1;
}

s32 EXIDeselect(s32 channel) {
    EXIChannel* exi = &sExi[channel];
    u32 status;
    s32 enabled = OSDisableInterrupts();
    if (!(exi->mState & kExiSelected)) {
        OSRestoreInterrupts(enabled);
        return 0;
    }
    exi->mState &= ~kExiSelected;
    status = REG(channel, kStatus);
    REG(channel, kStatus) = status & kMasks;
    if (exi->mState & kExiAttached) {
        switch (channel) {
        case 0: OSUnmaskInterrupts(CARD_BIT(0)); break;
        case 1: OSUnmaskInterrupts(CARD_BIT(1)); break;
        }
    }
    OSRestoreInterrupts(enabled);
    if (channel != 2 && (status & 0x80)) {  /* the card: is it still there? */
        return IsThere(channel) ? 1 : 0;
    }
    return 1;
}

static void DeviceInterrupt(s16 interrupt, OSContext* context) {
    s32 channel = (interrupt - 9) / 3;
    EXIChannel* exi;
    EXICallback callback;
    OSContext own;
    EXIClearInterrupts(channel, 1, 0, 0);
    exi = &sExi[channel];
    callback = exi->mDeviceCallback;
    if (callback != NULL) {
        OSClearContext(&own);
        OSSetCurrentContext(&own);
        callback(channel, context);
        OSClearContext(&own);
        OSSetCurrentContext(context);
    }
}

static void TransferInterrupt(s16 interrupt, OSContext* context) {
    s32 channel = (interrupt - 10) / 3;
    EXIChannel* exi = &sExi[channel];
    EXICallback callback;
    OSContext own;
    OSMaskInterrupts(0x80000000u >> interrupt);
    EXIClearInterrupts(channel, 0, 1, 0);
    callback = exi->mTransferCallback;
    if (callback != NULL) {
        exi->mTransferCallback = NULL;
        Finish(channel);
        OSClearContext(&own);
        OSSetCurrentContext(&own);
        callback(channel, context);
        OSClearContext(&own);
        OSSetCurrentContext(context);
    }
}

static void CardInterrupt(s16 interrupt, OSContext* context) {
    s32 channel = (interrupt - 11) / 3;
    EXIChannel* exi;
    EXICallback callback;
    OSContext own;
    OSMaskInterrupts(CARD_BITS(channel));
    exi = &sExi[channel];
    callback = exi->mCardCallback;
    exi->mState &= ~kExiAttached;
    if (callback != NULL) {
        OSClearContext(&own);
        OSSetCurrentContext(&own);
        exi->mCardCallback = NULL;
        callback(channel, context);
        OSClearContext(&own);
        OSSetCurrentContext(context);
    }
}


void EXIInit(void) {
    u32 id;
    while ((REG(0, kControl) & 1) == 1 || (REG(1, kControl) & 1) == 1 || (REG(2, kControl) & 1) == 1) {}
    OSMaskInterrupts(0x7F8000);
    REG(0, kStatus) = 0;
    REG(1, kStatus) = 0;
    REG(2, kStatus) = 0;
    REG(0, kStatus) = 0x2000;               /* the boot program's encryption off */
    OSSetInterruptHandler(9, DeviceInterrupt);
    OSSetInterruptHandler(10, TransferInterrupt);
    OSSetInterruptHandler(11, CardInterrupt);
    OSSetInterruptHandler(12, DeviceInterrupt);
    OSSetInterruptHandler(13, TransferInterrupt);
    OSSetInterruptHandler(14, CardInterrupt);
    OSSetInterruptHandler(15, DeviceInterrupt);
    OSSetInterruptHandler(16, TransferInterrupt);
    EXIGetID(0, 2, &sSerialPort1Id);
    if (lbl_8027E028) {
        gCardTimes[0] = gCardTimes[1] = 0;
        sExi[0].mIdTime = sExi[1].mIdTime = 0;
        IsThere(0);
        IsThere(1);
    } else if (EXIGetID(0, 0, &id) && id == 0x07010000) {
        UARTFindAdapter(1, 0);
    } else if (EXIGetID(1, 0, &id) && id == 0x07010000) {
        UARTFindAdapter(0, 2);
    }
    OSRegisterVersion(sVersion);
}

s32 EXILock(s32 channel, u32 device, EXICallback free) {
    EXIChannel* exi = &sExi[channel];
    s32 i;
    s32 enabled = OSDisableInterrupts();
    if (exi->mState & kExiLocked) {
        if (free != NULL) {
            for (i = 0; i < exi->mNumWaiting; i++) {
                if (exi->mWaiting[i].mDevice == device) {
                    OSRestoreInterrupts(enabled);
                    return 0;
                }
            }
            exi->mWaiting[exi->mNumWaiting].mCallback = free;
            exi->mWaiting[exi->mNumWaiting].mDevice = device;
            exi->mNumWaiting++;
        }
        OSRestoreInterrupts(enabled);
        return 0;
    }
    exi->mState |= kExiLocked;
    exi->mDevice = device;
    UpdateInterruptMask(channel, exi);
    OSRestoreInterrupts(enabled);
    return 1;
}

s32 EXIUnlock(s32 channel) {
    EXIChannel* exi = &sExi[channel];
    s32 enabled = OSDisableInterrupts();
    EXICallback callback;
    if (!(exi->mState & kExiLocked)) {
        OSRestoreInterrupts(enabled);
        return 0;
    }
    exi->mState &= ~kExiLocked;
    UpdateInterruptMask(channel, exi);
    if (exi->mNumWaiting > 0) {
        callback = exi->mWaiting[0].mCallback;
        if (--exi->mNumWaiting > 0) memmove(&exi->mWaiting[0], &exi->mWaiting[1], exi->mNumWaiting * sizeof(EXIWaiting));
        callback(channel, NULL);
    }
    OSRestoreInterrupts(enabled);
    return 1;
}

u32 EXIGetState(s32 channel) {
    EXIChannel* exi = &sExi[channel];
    return exi->mState;
}

/* The slot is free again: ask now. */
static void AskNow(s32 channel, OSContext* context) {
    u32 id;
    EXIGetID(channel, 0, &id);
}

s32 EXIGetID(s32 channel, u32 device, u32* id) {
    EXIChannel* exi = &sExi[channel];
    s32 failed;
    u32 command;
    s32 time;
    s32 enabled;
    if (channel == 0 && device == 2 && sSerialPort1Id != 0) {
        *id = sSerialPort1Id;
        return 1;
    }
    if (channel < 2 && device == 0) {
        if (!IsThere(channel)) return 0;
        if (exi->mIdTime == gCardTimes[channel]) {
            *id = exi->mId;
            return exi->mIdTime;
        }
        if (!Attach(channel, NULL)) return 0;
        time = gCardTimes[channel];
    }

    enabled = OSDisableInterrupts();
    failed = !EXILock(channel, device, channel < 2 && device == 0 ? AskNow : NULL);
    if (!failed) {
        failed = !EXISelect(channel, device, 0);
        if (!failed) {
            command = 0;
            failed |= !EXIImm(channel, &command, 2, kExiWrite, NULL);
            failed |= !EXISync(channel);
            failed |= !EXIImm(channel, id, 4, kExiRead, NULL);
            failed |= !EXISync(channel);
            failed |= !EXIDeselect(channel);
        }
        EXIUnlock(channel);
    }
    OSRestoreInterrupts(enabled);

    if (channel < 2 && device == 0) {
        EXIDetach(channel);
        enabled = OSDisableInterrupts();
        failed |= time != gCardTimes[channel];
        if (!failed) {                      /* still the same card */
            exi->mId = *id;
            exi->mIdTime = time;
        }
        OSRestoreInterrupts(enabled);
        return failed ? 0 : exi->mIdTime;
    }
    return failed ? 0 : 1;
}
