#include "Sdk/CARDPriv.h"
#include "Sdk/Hardware.h"
#include "Runtime/String.h"

/* Making a card's system blocks anew, which loses all files. */

#define NEXT_COVER(x) (((x) * 1103515245 + 12345) >> 16)

static void CardFormatStep(s32 slot, s32 result) {
    CARDControl* card = &gCards[slot];
    CARDCallback callback;
    s32 block;
    if (result < 0) goto done;
    card->mFormatStep++;
    if (card->mFormatStep < kCardSystemBlocks) {
        result = CARDEraseSector(slot, card->mSectorSize * card->mFormatStep, CardFormatStep);
        if (result >= 0) return;
        goto done;
    }
    if (card->mFormatStep < 2 * kCardSystemBlocks) {
        block = card->mFormatStep - kCardSystemBlocks;
        result = CARDWriteBlocks(slot, card->mSectorSize * block, kCardBlockSize, card->mWorkArea + block * kCardBlockSize,
                                 CardFormatStep);
        if (result >= 0) return;
        goto done;
    }
    card->mDir = (CARDDirEntry*)(card->mWorkArea + 1 * kCardBlockSize);
    memcpy(card->mDir, card->mWorkArea + 2 * kCardBlockSize, kCardBlockSize);
    card->mFat = (u16*)(card->mWorkArea + 3 * kCardBlockSize);
    memcpy(card->mFat, card->mWorkArea + 4 * kCardBlockSize, kCardBlockSize);

done:
    callback = card->mOnApi;
    card->mOnApi = NULL;
    CARDPutControl(card, result);
    callback(slot, result);
}

s32 CARDFormatAsync(s32 slot, u16 encoding, CARDCallback done) {
    CARDControl* card;
    CARDIdBlock* id;
    CARDDirEntry* dir;
    CARDDirEnd* end;
    u16* fat;
    OSSram* sram;
    OSSramEx* sramEx;
    s64 time;
    s64 cover;
    s32 result;
    s16 i;
    u16 video;

    result = CARDGetControl(slot, &card);
    if (result < 0) return result;

    id = (CARDIdBlock*)card->mWorkArea;
    memset(id, 0xFF, kCardBlockSize);
    video = gViRegs[0x37];
    id->mEncoding = encoding;
    sram = OSLockSram();
    *(u32*)&id->mSerial[0x14] = sram->mCounterBias;
    *(u32*)&id->mSerial[0x18] = sram->mLanguage;
    OSUnlockSram(0);
    cover = time = OSGetTime();
    sramEx = OSLockSramEx();
    for (i = 0; i < 12; i++) {
        cover = NEXT_COVER(cover);
        id->mSerial[i] = sramEx->mFlashId[slot][i] + cover;
        cover = NEXT_COVER(cover);
        cover &= 0x7FFF;
    }
    OSUnlockSramEx(0);
    *(u32*)&id->mSerial[0x1C] = video;
    *(s64*)&id->mSerial[0x0C] = time;
    id->mDevice = 0;
    id->mSize = card->mSize;
    CARDCheckSum(id, sizeof(CARDIdBlock) - 2 * sizeof(u16), &id->mSum, &id->mSumOfInverse);

    for (i = 0; i < 2; i++) {
        dir = (CARDDirEntry*)(card->mWorkArea + (1 + i) * kCardBlockSize);
        memset(dir, 0xFF, kCardBlockSize);
        end = (CARDDirEnd*)&dir[kCardMostFiles];
        end->mVersion = i;
        CARDCheckSum(dir, kCardBlockSize - 2 * sizeof(u16), &end->mSum, &end->mSumOfInverse);
    }
    for (i = 0; i < 2; i++) {
        fat = (u16*)(card->mWorkArea + (3 + i) * kCardBlockSize);
        memset(fat, 0, kCardBlockSize);
        fat[kFatVersion] = i;
        fat[kFatFree] = card->mBlocks - kCardSystemBlocks;
        fat[kFatLast] = kCardSystemBlocks - 1;
        CARDCheckSum(&fat[kFatVersion], kCardBlockSize - 2 * sizeof(u16), &fat[kFatSum], &fat[kFatSumOfInverse]);
    }

    card->mOnApi = done ? done : CARDDefaultCallback;
    DCStoreRange(card->mWorkArea, kCardSystemBlocks * kCardBlockSize);
    card->mFormatStep = 0;
    result = CARDEraseSector(slot, card->mSectorSize * card->mFormatStep, CardFormatStep);
    if (result < 0) CARDPutControl(card, result);
    return result;
}

s32 CARDFormat(s32 slot) {
    s32 result = CARDFormatAsync(slot, CARDGetFontEncode(), CARDSyncCallback);
    if (result < 0) return result;
    return CARDSync(slot);
}
