#ifndef SDK_OS_H
#define SDK_OS_H

#include "types.h"
#include "Sdk/PPCArch.h"

/* The console's operating system library, as far as it is called so far. */

typedef struct OSThread OSThread;               /* its fields: below */

typedef struct OSThreadQueue {
    OSThread* mHead;
    OSThread* mTail;
} OSThreadQueue;

typedef struct OSSemaphore {
    volatile s32 mCount;            /* 0x0 */
    OSThreadQueue mQueue;           /* 0x4 */
} OSSemaphore;

typedef struct OSMessageQueue {
    OSThreadQueue mSenders;         /* 0x00 */
    OSThreadQueue mReceivers;       /* 0x08 */
    void** mMessages;               /* 0x10 */
    s32 mSize;                      /* 0x14 */
    s32 mFirst;                     /* 0x18 */
    s32 mUsed;                      /* 0x1C */
} OSMessageQueue;
CHECK_SIZEOF(OSMessageQueue, 0x20);

s32 OSCreateThread(OSThread* thread, void* (*fn)(void*), void* argument, void* stackEnd, u32 stackSize, s32 priority, u16 flags);
s32 OSResumeThread(OSThread* thread);
s32 OSSuspendThread(OSThread* thread);
void OSInitSemaphore(OSSemaphore* semaphore, s32 count);
s32 OSWaitSemaphore(OSSemaphore* semaphore);
s32 OSSignalSemaphore(OSSemaphore* semaphore);
void OSInitMessageQueue(OSMessageQueue* queue, void** messages, s32 size);
s32 OSSendMessage(OSMessageQueue* queue, void* message, s32 wait);
s32 OSReceiveMessage(OSMessageQueue* queue, void** message, s32 wait);
void DCInvalidateRange(void* at, u32 size);
void DCFlushRange(void* at, u32 size);
void DCStoreRangeNoSync(const void* at, u32 size);      /* 8001DAD8  PPCSync has to follow */
void DCStoreRange(void* at, u32 size);
void LCEnable(void);                            /* the locked half of the data cache, 16 KB at 0xE0000000 */
void LCDisable(void);
u32 LCLoadData(void* to, void* from, u32 size);     /* starts to copy into it; how many transfers that takes */
void LCQueueWait(u32 left);                     /* 8001DD58  until no more than that many transfers are waiting */
void OSPanic(const char* file, s32 line, const char* format, ...);
void ExitProcess(void);                          /* 80024F24  stops for good */
void OSRegisterVersion(const char* text);        /* prints it: every library has one */
s32 OSDisableInterrupts(void);                  /* returns whether they were on */
s32 OSRestoreInterrupts(s32 on);

/* what a thread or an exception leaves behind of the processor */
typedef struct OSContext {
    u32 mGpr[32];
    u32 mCr, mLr, mCtr, mXer;       /* 0x080 */
    f64 mFpr[32];                   /* 0x090 */
    u32 x190_;
    u32 mFpscr;                     /* 0x194 */
    u32 mSrr0;                      /* 0x198  the instruction that was interrupted */
    u32 mSrr1;                      /* 0x19C  the machine state there */
    u16 mMode;
    u16 mState;                     /* 0x1A2  1: the float registers are saved, 2: stopped by an exception */
    u32 mGqr[8];
    u32 x1c4_;
    f64 mPsf[32];                   /* 0x1C8  the second halves of the paired singles */
} OSContext;
CHECK_OFFSETOF(OSContext, mSrr0, 0x198);
CHECK_SIZEOF(OSContext, 0x2C8);

typedef struct OSThreadLink {
    OSThread* mNext;
    OSThread* mPrev;
} OSThreadLink;

/* A lock that its owner can take several times. */
typedef struct OSMutex {
    OSThreadQueue mWaiting;         /* 0x00 */
    OSThread* mOwner;               /* 0x08  NULL: it is free */
    s32 mCount;                     /* 0x0C  how often the owner has taken it */
    struct OSMutex* mNext;          /* 0x10  in the owner's list */
    struct OSMutex* mPrev;
} OSMutex;
CHECK_SIZEOF(OSMutex, 0x18);

typedef struct OSMutexQueue {
    OSMutex* mHead;
    OSMutex* mTail;
} OSMutexQueue;

