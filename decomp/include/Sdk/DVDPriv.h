#ifndef SDK_DVDPRIV_H
#define SDK_DVDPRIV_H

#include "Sdk/DVD.h"
#include "Sdk/OS.h"

/* What the files of the disk drive's library share. */

/* The lowest layer (DVDLow.c) sends one command, whose end calls back from an interrupt. Lengths and places are in bytes. */
enum {                              /* why it calls back, as bits */
    kDvdDone = 1,
    kDvdError = 2,
    kDvdCoverClosed = 4,
    kDvdStopped = 8,
    kDvdTimeout = 16
};
typedef void (*DVDLowCallback)(u32 why);

void DVDLowInitWA(void);
void DVDInterrupt(s16 interrupt, OSContext* context);
void DVDLowSetWAType(u32 mode, u32 place);
/* All that return a value return 1. */
s32 DVDLowRead(void* to, u32 length, u32 offset, DVDLowCallback done);
s32 DVDLowSeek(u32 offset, DVDLowCallback done);
s32 DVDLowWaitCoverClose(DVDLowCallback done);
s32 DVDLowReadDiskID(void* to, DVDLowCallback done);
s32 DVDLowStopMotor(DVDLowCallback done);
s32 DVDLowRequestError(DVDLowCallback done);
s32 DVDLowInquiry(void* to, DVDLowCallback done);
s32 DVDLowAudioStream(u32 command, u32 length, u32 offset, DVDLowCallback done);
s32 DVDLowRequestAudioStatus(u32 command, DVDLowCallback done);
s32 DVDLowAudioBufferConfig(s32 on, u32 size, DVDLowCallback done);
void DVDLowReset(void);
s32 DVDLowBreak(void);
DVDLowCallback DVDLowClearCallback(void);       /* returns the old one */
s32 DVDLowIsOwnAlarm(const OSAlarm* alarm);

/* The orders that wait (DVDQueue.c). */
void DVDQueueClear(void);
s32 DVDQueuePush(s32 priority, DVDCommandBlock* block);
DVDCommandBlock* DVDQueuePop(void);             /* NULL if none waits */
s32 DVDQueueHasAny(void);
s32 DVDQueueRemove(DVDCommandBlock* block);

extern OSThreadQueue gDvdWaiting;               /* threads that wait for a read or a cancel to end */

/* What the disk has at 0x420. */
typedef struct DVDHeader {
    u32 mProgram;
    u32 mTable;                     /* 0x04  where the file table is on the disk */
    u32 mTableLength;
    u32 mTableMaxLength;
    void* mTableTo;                 /* 0x10 */
    u8 x14_[0xC];
} DVDHeader;
CHECK_SIZEOF(DVDHeader, 0x20);
enum { kDvdHeaderPlace = 0x420 };

void DVDLoadFileTable(void);                    /* DVDLoader.c */

/* Errors: the drive's own numbers, and two of the library's. */
enum { kErrorFromPort = 0x1234567, kErrorTimeout = 0x1234568 };
void DVDStoreError(u32 error);                  /* DVDError.c */
void DVDShowFatalMessage(void);                 /* DVDFatal.c */

#endif
