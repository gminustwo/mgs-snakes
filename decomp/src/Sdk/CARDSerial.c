#include "Sdk/CARDPriv.h"

s32 CARDGetSerialNo(s32 slot, u64* number) {
    CARDControl* card;
    CARDIdBlock* id;
    u64 code;
    s32 i;
    s32 result;
    if (slot < 0 || slot >= kCardSlots) return kCardFatal;
    result = CARDGetControl(slot, &card);
    if (result < 0) return result;
    id = (CARDIdBlock*)card->mWorkArea;
    code = 0;
    for (i = 0; i < (s32)sizeof(id->mSerial); i += sizeof(u64)) code ^= *(u64*)&id->mSerial[i];
    *number = code;
    return CARDPutControl(card, kCardReady);
}
