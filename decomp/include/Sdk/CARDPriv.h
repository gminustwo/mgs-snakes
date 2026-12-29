#ifndef SDK_CARDPRIV_H
#define SDK_CARDPRIV_H

#include "Sdk/CARD.h"
#include "Sdk/DSP.h"
#include "Sdk/DVD.h"
#include "Sdk/OS.h"

/* Inside the memory card library only. */

enum { kCardSlots = 2, kCardBlockSize = 0x2000, kCardSystemBlocks = 5 };
enum { kCardUnlocked = 1 };                 /* the bus is free again; a result only inside the library */
enum { kCardSegment = 0x200, kCardPage = 0x80 };    /* bytes of one read and of one write */
enum { kCardSteps = 2 };                    /* CARDControl.mStep: from here on it is the system block that is read */

/* The card's five system blocks, all copied into the work area: what it is, the directory twice and the map of blocks twice. */
typedef struct CARDIdBlock {
    u8 mSerial[32];         /* 0x000  the unlocked card's number under a cover made from the time, the time at 0x0C, settings */
    u16 mDevice;            /* 0x020 */
    u16 mSize;              /* 0x022  megabits */
    u16 mEncoding;          /* 0x024 */
    u8 x26_[0x1D6];
    u16 mSum;               /* 0x1FC */
    u16 mSumOfInverse;
} CARDIdBlock;
CHECK_SIZEOF(CARDIdBlock, 0x200);

/* CARDDirEntry.mPermission */
enum { kCardPublic = 4, kCardOfAll = 0x20, kCardOfCompany = 0x40 };

typedef struct CARDDirEntry {
    u8 mGame[4];            /* 0x00  0xFF in the first: no file */
    u8 mCompany[2];
    u8 x06_;
    u8 mBannerFormat;
    u8 mName[kCardNameSize];        /* 0x08 */
    u32 mTime;              /* 0x28 */
    u32 mIconStart;
    u16 mIconFormat;        /* 0x30 */
    u16 mIconSpeed;
    u8 mPermission;         /* 0x34 */
    u8 mCopies;
    u16 mStartBlock;        /* 0x36 */
    u16 mBlocks;            /* 0x38 */
    u8 x3a_[2];
    u32 mCommentStart;      /* 0x3C */
} CARDDirEntry;
CHECK_OFFSETOF(CARDDirEntry, mStartBlock, 0x36);
CHECK_SIZEOF(CARDDirEntry, 0x40);

typedef struct CARDDirEnd {         /* in the place of a 128th file */
    u8 x00_[0x3A];
    s16 mVersion;           /* 0x3A  the copy with the higher one is newer */
    u16 mSum;
    u16 mSumOfInverse;
} CARDDirEnd;
CHECK_SIZEOF(CARDDirEnd, 0x40);

/* The map of blocks: 16 bits for each, the number of the file's next block, 0xFFFF for its last. The system blocks' hold: */
enum { kFatSum, kFatSumOfInverse, kFatVersion, kFatFree, kFatLast };
enum { kFatEmpty = 0, kFatEnd = 0xFFFF };

typedef struct CARDControl {
    s32 mMounted;           /* 0x000 */
    s32 mResult;            /* 0x004  kCardBusy while something is done */
    u16 mSize;              /* 0x008  megabits */
    s32 mSectorSize;        /* 0x00C */
    u16 mBlocks;            /* 0x010 */
    s32 mLatency;           /* 0x014  bytes to send before a read answers */
    u8 mSerial[12];         /* 0x018 */
    s32 mStep;              /* 0x024  of mounting */
    s32 mFormatStep;        /* 0x028 */
    u32 mScramble;          /* 0x02C  state of the cover over what the card says before it is unlocked */
    DSPTask mTask;          /* 0x030  the sound processor works out the answer to the card */
    u8* mWorkArea;          /* 0x080  five blocks */
    CARDDirEntry* mDir;     /* 0x084  the good copies */
    u16* mFat;              /* 0x088 */
    OSThreadQueue mWaiting; /* 0x08C */
    u8 mCommand[9];         /* 0x094 */
    s32 mCommandLength;     /* 0x0A0 */
    u32 mDmaType;           /* 0x0A4 */
    s32 mRetries;           /* 0x0A8 */
    s32 mRepeat;            /* 0x0AC  segments or pages left */
    u32 mAddress;           /* 0x0B0  on the card */
    u8* mBuffer;            /* 0x0B4 */
    s32 mTransferred;       /* 0x0B8 */
    u16 mFreeEntry;         /* 0x0BC */
    u16 mStartBlock;        /* 0x0BE */
    CARDFileInfo* mFile;    /* 0x0C0 */
    CARDCallback mOnDetach; /* 0x0C4  the game's */
    CARDCallback mOnTransfer;       /* 0x0C8 */
    CARDCallback mOnExi;    /* 0x0CC  the card is done with erasing or writing */
    CARDCallback mOnApi;    /* 0x0D0 */
    CARDCallback mOnBlocks; /* 0x0D4  all of a CARDReadBlocks or CARDWriteBlocks */
    CARDCallback mOnErase;  /* 0x0D8 */
    CARDCallback mOnUnlock; /* 0x0DC  the bus is free */
    OSAlarm mAlarm;         /* 0x0E0  the card takes too long */
    u32 mId;                /* 0x108  what EXIGetID says */
    DVDDiskID* mDisk;       /* 0x10C  whose files may be opened */
} CARDControl;
CHECK_OFFSETOF(CARDControl, mTask, 0x30);
CHECK_OFFSETOF(CARDControl, mCommand, 0x94);
CHECK_OFFSETOF(CARDControl, mFile, 0xC0);
CHECK_OFFSETOF(CARDControl, mAlarm, 0xE0);
CHECK_SIZEOF(CARDControl, 0x110);
extern CARDControl gCards[kCardSlots];
extern DVDDiskID gCardAnyDisk;              /* with this one all files may be opened */
extern u16 gCardAllowedDevice;              /* 0xFFFF: none but memory cards */
extern u8 gCardPermissions;                 /* the bits of a file's mPermission that count */

