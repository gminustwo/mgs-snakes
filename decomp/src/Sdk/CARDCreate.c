#include "Sdk/CARDPriv.h"
#include "Sdk/Hardware.h"
#include "Runtime/String.h"

static void CARDCreateCallback(s32 slot, s32 result) {
    CARDControl* card = &gCards[slot];
    CARDDirEntry* entry;
    CARDCallback done = card->mOnApi;
    card->mOnApi = NULL;
    if (result >= 0) {
        entry = &CARDGetDir(card)[card->mFreeEntry];
        memcpy(entry->mGame, card->mDisk->mGame, sizeof(entry->mGame));
        memcpy(entry->mCompany, card->mDisk->mCompany, sizeof(entry->mCompany));
        entry->mPermission = kCardPublic;
        entry->mCopies = 0;
        entry->mStartBlock = card->mStartBlock;
        entry->mBannerFormat = 0;
        entry->mIconStart = 0xFFFFFFFF;
        entry->mIconFormat = 0;
        entry->mIconSpeed = 0;
        entry->mCommentStart = 0xFFFFFFFF;
        entry->mIconSpeed = (entry->mIconSpeed & ~3) | 1;
        card->mFile->mOffset = 0;
        card->mFile->mBlock = entry->mStartBlock;
        entry->mTime = (u32)(OSGetTime() / TICKS_PER_SECOND);
        result = CARDUpdateDir(slot, done);
        if (result >= 0) return;
    }
    CARDPutControl(card, result);
    if (done) done(slot, result);
}

s32 CARDCreateAsync(s32 slot, const char* name, u32 size, CARDFileInfo* file, CARDCallback done) {
    CARDControl* card;
    CARDDirEntry* dir;
    CARDDirEntry* entry;
    s32 result;
    u16 empty;
    u16* fat;
    u16 i;

    if (strlen(name) > kCardNameSize) return kCardNameTooLong;
    result = CARDGetControl(slot, &card);
    if (result < 0) return result;
    if (size == 0 || size % card->mSectorSize != 0) return kCardFatal;

    empty = 0xFFFF;
    dir = CARDGetDir(card);
    for (i = 0; i < kCardMostFiles; i++) {
        entry = &dir[i];
        if (entry->mGame[0] == 0xFF) {
            if (empty == 0xFFFF) empty = i;
        } else if (memcmp(entry->mGame, card->mDisk->mGame, 4) == 0 && memcmp(entry->mCompany, card->mDisk->mCompany, 2) == 0 &&
                   CARDIsNamed(entry, name)) {
            return CARDPutControl(card, kCardExists);
        }
    }
    if (empty == 0xFFFF) return CARDPutControl(card, kCardNoEntry);
    fat = CARDGetFat(card);
    if (card->mSectorSize * fat[kFatFree] < size) return CARDPutControl(card, kCardNoSpace);

    card->mOnApi = done ? done : CARDDefaultCallback;
    card->mFreeEntry = empty;
    entry = &dir[empty];
    entry->mBlocks = size / card->mSectorSize;
    strncpy((char*)entry->mName, name, sizeof(entry->mName));
    card->mFile = file;
    file->mSlot = slot;
    file->mFile = empty;
    result = CARDAllocBlocks(slot, size / card->mSectorSize, CARDCreateCallback);
    if (result < 0) return CARDPutControl(card, result);
    return result;
}

s32 CARDCreate(s32 slot, const char* name, u32 size, CARDFileInfo* file) {
    s32 result = CARDCreateAsync(slot, name, size, file, CARDSyncCallback);
    if (result < 0) return result;
    return CARDSync(slot);
}