enum { kThreadFree = 0, kThreadReady = 1, kThreadRunning = 2, kThreadWaiting = 4, kThreadFinished = 8 };    /* OSThread::mState */
enum { kThreadDetached = 1 };       /* mFlags: nobody will ask for its result */

struct OSThread {
    OSContext mContext;
    u16 mState;                     /* 0x2C8 */
    u16 mFlags;                     /* 0x2CA */
    s32 mSuspended;                 /* 0x2CC  how many times */
    s32 mPriority;                  /* 0x2D0  0 comes first; raised while a more urgent thread waits for its lock */
    s32 mOwnPriority;               /* 0x2D4 */
    void* mResult;                  /* 0x2D8 */
    OSThreadQueue* mQueue;          /* 0x2DC  the one it stands in */
    OSThreadLink mInQueue;          /* 0x2E0 */
    OSThreadQueue mJoining;         /* 0x2E8  those that wait for its end */
    OSMutex* mWanted;               /* 0x2F0  the lock it waits for */
    OSMutexQueue mHeld;             /* 0x2F4 */
    OSThreadLink mInAll;            /* 0x2FC */
    u8* mStackTop;                  /* 0x304  where it begins, */
    u32* mStackEnd;                 /* 0x308  and its far end: a mark there shows an overflow */
    s32 mError;                     /* 0x30C  (a guess) */
    void* x310_[2];
};
CHECK_OFFSETOF(OSThread, mState, 0x2C8);
CHECK_OFFSETOF(OSThread, mWanted, 0x2F0);
CHECK_SIZEOF(OSThread, 0x318);

void OSInitThreads(void);                       /* 80023834  makes the running program the first thread */
void OSInitThreadQueue(OSThreadQueue* queue);   /* 8002398C */
OSThread* OSGetCurrentThread(void);             /* 8002399C */
s32 OSDisableScheduler(void);                   /* 800239A8  both: how many times it was off before */
s32 OSEnableScheduler(void);                    /* 800239E8 */
s32 OSGetEffectivePriority(OSThread* thread);
void OSRaisePriority(OSThread* thread, s32 priority);   /* 80023C8C  the owner of a lock, and who it waits for */
void OSReschedule(void);
void OSYieldThread(void);
void OSExitThread(void* result);
void OSCancelThread(OSThread* thread);
void OSSleepThread(OSThreadQueue* queue);
void OSWakeupThread(OSThreadQueue* queue);      /* all that wait there */
void OSFillStack(u8 value);                     /* 800249E0  the unused part of the running thread's stack */
void OSInitMutex(OSMutex* mutex);               /* 800219A4 */
void OSLockMutex(OSMutex* mutex);               /* 800219DC */
void OSUnlockMutex(OSMutex* mutex);             /* 80021AB8 */
void OSUnlockAllMutex(OSThread* thread);
s32 OSGetSemaphoreCount(OSSemaphore* semaphore);        /* 800235D8 */
s32 OSEnableInterrupts(void);
void OSInitInterrupts(void);
void OSInitSystemCall(void);                    /* 800237CC */

void OSClearContext(OSContext* context);
void OSSetCurrentContext(OSContext* context);

typedef void (*OSInterruptHandler)(s16 interrupt, OSContext* context);
OSInterruptHandler OSSetInterruptHandler(s16 interrupt, OSInterruptHandler handler);     /* 800206CC  returns the one before */
u32 OSUnmaskInterrupts(u32 mask);                /* lets them through; returns the mask before */
OSInterruptHandler OSGetInterruptHandler(s16 interrupt);
u32 OSMaskInterrupts(u32 mask);                  /* bit 31 - n stands for interrupt n */

struct OSAlarm;
typedef void (*OSAlarmHandler)(struct OSAlarm* alarm, OSContext* context);
typedef struct OSAlarm {
    OSAlarmHandler mHandler;        /* 0x00  NULL while it is not set */
    u32 x4_;
    s64 mTime;                      /* 0x08 */
    struct OSAlarm* mPrev;          /* 0x10 */
    struct OSAlarm* mNext;          /* 0x14 */
    s64 mPeriod;                    /* 0x18  0 for once */
    s64 mStart;                     /* 0x20 */
} OSAlarm;
CHECK_SIZEOF(OSAlarm, 0x28);

void OSSetAlarm(OSAlarm* alarm, s64 delay, OSAlarmHandler handler);
void OSCancelAlarm(OSAlarm* alarm);
u32 OSGetConsoleType(void);
u32 OSGetDIConfig(void);                         /* 8001CB7C */
void OSInitAlarm(void);
void OSCreateAlarm(OSAlarm* alarm);

