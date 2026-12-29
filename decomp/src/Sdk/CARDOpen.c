#include "Sdk/CARDPriv.h"
#include "Runtime/String.h"

u8 gCardPermissions = 0x1C;

s32 CARDIsNamed(const CARDDirEntry* entry, const char* name) {
    const char* own = (const char*)entry->mName;
    char letter;
    s32 left = kCardNameSize;
    while (--left >= 0) {
        if (*own++ != (letter = *name++)) return 0;
        if (letter == '\0') return 1;
    }
    if (*name == '\0') return 1;            /* 32 letters without an end */
    return 0;
}

s32 CARDMayAccess(CARDControl* card, CARDDirEntry* entry) {
    DVDDiskID* disk = card->mDisk;
    if (entry->mGame[0] == 0xFF) return kCardNoFile;
    if (disk == &gCardAnyDisk || (memcmp(entry->mGame, disk->mGame, 4) == 0 && memcmp(entry->mCompany, disk->mCompany, 2) == 0)) {
        return kCardReady;
    }
    return kCardNoPermission;
}

/* gCardAnyDisk is all zeros: such a file belongs to every game, or to every one of its company. */
s32 CARDMayWrite(CARDControl* card, CARDDirEntry* entry) {
    DVDDiskID* disk = card->mDisk;
    s32 result = CARDMayAccess(card, entry);
    u8 permission;
    if (result == kCardNoPermission) {
        permission = entry->mPermission & gCardPermissions;
        if ((permission & kCardOfAll) && memcmp(entry->mGame, gCardAnyDisk.mGame, 4) == 0 &&
            memcmp(entry->mCompany, gCardAnyDisk.mCompany, 2) == 0) {
            return kCardReady;
        }
        if ((permission & kCardOfCompany) && memcmp(entry->mGame, gCardAnyDisk.mGame, 4) == 0 &&
            memcmp(entry->mCompany, disk->mCompany, 2) == 0) {
            return kCardReady;
        }
    }
    return result;
}

s32 CARDMayRead(CARDControl* card, CARDDirEntry* entry) {
    s32 result = CARDMayWrite(card, entry);
    if (result == kCardNoPermission && (entry->mPermission & kCardPublic)) return kCardReady;
    return result;
}

s32 CARDFindFile(CARDControl* card, const char* name, s32* number) {
    CARDDirEntry* dir;
    CARDDirEntry* entry;
    s32 i;
    s32 result;
    if (!card->mMounted) return kCardNoCard;
    dir = CARDGetDir(card);
    for (i = 0; i < kCardMostFiles; i++) {
        entry = &dir[i];
        result = CARDMayAccess(card, entry);
        if (result < 0) continue;
        if (CARDIsNamed(entry, name)) {
            *number = i;
            return kCardReady;
        }
    }
    return kCardNoFile;
}

s32 CARDOpen(s32 slot, const char* name, CARDFileInfo* file) {
    CARDControl* card;
    CARDDirEntry* entry;
    s32 number;
    s32 result;
    file->mSlot = -1;
    result = CARDGetControl(slot, &card);
    if (result < 0) return result;
    result = CARDFindFile(card, name, &number);
    if (result >= 0) {
        entry = &CARDGetDir(card)[number];
        if (!(entry->mStartBlock >= kCardSystemBlocks && entry->mStartBlock < card->mBlocks)) {
            result = kCardBroken;
        } else {
            file->mSlot = slot;
            file->mFile = number;
            file->mOffset = 0;
            file->mBlock = entry->mStartBlock;
        }
    }
    return CARDPutControl(card, result);
}

s32 CARDClose(CARDFileInfo* file) {
    CARDControl* card;
    s32 result = CARDGetControl(file->mSlot, &card);
    if (result < 0) return result;
    file->mSlot = -1;
    return CARDPutControl(card, kCardReady);
}

s32 CARDIsOpen(CARDControl* card, s32 number) { return 0; }
