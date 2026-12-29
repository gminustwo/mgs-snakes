#include "Sdk/CARDPriv.h"
#include "Sdk/EXI.h"

/* Getting a card ready: what it is, unlocking it, reading its system blocks. */

enum { kStatusUnlocked = 0x40 };
enum { kStepUnlock, kStepUnlocked, kStepRead, kStepReady = kStepRead + kCardSystemBlocks };

/* What the card's name says of it */
#define SIZE_OF(id) ((id) & 0xFC)
#define SECTOR_SIZE_OF(id) sSectorSizes[((id) & 0x3800) >> 11]
#define LATENCY_OF(id) sLatencies[((id) & 0x700) >> 8]
static const u32 sSectorSizes[8] = {0x2000, 0x4000, 0x8000, 0x10000, 0x20000, 0x40000, 0, 0};
static const u32 sLatencies[8] = {4, 8, 16, 32, 64, 128, 256, 512};

u16 gCardAllowedDevice = 0xFFFF;
#define CARDS_OFF (*(u8*)0x800030E3 & 0x80)     /* set by whoever started the program */

/* Whether what a device says of itself is a memory card's. */
static s32 CardIsKnown(u32 id) {
    s32 size;
    s32 sectorSize;
    if (id & 0xFFFF0000) {
        if (id != 0x80000004 || gCardAllowedDevice == 0xFFFF) return 0;
    }
    if (id & 3) return 0;
    size = SIZE_OF(id);
    switch (size) {
    case 4:
    case 8:
    case 16:
    case 32:
    case 64:
    case 128:
        break;
    default:
        return 0;
    }
    sectorSize = SECTOR_SIZE_OF(id);
    if (sectorSize == 0) return 0;
    if ((u32)size * 1024 * 1024 / 8 / sectorSize < 8) return 0;
    return 1;
}

s32 CARDProbeEx(s32 slot, s32* size, s32* sectorSize) {
    CARDControl* card;
    s32 enabled;
    s32 result;
    s32 probe;
    u32 id;
    if (slot < 0 || slot >= kCardSlots) return kCardFatal;
    if (CARDS_OFF) return kCardNoCard;
    card = &gCards[slot];
    enabled = OSDisableInterrupts();
    probe = EXIProbeEx(slot);
    if (probe == -1) {
        result = kCardNoCard;
    } else if (probe == 0) {
        result = kCardBusy;
    } else if (card->mMounted) {
        if (card->mStep < kStepUnlocked) {
            result = kCardBusy;
        } else {
            if (size) *size = card->mSize;
            if (sectorSize) *sectorSize = card->mSectorSize;
            result = kCardReady;
        }
    } else if (EXIGetState(slot) & kExiAttached) {
        result = kCardWrongDevice;
    } else if (!EXIGetID(slot, 0, &id)) {
        result = kCardBusy;
    } else if (CardIsKnown(id)) {
        if (size) *size = SIZE_OF(id);
        if (sectorSize) *sectorSize = SECTOR_SIZE_OF(id);
        result = kCardReady;
    } else {
        result = kCardWrongDevice;
    }
    OSRestoreInterrupts(enabled);
    return result;
}

static s32 CardMountStep(s32 slot) {
    CARDControl* card = &gCards[slot];
    OSSramEx* sram;
    u32 id;
    s32 result;
    s32 step;
    s32 i;
    u8 status;
    u8 sum;
    u16 device;

    if (card->mStep == kStepUnlock) {
        if (!EXIGetID(slot, 0, &id)) {
            result = kCardNoCard;
        } else if (CardIsKnown(id)) {
            result = kCardReady;
        } else {
            result = kCardWrongDevice;
        }
        if (result < 0) goto error;
        card->mId = id;
        card->mSize = SIZE_OF(id);
        card->mSectorSize = SECTOR_SIZE_OF(id);
        card->mBlocks = card->mSize * 1024 * 1024 / 8 / card->mSectorSize;
        card->mLatency = LATENCY_OF(id);
        result = CARDClearStatus(slot);
        if (result < 0) goto error;
        result = CARDReadStatus(slot, &status);
        if (result < 0) goto error;
        if (!EXIProbe(slot)) {
            result = kCardNoCard;
            goto error;
        }
        if (!(status & kStatusUnlocked)) {
            result = CARDUnlock(slot, card->mSerial);
            if (result < 0) goto error;
            sram = OSLockSramEx();
            sum = 0;
            for (i = 0; i < (s32)sizeof(card->mSerial); i++) {
                sram->mFlashId[slot][i] = card->mSerial[i];
                sum += card->mSerial[i];
            }
            sram->mFlashIdSums[slot] = ~sum;
            OSUnlockSramEx(1);
            return result;
        }
        card->mStep = kStepUnlocked;
        sram = OSLockSramEx();
        sum = 0;
        for (i = 0; i < (s32)sizeof(card->mSerial); i++) sum += sram->mFlashId[slot][i];
        OSUnlockSramEx(0);
        if (sram->mFlashIdSums[slot] != (u8)(~sum)) {
            result = kCardIoError;
            goto error;
        }
    }
    if (card->mStep == kStepUnlocked) {
        if (card->mId == 0x80000004) {
            sram = OSLockSramEx();
            device = *(u16*)sram->mFlashId[slot];
            OSUnlockSramEx(0);
            if (gCardAllowedDevice == 0xFFFF || device != gCardAllowedDevice) {
                result = kCardWrongDevice;
                goto error;
            }
        }
        card->mStep = kStepRead;
        result = CARDEnableInterrupt(slot, 1);
        if (result < 0) goto error;
        EXISetExiCallback(slot, CARDExiInterrupt);
        EXIUnlock(slot);
        DCInvalidateRange(card->mWorkArea, kCardSystemBlocks * kCardBlockSize);
    }
    step = card->mStep - kStepRead;
    result = CARDReadBlocks(slot, card->mSectorSize * step, kCardBlockSize, card->mWorkArea + step * kCardBlockSize,
                            CARDMountCallback);
    if (result < 0) CARDPutControl(card, result);
    return result;

error:
    EXIUnlock(slot);
    CARDDoUnmount(slot, result);
    return result;
}