void OSInit(void);
void OSInitFloats(void);                                    /* 8001C0D0 */
extern s64 gOSStartTime;                                    /* 8027E030 */
extern s32 lbl_8027E004;                                    /* (a guess) the drive has a program of its own, so leave it alone; never set */
extern s32 lbl_8027E028;                                    /* (a guess) the program is the console's own menu; never set */
extern u32 gFpscrEnableBits;                                /* 8027DE10  which float errors count */
void OSInitPairedSingles(void);
typedef void (*OSExceptionHandler)(u8 exception, OSContext* context);
OSExceptionHandler OSSetExceptionHandler(u8 exception, OSExceptionHandler handler);     /* returns the one before */
OSExceptionHandler OSGetExceptionHandler(u8 exception);
void OSDefaultExceptionHandler(u8 exception, OSContext* context);
typedef void (*OSErrorHandler)(u16 error, OSContext* context, ...);
extern OSErrorHandler gErrorHandlers[17];                   /* 801EE4B0 */
OSErrorHandler OSSetErrorHandler(u16 error, OSErrorHandler handler);        /* the exceptions, and 16: a float that went wrong */
void OSUnhandledException(u8 exception, OSContext* context, u32 dsisr, u32 dar);

void OSLoadFpuRegisters(u32 unused, OSContext* context);
void OSSaveFpuRegisters(u32 unused, u32 unused2, OSContext* context);
void OSSaveFpuContext(OSContext* context);
OSContext* OSGetCurrentContext(void);
u32 OSSaveContext(OSContext* context);                      /* 0 now, 1 when it is loaded again */
void OSLoadContext(OSContext* context);                     /* never returns */
u32 OSGetStackPointer(void);
void OSCallOnStack(void (*function)(void), void* stackEnd);
void OSInitContext(OSContext* context, u32 start, u32 stack);
void OSDumpContext(const OSContext* context);
void OSInitContexts(void);

void OSInitCache(void);
void DCFlushRangeNoSync(void* at, u32 size);
void ICInvalidateRange(void* at, u32 size);
void ICFlashInvalidate(void);
void OSInitAudioSystem(void);
void OSStopAudioSystem(void);

/* The memory nobody has yet, and heaps in it. */
void* OSGetArenaHi(void);
void* OSGetArenaLo(void);
void OSSetArenaHi(void* hi);
void OSSetArenaLo(void* lo);
void* OSAllocFromArenaLo(u32 size, u32 align);
void* OSInitAlloc(void* lo, void* hi, s32 heaps);           /* returns what is left after its list of heaps */
s32 OSCreateHeap(void* lo, void* hi);
s32 OSSetCurrentHeap(s32 heap);                             /* returns the one before */
extern volatile s32 gOSCurrentHeap;                         /* 8027DE00  -1: none */
void* OSAllocFromHeap(s32 heap, u32 size);
void OSFreeToHeap(s32 heap, void* memory);
void OSDumpHeap(s32 heap);

typedef struct OSCalendarTime {
    s32 mSecond, mMinute, mHour;    /* 0x00 */
    s32 mDay, mMonth, mYear;        /* 0x0C */
    s32 mWeekDay, mYearDay;         /* 0x18 */
    s32 mMilli, mMicro;             /* 0x20  thousandths, and thousandths of those */
} OSCalendarTime;
CHECK_SIZEOF(OSCalendarTime, 0x28);

s64 OSGetTime(void);                                        /* 80024A8C  the time now */
u32 OSGetTick(void);                                        /* 80024AA4  the lower half of it */
s64 OSGetSystemTime(void);                                  /* since the console was made, whatever the clock is set to */
void OSTicksToCalendarTime(s64 time, OSCalendarTime* to);

/* Measures how long something takes, in total and at least and at most. */
typedef struct OSStopwatch {
    const char* mName;              /* 0x00 */
    u32 mCount;                     /* 0x04 */
    s64 mTotal;                     /* 0x08 */
    s64 mShortest;                  /* 0x10 */
    s64 mLongest;                   /* 0x18 */
    s64 mStart;                     /* 0x20 */
    s32 mRuns;                      /* 0x28 */
} OSStopwatch;
CHECK_SIZEOF(OSStopwatch, 0x30);

