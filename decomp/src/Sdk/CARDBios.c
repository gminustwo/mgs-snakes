#include "Sdk/CARDPriv.h"
#include "Sdk/EXI.h"
#include "Sdk/Hardware.h"

/* Memory cards: single commands over the serial bus, and who has the card. */

enum { kCardFrequency = 4 };
enum {
    kReadSegment = 0x52, kEnableInterrupt = 0x81, kReadStatus = 0x83, kClearStatus = 0x89, kEraseSector = 0xF1, kWritePage = 0xF2,
    kEraseCard = 0xF4
};
enum { kStatusFailed = 0x18 };          /* erasing or writing */

/* How the card wants an address */
#define SECTOR_HIGH(address) (((address) >> 17) & 0x7F)
#define SECTOR_LOW(address) (((address) >> 9) & 0xFF)
#define PAGE(address) (((address) >> 7) & 3)
#define PAGE_OFFSET(address) ((address) & 0x7F)

static const char* sVersion = "<< Dolphin SDK - CARD\trelease build: Apr 17 2003 12:34:19 (0x2301) >>";
CARDControl gCards[kCardSlots];
DVDDiskID gCardAnyDisk;
static u16 sFontEncode;

static s32 CARDReset(s32 last);
static OSResetFunction sReset = {CARDReset, 127, NULL, NULL};

void CARDDefaultCallback(s32 slot, s32 result) {}

void CARDSyncCallback(s32 slot, s32 result) {
    CARDControl* card = &gCards[slot];
    OSWakeupThread(&card->mWaiting);
}

void CARDPulledOut(s32 slot, OSContext* context) {
    CARDControl* card = &gCards[slot];
    CARDCallback callback;
    if (!card->mMounted) return;
    card->mMounted = 0;
    EXISetExiCallback(slot, NULL);
    OSCancelAlarm(&card->mAlarm);
    callback = card->mOnExi;
    if (callback) {
        card->mOnExi = NULL;
        callback(slot, kCardNoCard);
    }
    if (card->mResult != kCardBusy) card->mResult = kCardNoCard;
    /* While it is being mounted the mounting itself fails. */
    callback = card->mOnDetach;
    if (callback && card->mStep >= kCardSteps + kCardSystemBlocks) {
        card->mOnDetach = NULL;
        callback(slot, kCardNoCard);
    }
}

static s32 CardRetry(s32 slot);

void CARDExiInterrupt(s32 slot, OSContext* context) {
    CARDControl* card = &gCards[slot];
    CARDCallback callback;
    u8 status;
    s32 result;

    OSCancelAlarm(&card->mAlarm);
    if (!card->mMounted) return;
    if (!EXILock(slot, 0, NULL)) {
        result = kCardFatal;
        goto fatal;
    }
    if ((result = CARDReadStatus(slot, &status)) < 0 || (result = CARDClearStatus(slot)) < 0) goto error;
    if ((result = (status & kStatusFailed) ? kCardIoError : kCardReady) == kCardIoError && --card->mRetries > 0) {
        result = CardRetry(slot);
        if (result >= 0) return;
        goto fatal;
    }

error:
    EXIUnlock(slot);
fatal:
    callback = card->mOnExi;
    if (callback) {
        card->mOnExi = NULL;
        callback(slot, result);
    }
}

static void CardTransferred(s32 slot, OSContext* context) {
    CARDControl* card = &gCards[slot];
    CARDCallback callback;
    s32 failed = !EXIDeselect(slot);
    EXIUnlock(slot);
    callback = card->mOnTransfer;
    if (callback) {
        card->mOnTransfer = NULL;
        callback(slot, (!failed && EXIProbe(slot)) ? kCardReady : kCardNoCard);
    }
}

void CARDBusFree(s32 slot, OSContext* context) {
    CARDControl* card = &gCards[slot];
    CARDCallback callback = card->mOnUnlock;
    if (callback) {
        card->mOnUnlock = NULL;
        callback(slot, EXIProbe(slot) ? kCardUnlocked : kCardNoCard);
    }
}

