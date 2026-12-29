#include "Sdk/CARDPriv.h"
#include "Runtime/String.h"

/* The map of blocks. There are two copies: a change goes to the older one, which then is the good one. */

#define WORK_OFFSET(card, p) ((u32)p - (u32)((card)->mWorkArea))
#define IS_FILE_BLOCK(card, block) ((block) >= kCardSystemBlocks && (block) < (card)->mBlocks)

static inline u32 AddressOf(CARDControl* card, const void* block) {
    return WORK_OFFSET(card, block) / kCardBlockSize * card->mSectorSize;
}

u16* CARDGetFat(CARDControl* card) { return card->mFat; }

static inline u16* GoodFat(CARDControl* card) {
    u16* fat;
    fat = CARDGetFat(card);
    return fat;
}

static void CardFatWritten(s32 slot, s32 result) {
    CARDControl* card = &gCards[slot];
    CARDCallback callback;
    u16* first;
    u16* second;
    if (result >= 0) {
        first = (u16*)(card->mWorkArea + 3 * kCardBlockSize);
        second = (u16*)(card->mWorkArea + 4 * kCardBlockSize);
        if (card->mFat == first) {
            card->mFat = second;
            memcpy(second, first, kCardBlockSize);
        } else {
            card->mFat = first;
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

static void CardFatErased(s32 slot, s32 result) {
    CARDControl* card = &gCards[slot];
    CARDCallback callback;
    u16* fat;
    u32 address;
    if (result >= 0) {
        fat = CARDGetFat(card);
        address = AddressOf(card, fat);
        result = CARDWriteBlocks(slot, address, kCardBlockSize, fat, CardFatWritten);
        if (result >= 0) return;
    }
    if (!card->mOnApi) CARDPutControl(card, result);
    callback = card->mOnErase;
    if (callback) {
        card->mOnErase = NULL;
        callback(slot, result);
    }
}

s32 CARDAllocBlocks(s32 slot, u32 count, CARDCallback done) {
    CARDControl* card = &gCards[slot];
    u16* fat;
    u16 block;
    u16 start;
    u16 last;
    u16 looked;
    if (!card->mMounted) return kCardNoCard;
    fat = CARDGetFat(card);
    if (fat[kFatFree] < count) return kCardNoSpace;
    fat[kFatFree] -= count;
    start = kFatEnd;
    block = fat[kFatLast];
    looked = 0;
    while (count > 0) {
        if (card->mBlocks - kCardSystemBlocks < ++looked) return kCardBroken;
        block++;
        if (!IS_FILE_BLOCK(card, block)) block = kCardSystemBlocks;
        if (fat[block] == kFatEmpty) {
            if (start == kFatEnd) {
                start = block;
            } else {
                fat[last] = block;
            }
            fat[block] = kFatEnd;
            last = block;
            count--;
        }
    }
    fat[kFatLast] = block;
    card->mStartBlock = start;
    return CARDUpdateFat(slot, fat, done);
}

s32 CARDFreeChain(s32 slot, u16 block, CARDCallback done) {
    CARDControl* card = &gCards[slot];
    u16* fat;
    u16 next;
    if (!card->mMounted) return kCardNoCard;
    fat = GoodFat(card);
    while (block != kFatEnd) {
        if (!IS_FILE_BLOCK(card, block)) return kCardBroken;
        next = fat[block];
        fat[block] = kFatEmpty;
        block = next;
        fat[kFatFree]++;
    }
    return CARDUpdateFat(slot, fat, done);
}

s32 CARDUpdateFat(s32 slot, u16* fat, CARDCallback done) {
    CARDControl* card = &gCards[slot];
    fat[kFatVersion]++;
    CARDCheckSum(&fat[kFatVersion], kCardBlockSize - 2 * sizeof(u16), &fat[kFatSum], &fat[kFatSumOfInverse]);
    DCStoreRange(fat, kCardBlockSize);
    card->mOnErase = done;
    return CARDEraseSector(slot, AddressOf(card, fat), CardFatErased);
}