void OSInitStopwatch(OSStopwatch* watch, const char* name);
void OSStartStopwatch(OSStopwatch* watch);
void OSStopStopwatch(OSStopwatch* watch);
s64 OSCheckStopwatch(OSStopwatch* watch);                   /* the total so far */
void OSResetStopwatch(OSStopwatch* watch);                  /* 80023784 */


void OSReport(const char* format, ...);

void* fn_8004DD4C(u32 size, s32 mustWork, const char* file, s32 line);      /* memory, by the function that lbl_8020E588 points at */


/* What the clock's chip keeps while the console is off. */
typedef struct OSSram {
    u16 mSum;
    u16 mSumOfInverse;
    u32 x04_[2];
    u32 mCounterBias;               /* 0x0C */
    s8 mDisplayOffset;              /* 0x10  moves the picture to the side */
    u8 x11_;
    u8 mLanguage;
    u8 mFlags;                      /* 0x13 */
} OSSram;
CHECK_SIZEOF(OSSram, 0x14);

extern u32 gLastInterruptPlace;             /* 8027E06C  what the last interrupt of a device broke into, */
extern s16 gLastInterrupt;                  /* 8027E070  which it was, */
extern s64 gLastInterruptTime;              /* 8027E078  and when */
void OSInitMemory(void);                    /* 8002188C  its protection, and how much of it there is */
void OSInitModules(void);                   /* 800214B0 */
void DBInit(void);
void DBPrintf(const char* format, ...);     /* 80024FE0  for a debugger; prints nothing */

/* A module: a program that is linked while it runs (a .rel file). In the file every pointer is still an offset. */
typedef struct OSSection {
    u32 mStart;                     /* 0: it is not in the file; the lowest bit: code */
    u32 mSize;
} OSSection;

typedef struct OSRelocation {
    u16 mSkip;                      /* from the last place to this one */
    u8 mType;
    u8 mSection;
    u32 mAddend;
} OSRelocation;
CHECK_SIZEOF(OSRelocation, 8);

typedef struct OSImport {
    u32 mId;                        /* the module it is about; 0: the main program */
    OSRelocation* mRelocations;
} OSImport;

typedef struct OSModule {
    u32 mId;
    struct OSModule* mNext;
    struct OSModule* mPrev;
    u32 mSectionCount;              /* 0x0C */
    OSSection* mSections;
    u32 mName;                      /* 0x14 */
    u32 mNameSize;
    u32 mVersion;                   /* 0x1C */
    u32 mBssSize;                   /* 0x20 */
    u32 mRelocations;
    OSImport* mImports;             /* 0x28 */
    u32 mImportSize;
    u8 mPrologSection;              /* 0x30  where the three functions are; 0: there is none */
    u8 mEpilogSection;
    u8 mUnresolvedSection;
    u8 mBssSection;
    u32 mProlog;                    /* 0x34 */
    u32 mEpilog;
    u32 mUnresolved;
    u32 mAlign;                     /* 0x40  version 2 and up */
    u32 mBssAlign;
    u32 mFixSize;                   /* 0x48  version 3: where what isn't needed after linking begins */
} OSModule;
CHECK_SIZEOF(OSModule, 0x4C);

s32 OSLink(OSModule* module, void* bss);                    /* 0: a version it doesn't know, or not aligned */

/* Starting the console again, and its settings. */

typedef struct OSResetFunction {
    s32 (*mFunction)(s32 last);     /* asked until it returns 1; the last time everything stops for good */
    u32 mPriority;
    struct OSResetFunction* mNext;  /* 0x8 */
    struct OSResetFunction* mPrev;
} OSResetFunction;
CHECK_SIZEOF(OSResetFunction, 0x10);

enum { kResetRestart, kResetHot, kResetShutdown };          /* the program again, the console, (a guess) nothing after it */

void OSRegisterResetFunction(OSResetFunction* function);
s32 CallResetFunctions(s32 last);                           /* 80021FD0  0: one of them is not ready yet */
void OSResetSystem(s32 how, u32 code, s32 toMenu);          /* 8002211C */
void OSDoHotReset(u32 code);
void OSReboot(u32 code, s32 toMenu);                        /* 80021C0C */
u32 OSGetResetCode(void);                                   /* 800223D4 */
s32 OSGetResetButtonState(void);                            /* 800224F8 */

