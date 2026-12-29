#include "Sdk/CARDPriv.h"
#include "Runtime/String.h"

/* The directory. There are two copies: a change goes to the older one, which then is the good one. */

#define WORK_OFFSET(card, p) ((u32)p - (u32)((card)->mWorkArea))

static inline u32 AddressOf(CARDControl* card, const void* block) {
    return WORK_OFFSET(card, block) / kCardBlockSize * card->mSectorSize;
}
static inline CARDDirEnd* EndOf(CARDDirEntry* dir) { return (CARDDirEnd*)&dir[kCardMostFiles]; }

CARDDirEntry* CARDGetDir(CARDControl* card) { return card->mDir; }

static void CardDirWritten(s32 slot, s32 result) {
    CARDControl* card = &gCards[slot];
    CARDCallback callback;
    CARDDirEntry* first;
    CARDDirEntry* second;
    if (result >= 0) {
        first = (CARDDirEntry*)(card->mWorkArea + 1 * kCardBlockSize);
        second = (CARDDirEntry*)(card->mWorkArea + 2 * kCardBlockSize);
        if (card->mDir == first) {
            card->mDir = second;
            memcpy(second, first, kCardBlockSize);
        } else {
            card->mDir = first;
            memcpy(first, second, kCardBlockSize);
        }
    }
    if (!card->mOnApi) CARDPutControl(card, result);
    callback = card->mOnErase;
    if (callback) {
        card->mOnErase = NULL;
        callback(slot, result);
    }
}

static void CardDirErased(s32 slot, s32 result) {
    CARDControl* card = &gCards[slot];
    CARDCallback callback;
    CARDDirEntry* dir;
    u32 address;
    if (result >= 0) {
        dir = CARDGetDir(card);
        address = AddressOf(card, dir);
        result = CARDWriteBlocks(slot, address, kCardBlockSize, dir, CardDirWritten);
        if (result >= 0) return;
    }
    if (!card->mOnApi) CARDPutControl(card, result);
    callback = card->mOnErase;
    if (callback) {
        card->mOnErase = NULL;
        callback(slot, result);
    }
}

s32 CARDUpdateDir(s32 slot, CARDCallback done) {
    CARDControl* card = &gCards[slot];
    CARDDirEntry* dir;
    CARDDirEnd* end;
    u32 address;
    if (!card->mMounted) return kCardNoCard;
    dir = CARDGetDir(card);
    end = EndOf(dir);
    end->mVersion++;
    CARDCheckSum(dir, kCardBlockSize - 2 * sizeof(u16), &end->mSum, &end->mSumOfInverse);
    DCStoreRange(dir, kCardBlockSize);
    card->mOnErase = done;
    address = AddressOf(card, dir);
    return CARDEraseSector(slot, address, CardDirErased);
}
