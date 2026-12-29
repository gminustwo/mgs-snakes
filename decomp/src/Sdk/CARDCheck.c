#include "Sdk/CARDPriv.h"
#include "Runtime/String.h"

/* Whether what the card holds is in order, and repairing it from the second copy. */

#define NEXT_COVER(x) (((x) * 1103515245 + 12345) >> 16)

void CARDCheckSum(void* data, s32 size, u16* sum, u16* sumOfInverse) {
    u16* p = (u16*)data;
    size /= (s32)sizeof(u16);
    *sum = *sumOfInverse = 0;
    for (; size > 0; size--) {
        *sum += *p;
        *sumOfInverse += ~*p;
        p++;
    }
    if (*sum == 0xFFFF) *sum = 0;
    if (*sumOfInverse == 0xFFFF) *sumOfInverse = 0;
}

static s32 CardVerifyId(CARDControl* card) {
    CARDIdBlock* id = (CARDIdBlock*)card->mWorkArea;
    OSSramEx* sram;
    s64 cover;
    u16 sum;
    u16 sumOfInverse;
    s32 i;

    if (id->mDevice != 0 || id->mSize != card->mSize) return kCardBroken;
    CARDCheckSum(id, sizeof(CARDIdBlock) - 2 * sizeof(u16), &sum, &sumOfInverse);
    if (id->mSum != sum || id->mSumOfInverse != sumOfInverse) return kCardBroken;

    /* It was made for the card with this number */
    cover = *(s64*)&id->mSerial[12];
    sram = OSLockSramEx();
    for (i = 0; i < 12; i++) {
        cover = NEXT_COVER(cover);
        if (id->mSerial[i] != (u8)(sram->mFlashId[card - gCards][i] + cover)) {
            OSUnlockSramEx(0);
            return kCardBroken;
        }
        cover = NEXT_COVER(cover);
        cover &= 0x7FFF;
    }
    OSUnlockSramEx(0);
    if (id->mEncoding != CARDGetFontEncode()) return kCardWrongEncoding;
    return kCardReady;
}

/* How many of the two copies are broken; to `number` goes the one to repair, or the older one */
static s32 CardVerifyDir(CARDControl* card, s32* number) {
    CARDDirEntry* dirs[2];
    CARDDirEnd* ends[2];
    u16 sum;
    u16 sumOfInverse;
    s32 i;
    s32 broken = 0;
    s32 which = 0;

    for (i = 0; i < 2; i++) {
        dirs[i] = (CARDDirEntry*)(card->mWorkArea + (1 + i) * kCardBlockSize);
        ends[i] = (CARDDirEnd*)&dirs[i][kCardMostFiles];
        CARDCheckSum(dirs[i], kCardBlockSize - 2 * sizeof(u16), &sum, &sumOfInverse);
        if (sum != ends[i]->mSum || sumOfInverse != ends[i]->mSumOfInverse) {
            card->mDir = NULL;
            which = i;
            broken++;
        }
    }
    if (broken == 0) {
        if (!card->mDir) {
            if (ends[0]->mVersion - ends[1]->mVersion < 0) {
                which = 0;
            } else {
                which = 1;
            }
            card->mDir = dirs[which];
            memcpy(dirs[which], dirs[which ^ 1], kCardBlockSize);
        } else {
            which = card->mDir == dirs[0] ? 0 : 1;
        }
    }
    if (number) *number = which;
    return broken;
}

static s32 CardVerifyFat(CARDControl* card, s32* number) {
    u16* fats[2];
    u16* fat;
    u16 sum;
    u16 sumOfInverse;
    u16 block;
    u16 free;
    s32 i;
    s32 broken = 0;
    s32 which = 0;

    for (i = 0; i < 2; i++) {
        fat = fats[i] = (u16*)(card->mWorkArea + (3 + i) * kCardBlockSize);
        CARDCheckSum(&fat[kFatVersion], kCardBlockSize - 2 * sizeof(u16), &sum, &sumOfInverse);
        if (fat[kFatSum] != sum || fat[kFatSumOfInverse] != sumOfInverse) {
            card->mFat = NULL;
            which = i;
            broken++;
            continue;
        }
        free = 0;
        for (block = kCardSystemBlocks; block < card->mBlocks; block++) {
            if (fat[block] == kFatEmpty) free++;
        }
        if (free != fat[kFatFree]) {
            card->mFat = NULL;
            which = i;
            broken++;
            continue;
        }
    }
    if (broken == 0) {
        if (!card->mFat) {
            if ((s16)(fats[0][kFatVersion]) - (s16)(fats[1][kFatVersion]) < 0) {
                which = 0;
            } else {
                which = 1;
            }
            card->mFat = fats[which];
            memcpy(fats[which], fats[which ^ 1], kCardBlockSize);
        } else {
            which = card->mFat == fats[0] ? 0 : 1;
        }
    }
    if (number) *number = which;
    return broken;
}