void CARDMountCallback(s32 slot, s32 result) {
    CARDControl* card = &gCards[slot];
    CARDCallback callback;
    switch (result) {
    case kCardReady:
        if (++card->mStep < kStepReady) {
            result = CardMountStep(slot);
            if (result >= 0) return;
        } else {
            result = CARDVerify(card);
        }
        break;
    case kCardUnlocked:
        card->mOnUnlock = CARDMountCallback;
        if (!EXILock(slot, 0, CARDBusFree)) return;
        card->mOnUnlock = NULL;
        result = CardMountStep(slot);
        if (result >= 0) return;
        break;
    case kCardIoError:
    case kCardNoCard:
        CARDDoUnmount(slot, result);
        break;
    }
    callback = card->mOnApi;
    card->mOnApi = NULL;
    CARDPutControl(card, result);
    callback(slot, result);
}

s32 CARDMountAsync(s32 slot, void* workArea, CARDCallback detached, CARDCallback done) {
    CARDControl* card;
    s32 enabled;
    if (slot < 0 || slot >= kCardSlots) return kCardFatal;
    if (CARDS_OFF) return kCardNoCard;
    card = &gCards[slot];
    enabled = OSDisableInterrupts();
    if (card->mResult == kCardBusy) {
        OSRestoreInterrupts(enabled);
        return kCardBusy;
    }
    if (!card->mMounted && (EXIGetState(slot) & kExiAttached)) {
        OSRestoreInterrupts(enabled);
        return kCardWrongDevice;
    }
    card->mResult = kCardBusy;
    card->mWorkArea = (u8*)workArea;
    card->mOnDetach = detached;
    card->mOnApi = done ? done : CARDDefaultCallback;
    card->mOnExi = NULL;
    if (!card->mMounted && !EXIAttach(slot, CARDPulledOut)) {
        card->mResult = kCardNoCard;
        OSRestoreInterrupts(enabled);
        return kCardNoCard;
    }
    card->mStep = kStepUnlock;
    card->mMounted = 1;
    EXISetExiCallback(slot, NULL);
    OSCancelAlarm(&card->mAlarm);
    card->mDir = NULL;
    card->mFat = NULL;
    OSRestoreInterrupts(enabled);

    card->mOnUnlock = CARDMountCallback;
    if (!EXILock(slot, 0, CARDBusFree)) return kCardReady;
    card->mOnUnlock = NULL;
    return CardMountStep(slot);
}

s32 CARDMount(s32 slot, void* workArea, CARDCallback detached) {
    s32 result = CARDMountAsync(slot, workArea, detached, CARDSyncCallback);
    if (result < 0) return result;
    return CARDSync(slot);
}

void CARDDoUnmount(s32 slot, s32 result) {
    CARDControl* card = &gCards[slot];
    s32 enabled = OSDisableInterrupts();
    if (card->mMounted) {
        EXISetExiCallback(slot, NULL);
        EXIDetach(slot);
        OSCancelAlarm(&card->mAlarm);
        card->mMounted = 0;
        card->mResult = result;
        card->mStep = kStepUnlock;
    }
    OSRestoreInterrupts(enabled);
}

s32 CARDUnmount(s32 slot) {
    CARDControl* card;
    s32 result = CARDGetControl(slot, &card);
    if (result < 0) return result;
    CARDDoUnmount(slot, kCardNoCard);
    return kCardReady;
}