/* What the clock's chip keeps while the console is off, 64 bytes in all: an OSSram, and this behind it. */
enum { kSramStereo = 4, kSramMenuNext = 0x40, kSramProgressive = 0x80 };                /* OSSram::mFlags; the lowest two bits: the video mode */
typedef struct OSSramEx {
    u8 mFlashId[2][12];             /* 0x00  of the memory cards last seen */
    u32 mKeyboardId;                /* 0x18 */
    u16 mPadIds[4];                 /* 0x1C  of the wireless controllers */
    u8 mDiscError;                  /* 0x24 */
    u8 x25_;
    u8 mFlashIdSums[2];             /* 0x26 */
    u16 mGbsMode;                   /* 0x28  (a guess) */
    u8 x2a_[2];
} OSSramEx;
CHECK_SIZEOF(OSSramEx, 0x2C);

void OSInitSram(void);
OSSram* OSLockSram(void);                                   /* 80022A44  NULL if somebody has it already */
OSSramEx* OSLockSramEx(void);
s32 OSUnlockSram(s32 changed);                              /* 80022E38 */
s32 OSUnlockSramEx(s32 changed);                            /* 80022E5C */
s32 OSSyncSram(void);                                       /* 80022E80  whether all is written */
s32 OSReadRom(void* to, u32 size, u32 offset);              /* 80022E90  the console's own ROM (our name) */
u32 OSGetSoundMode(void);                                   /* 80022FB4  0: mono, 1: stereo */
void OSSetSoundMode(u32 mode);                              /* 80023034 */
u32 OSGetProgressiveMode(void);                             /* 800230D8 */
void OSSetProgressiveMode(u32 on);                          /* 80023148 */
u8 OSGetLanguage(void);                                     /* 800231EC */
u16 OSGetWirelessId(s32 channel);                           /* 80023258 */
void OSSetWirelessId(s32 channel, u16 id);                  /* 800232DC */
u16 OSGetGbsMode(void);                                     /* 80023388  (a guess) */
void OSSetGbsMode(u16 mode);                                /* 800233F8  (a guess) */

/* At 0x80000000, written by what loaded the program. */
typedef struct OSBootInfo {
    u8 x00_[0x20];                  /* 0x00  a DVDDiskID */
    u32 mMagic;                     /* 0x20  0x0D15EA5E from the console's loader, 0xE5207C22 from a debugger */
    u32 mVersion;
    u32 mMemorySize;                /* 0x28 */
    u32 mConsoleType;               /* 0x2C */
    void* mArenaLo;                 /* 0x30 */
    void* mArenaHi;                 /* 0x34 */
    void* mFileTable;               /* 0x38  the disk's names */
    u32 mFileTableMaxLength;        /* 0x3C */
} OSBootInfo;
CHECK_SIZEOF(OSBootInfo, 0x40);
u16 OSGetFontEncode(void);                                  /* 1: Japanese */

/* The console's own font: this, the letters' widths, and pictures of many letters, four shades of gray, in tiles of 8 x 8. */
typedef struct OSFontHeader {
    u8 m00[0xE];
    u16 mLineHeight;                /* 0x0E */
    u16 mCellWidth;                 /* 0x10  a letter's place in a picture */
    u16 mCellHeight;
    u32 mSheetSize;                 /* 0x14  bytes, with four bits for a pixel: they take half */
    u16 m18;
    u16 mColumns;                   /* 0x1A  letters in a picture */
    u16 mRows;
    u16 mSheetWidth;                /* 0x1E  pixels */
    u16 mSheetHeight;               /* 0x20  (a guess) */
    u16 mWidths;                    /* 0x22  from here to the widths */
    u32 mSheets;                    /* 0x24  and to the pictures */
    u32 m28;
    u8 mShades[4];                  /* 0x2C  both halves of a byte the same */
} OSFontHeader;
CHECK_SIZEOF(OSFontHeader, 0x30);
u32 OSLoadFont(OSFontHeader* font, void* work);             /* 80020048  its size unpacked, 0: it isn't there */
/* 8002037C  draws the text's first letter into a picture with four bits for a pixel; what follows the letter in the text */
const char* OSGetFontTexel(const char* text, void* image, s32 x, s32 lineWidth, s32* width);
struct GXColor;
void OSFatal(struct GXColor letters, struct GXColor back, const char* text);   /* 8001F47C  shows that and stands still: with Sdk/GX.h */

#endif
