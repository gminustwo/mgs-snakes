#ifndef SDK_DVD_H
#define SDK_DVD_H

#include "types.h"

/* The library's truth values. The module's own declarations gave them 8 bits: its files define DVD_BOOL as u8 on top. */
#ifndef DVD_BOOL
#define DVD_BOOL s32
#endif

/* What a disk begins with. */
typedef struct DVDDiskID {
    char mGame[4];                  /* 0x0 */
    char mCompany[2];               /* 0x4 */
    u8 mDisk;                       /* 0x6  from 0 */
    u8 mVersion;                    /* 0x7 */
    u8 mStreaming;                  /* 0x8 */
    u8 mStreamingBuffer;            /* 0x9 */
    u8 x0a_[0x16];
} DVDDiskID;
CHECK_SIZEOF(DVDDiskID, 0x20);

/* One order for the drive. */
struct DVDCommandBlock;
typedef void (*DVDCommandCallback)(s32 result, struct DVDCommandBlock* block);
typedef struct DVDCommandBlock {
    struct DVDCommandBlock* mNext;  /* 0x00  in the queue of its priority */
    struct DVDCommandBlock* mPrev;
    u32 mCommand;                   /* 0x08 */
    s32 mStatus;                    /* 0x0C  0 when it is done, 1 while it runs, 2 to 11 and -1: see DVD.c */
    u32 mOffset;                    /* 0x10 */
    u32 mLength;
    void* mTo;                      /* 0x18 */
    u32 mPartLength;                /* 0x1C  of what the drive does now */
    u32 mDoneLength;                /* 0x20 */
    DVDDiskID* mDisk;
    DVDCommandCallback mDone;       /* 0x28 */
    u32 mUserData;
} DVDCommandBlock;
CHECK_SIZEOF(DVDCommandBlock, 0x30);

struct DVDFileInfo;
typedef void (*DVDCallback)(s32 result, struct DVDFileInfo* file);

typedef struct DVDFileInfo {
    DVDCommandBlock mBlock;         /* 0x00 */
    u32 mStart;                     /* 0x30 */
    u32 mLength;                    /* 0x34 */
    DVDCallback mCallback;          /* 0x38 */
} DVDFileInfo;
CHECK_SIZEOF(DVDFileInfo, 0x3C);

void DVDInit(void);

/* Files by name. */
void DVDFsInit(void);
s32 DVDConvertPathToEntrynum(const char* path);             /* 80027324  -1 if there is no such file */
DVD_BOOL DVDFastOpen(s32 entry, DVDFileInfo* file);         /* 80027618 */
DVD_BOOL DVDOpen(const char* path, DVDFileInfo* file);
DVD_BOOL DVDClose(DVDFileInfo* file);
DVD_BOOL DVDGetCurrentDir(char* path, u32 size);
DVD_BOOL DVDReadAsyncPrio(DVDFileInfo* file, void* to, s32 size, s32 offset, DVDCallback callback, s32 priority);
s32 DVDReadPrio(DVDFileInfo* file, void* to, s32 size, s32 offset, s32 priority);       /* 80027A8C  waits; the length, -1 or -3 */

/* Orders for the drive. The ones that take a callback return at once. */
DVD_BOOL DVDReadAbsAsyncPrio(DVDCommandBlock* block, void* to, s32 size, u32 offset, DVDCommandCallback done, s32 priority);    /* 800297B4 */
DVD_BOOL DVDLoaderReadAsync(DVDCommandBlock* block, void* to, s32 size, u32 offset, DVDCommandCallback done);       /* 80029890  before the disk is known (our name) */
DVD_BOOL DVDReadDiskID(DVDCommandBlock* block, DVDDiskID* id, DVDCommandCallback done);     /* 80029960 */
DVD_BOOL DVDCancelStreamAsync(DVDCommandBlock* block, DVDCommandCallback done);     /* 80029A34 */
DVD_BOOL DVDChangeDiskAsync(DVDCommandBlock* block, DVDDiskID* id, DVDCommandCallback done);    /* 80029AF0  waits for that disk */
DVD_BOOL DVDInquiryAsync(DVDCommandBlock* block, void* to, DVDCommandCallback done);    /* 80029C00  what drive it is, 32 bytes */
void DVDReset(void);                                        /* 80029CD0 */
s32 DVDGetCommandBlockStatus(const DVDCommandBlock* block);     /* 80029D14  its mStatus, 1 also with the cover just closed */
s32 DVDGetDriveStatus(void);                                /* 80029D60  0: done, 4: no disk, 5: open, 6: wrong disk, 7: stopped */
DVD_BOOL DVDSetAutoInvalidation(DVD_BOOL on);               /* 80029E0C  whether reads throw the cache's copy away; returns the old one */
void DVDResume(void);                                       /* 80029E1C */
DVD_BOOL DVDCancelAsync(DVDCommandBlock* block, DVDCommandCallback done);       /* 80029E6C */
s32 DVDCancel(DVDCommandBlock* block);                      /* 8002A0E8  waits */
DVD_BOOL DVDCheckDisk(void);                                /* 8002A1C0  whether there is a disk, or none needed */
void DVDPrepareForReset(DVDCommandCallback done);           /* 8002A2B8  stops everything (our name) */

DVDDiskID* DVDGetCurrentDiskID(void);
DVDDiskID* fn_8004DB8C(void);                               /* the disk the game was started from */
DVD_BOOL DVDCompareDiskID(const DVDDiskID* a, const DVDDiskID* b);      /* a number or version of 0xFF fits any */
DVD_BOOL DVDSetAutoFatalMessaging(DVD_BOOL on);             /* 8002A920  a text on the screen for an error of the drive; returns the old one */
struct OSAlarm;
s32 DVDIsOwnAlarm(const struct OSAlarm* alarm);              /* 8002A3D4  one that must stay when all others are cancelled (our name) */

extern u32 gDvdLongNames;                                   /* 8027E13C  names may be longer than 8.3 characters */

#endif
