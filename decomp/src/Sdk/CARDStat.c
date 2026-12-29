#include "Sdk/CARDPriv.h"
#include "Sdk/Hardware.h"
#include "Runtime/String.h"

enum { kPictureNone, kPictureIndexed, kPictureColors };      /* two bits of the formats */
enum { kIcons = 8, kIconSize = 32 * 32, kBannerSize = 96 * 32, kPaletteSize = 256 * 2 };

void CARDFindIcons(CARDDirEntry* entry, CARDStat* status) {
    u32 at;
    s32 palette;
    s32 i;
    if ((at = entry->mIconStart) == 0xFFFFFFFF) {
        status->mBannerFormat = 0;
        status->mIconFormat = 0;
        status->mIconSpeed = 0;
        at = 0;
    }
    palette = 0;
    switch (entry->mBannerFormat & 3) {
    case kPictureIndexed:
        status->mBannerOffset = at;
        at += kBannerSize;
        status->mBannerPalette = at;
        at += kPaletteSize;
        break;
    case kPictureColors:
        status->mBannerOffset = at;
        status->mBannerPalette = 0xFFFFFFFF;
        at += kBannerSize * 2;
        break;
    default:
        status->mBannerOffset = 0xFFFFFFFF;
        status->mBannerPalette = 0xFFFFFFFF;
        break;
    }
    for (i = 0; i < kIcons; i++) {
        switch ((entry->mIconFormat >> (2 * i)) & 3) {
        case kPictureIndexed:
            status->mIconOffset[i] = at;
            at += kIconSize;
            palette = 1;
            break;
        case kPictureColors:
            status->mIconOffset[i] = at;
            at += kIconSize * 2;
            break;
        default:
            status->mIconOffset[i] = 0xFFFFFFFF;
            break;
        }
    }
    if (palette) {
        status->mIconPalette = at;
        at += kPaletteSize;
    } else {
        status->mIconPalette = 0xFFFFFFFF;
    }
    status->mDataOffset = at;
}

s32 CARDGetStatus(s32 slot, s32 file, CARDStat* status) {
    CARDControl* card;
    CARDDirEntry* dir;
    CARDDirEntry* entry;
    s32 result;
    if (file < 0 || file >= kCardMostFiles) return kCardFatal;
    result = CARDGetControl(slot, &card);
    if (result < 0) return result;
    dir = CARDGetDir(card);
    entry = &dir[file];
    result = CARDMayRead(card, entry);
    if (result >= 0) {
        memcpy(status->mGame, entry->mGame, sizeof(status->mGame));
        memcpy(status->mCompany, entry->mCompany, sizeof(status->mCompany));
        status->mLength = entry->mBlocks * card->mSectorSize;
        memcpy(status->mName, entry->mName, sizeof(status->mName));
        status->mTime = entry->mTime;
        status->mBannerFormat = entry->mBannerFormat;
        status->mIconStart = entry->mIconStart;
        status->mIconFormat = entry->mIconFormat;
        status->mIconSpeed = entry->mIconSpeed;
        status->mCommentStart = entry->mCommentStart;
        CARDFindIcons(entry, status);
    }
    return CARDPutControl(card, result);
}

s32 CARDSetStatusAsync(s32 slot, s32 file, CARDStat* status, CARDCallback done) {
    CARDControl* card;
    CARDDirEntry* dir;
    CARDDirEntry* entry;
    s32 result;
    if (file < 0 || file >= kCardMostFiles || (status->mIconStart != 0xFFFFFFFF && status->mIconStart >= 0x200) ||
        (status->mCommentStart != 0xFFFFFFFF && status->mCommentStart % kCardBlockSize > kCardBlockSize - 64)) {
        return kCardFatal;
    }
    result = CARDGetControl(slot, &card);
    if (result < 0) return result;
    dir = CARDGetDir(card);
    entry = &dir[file];
    result = CARDMayWrite(card, entry);
    if (result < 0) return CARDPutControl(card, result);

    entry->mBannerFormat = status->mBannerFormat;
    entry->mIconStart = status->mIconStart;
    entry->mIconFormat = status->mIconFormat;
    entry->mIconSpeed = status->mIconSpeed;
    entry->mCommentStart = status->mCommentStart;
    CARDFindIcons(entry, status);
    if (entry->mIconStart == 0xFFFFFFFF) entry->mIconSpeed = (entry->mIconSpeed & ~3) | 1;
    entry->mTime = (u32)(OSGetTime() / TICKS_PER_SECOND);
    result = CARDUpdateDir(slot, done);
    if (result < 0) CARDPutControl(card, result);
    return result;
}

s32 CARDSetStatus(s32 slot, s32 file, CARDStat* status) {
    s32 result = CARDSetStatusAsync(slot, file, status, CARDSyncCallback);
    if (result < 0) return result;
    return CARDSync(slot);
}
