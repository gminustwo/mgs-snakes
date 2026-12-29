#ifndef SDK_CARD_H
#define SDK_CARD_H

#include "types.h"

/* The console's library for memory cards, as far as it is called. */

enum {
    kCardMostFiles = 127,
    kCardNameSize = 32,
    kCardWorkSize = 0xA000                  /* what the library needs for a card that is mounted */
};

/* What its functions return; 0 or more: it worked. */
enum {
    kCardReady = 0,
    kCardBusy = -1,
    kCardWrongDevice = -2,                  /* something else is in the slot */
    kCardNoCard = -3,
    kCardNoFile = -4,
    kCardIoError = -5,
    kCardBroken = -6,                       /* it must be formatted */
    kCardExists = -7,
    kCardNoEntry = -8,
    kCardNoSpace = -9,
    kCardNoPermission = -10,
    kCardLimit = -11,                       /* past the file's end */
    kCardNameTooLong = -12,
    kCardWrongEncoding = -13,               /* formatted by a console of another region */
    kCardCanceled = -14,
    kCardFatal = -128
};

typedef void (*CARDCallback)(s32 slot, s32 result);

typedef struct CARDFileInfo {
    s32 mSlot;                              /* 0x00 */
    s32 mFile;                              /* 0x04 */
    s32 mOffset;                            /* 0x08 */
    s32 mLength;                            /* 0x0C */
    u16 mBlock;                             /* 0x10 */
} CARDFileInfo;
CHECK_SIZEOF(CARDFileInfo, 0x14);

typedef struct CARDStat {
    char mName[kCardNameSize];              /* 0x00 */
    u32 mLength;                            /* 0x20 */
    u32 mTime;                              /* 0x24  seconds since 2000 */
    char mGame[4];                          /* 0x28 */
    char mCompany[2];                       /* 0x2C */
    u8 mBannerFormat;                       /* 0x2E  bits 0-1: 1: 8 bits and a palette, 2: 16 bits; bit 2: the icons go back and forth */
    u32 mIconStart;                         /* 0x30  where the pictures are in the file */
    u16 mIconFormat;                        /* 0x34  two bits for each icon */
    u16 mIconSpeed;                         /* 0x36  two bits for each, 0: there is none */
    u32 mCommentStart;                      /* 0x38 */
    u32 mBannerOffset, mBannerPalette;      /* 0x3C */
    u32 mIconOffset[8];                     /* 0x44 */
    u32 mIconPalette;                       /* 0x64 */
    u32 mDataOffset;                        /* 0x68 */
} CARDStat;
CHECK_OFFSETOF(CARDStat, mIconStart, 0x30);
CHECK_SIZEOF(CARDStat, 0x6C);

void CARDInit(void);                                                                /* 80039A10 */
s32 CARDFreeBlocks(s32 slot, s32* bytes, s32* files);                               /* 80039C18  how much more there is room for */
s32 CARDGetSectorSize(s32 slot, u32* size);                                         /* 80039D68 */
s32 CARDCheck(s32 slot);
s32 CARDProbeEx(s32 slot, s32* megabits, s32* sectorSize);                          /* 8003CA50 */
s32 CARDMount(s32 slot, void* work, CARDCallback removed);
s32 CARDUnmount(s32 slot);
s32 CARDFormat(s32 slot);                                                           /* 8003DBE0 */
s32 CARDOpen(s32 slot, const char* name, CARDFileInfo* file);                       /* 8003E0A8 */
s32 CARDClose(CARDFileInfo* file);
s32 CARDCreate(s32 slot, const char* name, u32 size, CARDFileInfo* file);
s32 CARDRead(CARDFileInfo* file, void* to, s32 size, s32 offset);
s32 CARDWrite(CARDFileInfo* file, const void* from, s32 size, s32 offset);
s32 CARDDelete(s32 slot, const char* name);
s32 CARDGetStatus(s32 slot, s32 file, CARDStat* status);                            /* 8003F19C */
s32 CARDSetStatus(s32 slot, s32 file, CARDStat* status);
s32 CARDRename(s32 slot, const char* from, const char* to);                         /* 8003F668 */
s32 CARDGetSerialNo(s32 slot, u64* number);                                         /* 8003F6B0  another one for every card */

#endif
