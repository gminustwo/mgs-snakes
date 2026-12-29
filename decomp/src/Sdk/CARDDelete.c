#include "Sdk/CARDPriv.h"
#include "Runtime/String.h"

static void CARDDeleteCallback(s32 slot, s32 result) {
    CARDControl* card = &gCards[slot];
    CARDCallback done = card->mOnApi;
    card->mOnApi = NULL;
    if (result >= 0) {
        result = CARDFreeChain(slot, card->mStartBlock, done);
        if (result >= 0) return;
    }
    CARDPutControl(card, result);
    if (done) done(slot, result);
}

s32 CARDDeleteAsync(s32 slot, const char* name, CARDCallback done) {
    CARDControl* card;
    s32 number;
    s32 result;
    CARDDirEntry* entry;
    result = CARDGetControl(slot, &card);
    if (result < 0) return result;
    result = CARDFindFile(card, name, &number);
    if (result < 0) return CARDPutControl(card, result);
    if (CARDIsOpen(card, number)) return CARDPutControl(card, kCardBusy);

    entry = &CARDGetDir(card)[number];
    card->mStartBlock = entry->mStartBlock;
    memset(entry, 0xFF, sizeof(CARDDirEntry));
    card->mOnApi = done ? done : CARDDefaultCallback;
    result = CARDUpdateDir(slot, CARDDeleteCallback);
    if (result < 0) CARDPutControl(card, result);
    return result;
}

s32 CARDDelete(s32 slot, const char* name) {
    s32 result = CARDDeleteAsync(slot, name, CARDSyncCallback);
    if (result < 0) return result;
    return CARDSync(slot);
}