s32 CARDVerify(CARDControl* card) {
    s32 broken;
    s32 result = CardVerifyId(card);
    if (result < 0) return result;
    broken = CardVerifyDir(card, NULL);
    broken += CardVerifyFat(card, NULL);
    switch (broken) {
    case 0:
        return kCardReady;
    case 1:
        return kCardBroken;
    default:
        return kCardBroken;
    }
}

s32 CARDCheckAsync(s32 slot, s32* transferred, CARDCallback done) {
    CARDControl* card;
    CARDDirEntry* dirs[2];
    u16* fats[2];
    u16* counts;
    s32 fatNumber;
    s32 dirNumber;
    s32 broken;
    s32 file;
    s32 result;
    u16 block;
    u16 length;
    u16 free;
    s32 fatRepaired = 0;
    s32 dirRepaired = 0;
    s32 fatChanged = 0;

    if (transferred) *transferred = 0;
    result = CARDGetControl(slot, &card);
    if (result < 0) return result;
    result = CardVerifyId(card);
    if (result < 0) return CARDPutControl(card, result);
    broken = CardVerifyDir(card, &dirNumber);
    broken += CardVerifyFat(card, &fatNumber);
    if (broken > 1) return CARDPutControl(card, kCardBroken);

    dirs[0] = (CARDDirEntry*)(card->mWorkArea + 1 * kCardBlockSize);
    dirs[1] = (CARDDirEntry*)(card->mWorkArea + 2 * kCardBlockSize);
    fats[0] = (u16*)(card->mWorkArea + 3 * kCardBlockSize);
    fats[1] = (u16*)(card->mWorkArea + 4 * kCardBlockSize);
    switch (broken) {
    case 0:
        break;
    case 1:
        if (!card->mDir) {
            card->mDir = dirs[dirNumber];
            memcpy(dirs[dirNumber], dirs[dirNumber ^ 1], kCardBlockSize);
            dirRepaired = 1;
        } else {
            card->mFat = fats[fatNumber];
            memcpy(fats[fatNumber], fats[fatNumber ^ 1], kCardBlockSize);
            fatRepaired = 1;
        }
        break;
    }

    /* Count in the other copy's place how many files use each block */
    counts = fats[fatNumber ^ 1];
    memset(counts, 0, kCardBlockSize);
    for (file = 0; file < kCardMostFiles; file++) {
        CARDDirEntry* entry = &card->mDir[file];
        if (entry->mGame[0] == 0xFF) continue;
        for (block = entry->mStartBlock, length = 0; block != kFatEnd && length < entry->mBlocks;
             block = card->mFat[block], length++) {
            if (block < kCardSystemBlocks || block >= card->mBlocks || ++counts[block] > 1) {
                return CARDPutControl(card, kCardBroken);
            }
        }
        if (length != entry->mBlocks || block != kFatEnd) return CARDPutControl(card, kCardBroken);
    }

    /* A block of no file is free */
    free = 0;
    for (block = kCardSystemBlocks; block < card->mBlocks; block++) {
        u16* entry = &card->mFat[block];
        u16 next = *entry;
        if (counts[block] == 0) {
            if (next != kFatEmpty) {
                *entry = kFatEmpty;
                fatChanged = 1;
            }
            free++;
        } else if ((next < kCardSystemBlocks || next >= card->mBlocks) && next != kFatEnd) {
            return CARDPutControl(card, kCardBroken);
        }
    }
    if (free != card->mFat[kFatFree]) {
        card->mFat[kFatFree] = free;
        fatChanged = 1;
    }
    if (fatChanged) {
        CARDCheckSum(&card->mFat[kFatVersion], kCardBlockSize - 2 * sizeof(u16), &card->mFat[kFatSum],
                     &card->mFat[kFatSumOfInverse]);
    }
    memcpy(fats[fatNumber ^ 1], fats[fatNumber], kCardBlockSize);

    if (dirRepaired) {
        if (transferred) *transferred = kCardBlockSize;
        return CARDUpdateDir(slot, done);
    }
    if (fatRepaired | fatChanged) {
        if (transferred) *transferred = kCardBlockSize;
        return CARDUpdateFat(slot, card->mFat, done);
    }
    CARDPutControl(card, kCardReady);
    if (done) {
        s32 enabled = OSDisableInterrupts();
        done(slot, kCardReady);
        OSRestoreInterrupts(enabled);
    }
    return kCardReady;
}

s32 CARDCheck(s32 slot) {
    s32 transferred;
    s32 result = CARDCheckAsync(slot, &transferred, CARDSyncCallback);
    if (result < 0 || &transferred == NULL) return result;
    return CARDSync(slot);
}