s32 CARDEnableInterrupt(s32 slot, s32 on) {
    s32 failed;
    u32 command;
    if (!EXISelect(slot, 0, kCardFrequency)) return kCardNoCard;
    command = on ? 0x81010000 : 0x81000000;
    failed = !EXIImm(slot, &command, 2, kExiWrite, NULL);
    failed |= !EXISync(slot);
    failed |= !EXIDeselect(slot);
    return failed ? kCardNoCard : kCardReady;
}

s32 CARDReadStatus(s32 slot, u8* status) {
    s32 failed;
    u32 command;
    if (!EXISelect(slot, 0, kCardFrequency)) return kCardNoCard;
    command = 0x83000000;
    failed = !EXIImm(slot, &command, 2, kExiWrite, NULL);
    failed |= !EXISync(slot);
    failed |= !EXIImm(slot, status, 1, kExiRead, NULL);
    failed |= !EXISync(slot);
    failed |= !EXIDeselect(slot);
    return failed ? kCardNoCard : kCardReady;
}

s32 CARDClearStatus(s32 slot) {
    s32 failed;
    u32 command;
    if (!EXISelect(slot, 0, kCardFrequency)) return kCardNoCard;
    command = 0x89000000;
    failed = !EXIImm(slot, &command, 1, kExiWrite, NULL);
    failed |= !EXISync(slot);
    failed |= !EXIDeselect(slot);
    return failed ? kCardNoCard : kCardReady;
}

static void CardTooLate(OSAlarm* alarm, OSContext* context) {
    s32 slot;
    CARDControl* card;
    CARDCallback callback;
    for (slot = 0; slot < kCardSlots; slot++) {
        card = &gCards[slot];
        if (alarm == &card->mAlarm) break;
    }
    if (!card->mMounted) return;
    EXISetExiCallback(slot, NULL);
    callback = card->mOnExi;
    if (callback) {
        card->mOnExi = NULL;
        callback(slot, kCardIoError);
    }
}

static inline void SetAlarmFor(CARDControl* card) {
    OSCancelAlarm(&card->mAlarm);
    switch (card->mCommand[0]) {
    case kWritePage:
        OSSetAlarm(&card->mAlarm, 100 * (TICKS_PER_SECOND / 1000), CardTooLate);
        break;
    case 0xF3:
        break;
    case kEraseCard:
    case kEraseSector:
        OSSetAlarm(&card->mAlarm, (s64)2 * TICKS_PER_SECOND * (card->mSectorSize / kCardBlockSize), CardTooLate);
        break;
    }
}

static s32 CardRetry(s32 slot) {
    CARDControl* card = &gCards[slot];
    if (!EXISelect(slot, 0, kCardFrequency)) {
        EXIUnlock(slot);
        return kCardNoCard;
    }
    SetAlarmFor(card);
    if (!EXIImmEx(slot, card->mCommand, card->mCommandLength, kExiWrite)) {
        EXIDeselect(slot);
        EXIUnlock(slot);
        return kCardNoCard;
    }
    if (card->mCommand[0] == kReadSegment &&
        !EXIImmEx(slot, card->mWorkArea + sizeof(CARDIdBlock), card->mLatency, kExiWrite)) {
        EXIDeselect(slot);
        EXIUnlock(slot);
        return kCardNoCard;
    }
    if (card->mDmaType == 0xFFFFFFFF) {
        EXIDeselect(slot);
        EXIUnlock(slot);
        return kCardReady;
    }
    if (!EXIDma(slot, card->mBuffer, card->mCommand[0] == kReadSegment ? kCardSegment : kCardPage, card->mDmaType, CardTransferred)) {
        EXIDeselect(slot);
        EXIUnlock(slot);
        return kCardNoCard;
    }
    return kCardReady;
}

static void CardUnlocked(s32 slot, s32 result) {
    CARDCallback callback;
    CARDControl* card = &gCards[slot];
    if (result >= 0) {
        card->mOnUnlock = CardUnlocked;
        if (!EXILock(slot, 0, CARDBusFree)) {
            result = kCardReady;
        } else {
            card->mOnUnlock = NULL;
            result = CardRetry(slot);
        }
    }
    if (result < 0) {
        switch (card->mCommand[0]) {
        case kReadSegment:
            callback = card->mOnTransfer;
            if (callback) {
                card->mOnTransfer = NULL;
                callback(slot, result);
            }
            break;
        case 0xF3:
            break;
        case kWritePage:
        case kEraseCard:
        case kEraseSector:
            callback = card->mOnExi;
            if (callback) {
                card->mOnExi = NULL;
                callback(slot, result);
            }
            break;
        }
    }
}