/* CARDBios */
void CARDDefaultCallback(s32 slot, s32 result);             /* does nothing */
void CARDSyncCallback(s32 slot, s32 result);                /* wakes the thread in CARDSync */
void CARDPulledOut(s32 slot, OSContext* context);
void CARDExiInterrupt(s32 slot, OSContext* context);
void CARDBusFree(s32 slot, OSContext* context);
s32 CARDEnableInterrupt(s32 slot, s32 on);
s32 CARDReadStatus(s32 slot, u8* status);
s32 CARDClearStatus(s32 slot);
s32 CARDReadSegment(s32 slot, CARDCallback done);
s32 CARDWritePage(s32 slot, CARDCallback done);
s32 CARDEraseSector(s32 slot, u32 address, CARDCallback done);
u16 CARDGetFontEncode(void);
void CARDSetDisk(DVDDiskID* disk);                          /* NULL for gCardAnyDisk */
s32 CARDGetControl(s32 slot, CARDControl** out);            /* takes the card for one job; kCardReady if it is free */
s32 CARDPutControl(CARDControl* card, s32 result);          /* gives it back, returns the result */
s32 CARDSync(s32 slot);                                     /* waits for the result */

/* CARDUnlock */
s32 CARDUnlock(s32 slot, u8* serial);

/* CARDRdwr */
s32 CARDReadBlocks(s32 slot, u32 address, s32 size, void* to, CARDCallback done);
s32 CARDWriteBlocks(s32 slot, u32 address, s32 size, void* from, CARDCallback done);

/* CARDBlock */
u16* CARDGetFat(CARDControl* card);
s32 CARDAllocBlocks(s32 slot, u32 count, CARDCallback done);            /* the first one: mStartBlock */
s32 CARDFreeChain(s32 slot, u16 block, CARDCallback done);
s32 CARDUpdateFat(s32 slot, u16* fat, CARDCallback done);

/* CARDDir */
CARDDirEntry* CARDGetDir(CARDControl* card);
s32 CARDUpdateDir(s32 slot, CARDCallback done);

/* CARDCheck */
void CARDCheckSum(void* data, s32 size, u16* sum, u16* sumOfInverse);
s32 CARDVerify(CARDControl* card);
s32 CARDCheckAsync(s32 slot, s32* transferred, CARDCallback done);

/* CARDMount */
void CARDMountCallback(s32 slot, s32 result);
s32 CARDMountAsync(s32 slot, void* workArea, CARDCallback detached, CARDCallback done);
void CARDDoUnmount(s32 slot, s32 result);

/* CARDFormat */
s32 CARDFormatAsync(s32 slot, u16 encoding, CARDCallback done);

/* CARDOpen */
s32 CARDIsNamed(const CARDDirEntry* entry, const char* name);
s32 CARDMayAccess(CARDControl* card, CARDDirEntry* entry);  /* kCardReady, kCardNoFile or kCardNoPermission: is it this game's? */
s32 CARDMayWrite(CARDControl* card, CARDDirEntry* entry);   /* the same, or its permissions let this game write */
s32 CARDMayRead(CARDControl* card, CARDDirEntry* entry);    /* the same, or all games may read it */
s32 CARDFindFile(CARDControl* card, const char* name, s32* number);
s32 CARDIsOpen(CARDControl* card, s32 number);              /* a guess: always no */

/* CARDCreate */
s32 CARDCreateAsync(s32 slot, const char* name, u32 size, CARDFileInfo* file, CARDCallback done);

/* CARDRead */
s32 CARDSeek(CARDFileInfo* file, s32 length, s32 offset, CARDControl** out);        /* to a place in the file; takes the card */
s32 CARDReadAsync(CARDFileInfo* file, void* to, s32 length, s32 offset, CARDCallback done);

/* CARDWrite */
s32 CARDWriteAsync(CARDFileInfo* file, const void* from, s32 length, s32 offset, CARDCallback done);

/* CARDDelete */
s32 CARDDeleteAsync(s32 slot, const char* name, CARDCallback done);

/* CARDStat */
void CARDFindIcons(CARDDirEntry* entry, CARDStat* status);  /* where the banner, the icons and the data are in the file */
s32 CARDSetStatusAsync(s32 slot, s32 file, CARDStat* status, CARDCallback done);

/* CARDRename */
s32 CARDRenameAsync(s32 slot, const char* from, const char* to, CARDCallback done);

#endif
