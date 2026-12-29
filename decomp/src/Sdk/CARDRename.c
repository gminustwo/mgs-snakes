#include "Sdk/CARDPriv.h"
#include "Sdk/Hardware.h"
#include "Runtime/String.h"

s32 CARDRenameAsync(s32 slot, const char* from, const char* to, CARDCallback done) {
    CARDControl* card;
    CARDDirEntry* dir;
    CARDDirEntry* entry;
    s32 result;
    s32 i;
    s32 taken;
    s32 found;

    if (*from == 0xFF || *to == 0xFF || *from == '\0' || *to == '\0') return kCardFatal;
    if (strlen(from) > kCardNameSize || strlen(to) > kCardNameSize) return kCardNameTooLong;
    result = CARDGetControl(slot, &card);
    if (result < 0) return result;

    taken = found = -1;
    dir = CARDGetDir(card);
    for (i = 0; i < kCardMostFiles; i++) {
        entry = &dir[i];
        if (entry->mGame[0] == 0xFF) continue;
        if (memcmp(entry->mGame, card->mDisk->mGame, 4) != 0 || memcmp(entry->mCompany, card->mDisk->mCompany, 2) != 0) continue;
        if (CARDIsNamed(entry, from)) found = i;
        if (CARDIsNamed(entry, to)) taken = i;
    }
    if (found == -1) return CARDPutControl(card, kCardNoFile);
    if (taken != -1) return CARDPutControl(card, kCardExists);
    entry = &dir[found];
    result = CARDMayWrite(card, entry);
    if (result < 0) return CARDPutControl(card, result);

    strncpy((char*)entry->mName, to, sizeof(entry->mName));
    entry->mTime = (u32)(OSGetTime() / TICKS_PER_SECOND);
    result = CARDUpdateDir(slot, done);
    if (result < 0) CARDPutControl(card, result);
    return result;
}

s32 CARDRename(s32 slot, const char* from, const char* to) {
    s32 result = CARDRenameAsync(slot, from, to, CARDSyncCallback);
    if (result < 0) return result;
    return CARDSync(slot);
}