static s32 CardStart(s32 slot, CARDCallback onTransfer, CARDCallback onExi) {
    s32 enabled;
    CARDControl* card;
    s32 result;
    enabled = OSDisableInterrupts();
    card = &gCards[slot];
    if (!card->mMounted) {
        result = kCardNoCard;
    } else {
        if (onTransfer) card->mOnTransfer = onTransfer;
        if (onExi) card->mOnExi = onExi;
        card->mOnUnlock = CardUnlocked;
        if (!EXILock(slot, 0, CARDBusFree)) {
            result = kCardBusy;
        } else {
            card->mOnUnlock = NULL;
            if (!EXISelect(slot, 0, kCardFrequency)) {
                EXIUnlock(slot);
                result = kCardNoCard;
            } else {
                SetAlarmFor(card);
                result = kCardReady;
            }
        }
    }
    OSRestoreInterrupts(enabled);
    return result;
}

s32 CARDReadSegment(s32 slot, CARDCallback done) {
    s32 result;
    CARDControl* card = &gCards[slot];
    card->mCommand[0] = kReadSegment;
    card->mCommand[1] = SECTOR_HIGH(card->mAddress);
    card->mCommand[2] = SECTOR_LOW(card->mAddress);
    card->mCommand[3] = PAGE(card->mAddress);
    card->mCommand[4] = PAGE_OFFSET(card->mAddress);
    card->mCommandLength = 5;
    card->mDmaType = kExiRead;
    card->mRetries = 0;
    result = CardStart(slot, done, NULL);
    if (result == kCardBusy) {
        result = kCardReady;
    } else if (result >= 0) {
        if (!EXIImmEx(slot, card->mCommand, card->mCommandLength, kExiWrite) ||
            !EXIImmEx(slot, card->mWorkArea + sizeof(CARDIdBlock), card->mLatency, kExiWrite) ||
            !EXIDma(slot, card->mBuffer, kCardSegment, card->mDmaType, CardTransferred)) {
            card->mOnTransfer = NULL;
            EXIDeselect(slot);
            EXIUnlock(slot);
            result = kCardNoCard;
        } else {
            result = kCardReady;
        }
    }
    return result;
}

s32 CARDWritePage(s32 slot, CARDCallback done) {
    s32 result;
    CARDControl* card = &gCards[slot];
    card->mCommand[0] = kWritePage;
    card->mCommand[1] = SECTOR_HIGH(card->mAddress);
    card->mCommand[2] = SECTOR_LOW(card->mAddress);
    card->mCommand[3] = PAGE(card->mAddress);
    card->mCommand[4] = PAGE_OFFSET(card->mAddress);
    card->mCommandLength = 5;
    card->mDmaType = kExiWrite;
    card->mRetries = 3;
    result = CardStart(slot, NULL, done);
    if (result == kCardBusy) {
        result = kCardReady;
    } else if (result >= 0) {
        if (!EXIImmEx(slot, card->mCommand, card->mCommandLength, kExiWrite) ||
            !EXIDma(slot, card->mBuffer, kCardPage, card->mDmaType, CardTransferred)) {
            card->mOnExi = NULL;
            EXIDeselect(slot);
            EXIUnlock(slot);
            result = kCardNoCard;
        } else {
            result = kCardReady;
        }
    }
    return result;
}

