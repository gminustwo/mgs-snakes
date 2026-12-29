#include "Sdk/CARDPriv.h"
#include "Sdk/Hardware.h"

static void CARDEraseCallback(s32 slot, s32 result);

static void CARDWriteCallback(s32 slot, s32 result) {
    CARDControl* card = &gCards[slot];
    CARDCallback done;
    u16* fat;
    CARDDirEntry* entry;
    CARDFileInfo* file;
    if (result < 0) goto end;
    file = card->mFile;
    if (file->mLength < 0) {
        result = kCardCanceled;
        goto end;
    }
    file->mLength -= card->mSectorSize;
    if (file->mLength <= 0) {
        entry = &CARDGetDir(card)[file->mFile];
        entry->mTime = (u32)(OSGetTime() / TICKS_PER_SECOND);
        done = card->mOnApi;
        card->mOnApi = NULL;
        result = CARDUpdateDir(slot, done);
    } else {
        fat = CARDGetFat(card);
        file->mOffset += card->mSectorSize;
        file->mBlock = fat[file->mBlock];
        if (file->mBlock < kCardSystemBlocks || file->mBlock >= card->mBlocks) {
            result = kCardBroken;
            goto end;
        }
        result = CARDEraseSector(slot, card->mSectorSize * (u32)file->mBlock, CARDEraseCallback);
    }
    if (result >= 0) return;

end:
    done = card->mOnApi;
    card->mOnApi = NULL;
    CARDPutControl(card, result);
    done(slot, result);
}

static void CARDEraseCallback(s32 slot, s32 result) {
    CARDControl* card = &gCards[slot];
    CARDCallback done;
    CARDFileInfo* file;
    if (result >= 0) {
        file = card->mFile;
        result = CARDWriteBlocks(slot, card->mSectorSize * (u32)file->mBlock, card->mSectorSize, card->mBuffer, CARDWriteCallback);
        if (result >= 0) return;
    }
    done = card->mOnApi;
    card->mOnApi = NULL;
    CARDPutControl(card, result);
    done(slot, result);
}

s32 CARDWriteAsync(CARDFileInfo* file, const void* from, s32 length, s32 offset, CARDCallback done) {
    CARDControl* card;
    s32 result;
    CARDDirEntry* dir;
    CARDDirEntry* entry;
    result = CARDSeek(file, length, offset, &card);
    if (result < 0) return result;
    if ((offset & (card->mSectorSize - 1)) != 0 || (length & (card->mSectorSize - 1)) != 0) return CARDPutControl(card, kCardFatal);
    dir = CARDGetDir(card);
    entry = &dir[file->mFile];
    result = CARDMayWrite(card, entry);
    if (result < 0) return CARDPutControl(card, result);

    DCStoreRange((void*)from, length);
    card->mOnApi = done ? done : CARDDefaultCallback;
    card->mBuffer = (u8*)from;
    result = CARDEraseSector(file->mSlot, card->mSectorSize * (u32)file->mBlock, CARDEraseCallback);
    if (result < 0) CARDPutControl(card, result);
    return result;
}

s32 CARDWrite(CARDFileInfo* file, const void* from, s32 size, s32 offset) {
    s32 result = CARDWriteAsync(file, from, size, offset, CARDSyncCallback);
    if (result < 0) return result;
    return CARDSync(file->mSlot);
}