s32 CARDEraseSector(s32 slot, u32 address, CARDCallback done) {
    CARDControl* card = &gCards[slot];
    s32 result;
    card->mCommand[0] = kEraseSector;
    card->mCommand[1] = SECTOR_HIGH(address);
    card->mCommand[2] = SECTOR_LOW(address);
    card->mCommandLength = 3;
    card->mDmaType = 0xFFFFFFFF;            /* nothing follows the command */
    card->mRetries = 3;
    result = CardStart(slot, NULL, done);
    if (result == kCardBusy) {
        result = kCardReady;
    } else if (result >= 0) {
        if (!EXIImmEx(slot, card->mCommand, card->mCommandLength, kExiWrite)) {
            card->mOnExi = NULL;
            result = kCardNoCard;
        } else {
            result = kCardReady;
        }
        EXIDeselect(slot);
        EXIUnlock(slot);
    }
    return result;
}

void CARDInit(void) {
    s32 slot;
    if (gCards[0].mDisk && gCards[1].mDisk) return;
    sFontEncode = OSGetFontEncode();
    OSRegisterVersion(sVersion);
    DSPInit();
    OSInitAlarm();
    for (slot = 0; slot < kCardSlots; slot++) {
        CARDControl* card = &gCards[slot];
        card->mResult = kCardNoCard;
        OSInitThreadQueue(&card->mWaiting);
        OSCreateAlarm(&card->mAlarm);
    }
    CARDSetDisk((DVDDiskID*)0x80000000);
    OSRegisterResetFunction(&sReset);
}

u16 CARDGetFontEncode(void) { return sFontEncode; }

void CARDSetDisk(DVDDiskID* disk) {
    gCards[0].mDisk = disk ? disk : &gCardAnyDisk;
    gCards[1].mDisk = disk ? disk : &gCardAnyDisk;
}

s32 CARDGetControl(s32 slot, CARDControl** out) {
    s32 result;
    s32 enabled;
    CARDControl* card = &gCards[slot];
    if (slot < 0 || slot >= kCardSlots || !card->mDisk) return kCardFatal;
    enabled = OSDisableInterrupts();
    if (!card->mMounted) {
        result = kCardNoCard;
    } else if (card->mResult == kCardBusy) {
        result = kCardBusy;
    } else {
        card->mResult = kCardBusy;
        result = kCardReady;
        card->mOnApi = NULL;
        *out = card;
    }
    OSRestoreInterrupts(enabled);
    return result;
}

s32 CARDPutControl(CARDControl* card, s32 result) {
    s32 enabled = OSDisableInterrupts();
    if (card->mMounted) {
        card->mResult = result;
    } else if (card->mResult == kCardBusy) {
        card->mResult = result;
    }
    OSRestoreInterrupts(enabled);
    return result;
}

static inline s32 GetResult(s32 slot) {
    if (slot < 0 || slot >= kCardSlots) return kCardFatal;
    return gCards[slot].mResult;
}

s32 CARDFreeBlocks(s32 slot, s32* bytes, s32* files) {
    CARDControl* card;
    s32 result;
    u16* fat;
    CARDDirEntry* dir;
    u16 i;
    result = CARDGetControl(slot, &card);
    if (result < 0) return result;
    fat = CARDGetFat(card);
    dir = CARDGetDir(card);
    if (!fat || !dir) return CARDPutControl(card, kCardBroken);
    if (bytes) *bytes = card->mSectorSize * fat[kFatFree];
    if (files) {
        *files = 0;
        for (i = 0; i < kCardMostFiles; i++) {
            CARDDirEntry* entry = &dir[i];
            if (entry->mName[0] == 0xFF) ++*files;
        }
    }
    return CARDPutControl(card, kCardReady);
}

s32 CARDGetSectorSize(s32 slot, u32* size) {
    CARDControl* card;
    s32 result = CARDGetControl(slot, &card);
    if (result < 0) return result;
    *size = card->mSectorSize;
    return CARDPutControl(card, kCardReady);
}

s32 CARDSync(s32 slot) {
    CARDControl* card = &gCards[slot];
    s32 result;
    s32 enabled = OSDisableInterrupts();
    while ((result = GetResult(slot)) == kCardBusy) OSSleepThread(&card->mWaiting);
    OSRestoreInterrupts(enabled);
    return result;
}

static s32 CARDReset(s32 last) {
    if (!last) {
        if (CARDUnmount(0) == kCardBusy || CARDUnmount(1) == kCardBusy) return 0;
    }
    return 1;
}
