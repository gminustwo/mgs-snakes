#ifndef RUNTIME_TRK_H
#define RUNTIME_TRK_H

#include "types.h"

/* The debugger's part of the program ("MetroTRK for GAMECUBE v2.0"), 800072CC up to 8000D040. A computer sends it requests, it answers;
   when the program stops it sends a message of its own. All that is sent goes through three buffers. */

enum { kTrkNoBuffer = -1 };

/* what the functions return: 0 or one of these */
enum {
    kTrkQueueFull = 0x100,
    kTrkNoneFree = 0x300,           /* of the buffers */
    kTrkFull = 0x301,
    kTrkEnd = 0x302,                /* read past the end of a message */
    kTrkUnknownRequest = 0x500,
    kTrkBadRange = 0x700,
    kTrkBadRegister = 0x701,
    kTrkFaulted = 0x702,            /* an exception while the debugger did it */
    kTrkUnsupported = 0x703,
    kTrkError704 = 0x704,           /* these three have a reply of their own, but nothing here returns them */
    kTrkError705 = 0x705,
    kTrkError706 = 0x706,
    kTrkNoAnswer = 0x800
};

/* TrkMessage::mKind; up to 0x7F they are requests from the other side */
enum {
    kTrkConnect = 1,
    kTrkDisconnect = 2,
    kTrkReset = 3,
    kTrkOnVersions = 4,             /* the next two do nothing here (their names: guesses from the older version) */
    kTrkOnSupportMask = 5,
    kTrkOverride = 7,               /* puts the debugger's vectors in their place again */
    kTrkReadMemory = 0x10,
    kTrkWriteMemory = 0x11,
    kTrkReadRegisters = 0x12,
    kTrkWriteRegisters = 0x13,
    kTrkSetOption = 0x17,
    kTrkContinue = 0x18,
    kTrkStep = 0x19,
    kTrkStop = 0x1A,
    kTrkReply = 0x80,
    kTrkStopped = 0x90,             /* the program did */
    kTrkFaultedInside = 0x91,       /* the debugger itself ran into an exception */
    kTrkWriteFile = 0xD0,
    kTrkReadFile = 0xD1,
    kTrkOpenFile = 0xD2,
    kTrkCloseFile = 0xD3,
    kTrkPlaceFile = 0xD4
};

/* TrkMessage::mResult of a reply */
enum {
    kTrkOk = 0,
    kTrkReplyError = 1,
    kTrkReplyBadSize = 2,
    kTrkReplyFailed = 3,
    kTrkReplyBadParameter = 0x11,
    kTrkReplyUnsupported = 0x12,
    kTrkReplyBadRange = 0x13,
    kTrkReplyBadRegister = 0x14,
    kTrkReplyFaulted = 0x15,
    kTrkReplyNotStopped = 0x16,
    kTrkReply20 = 0x20,             /* for kTrkError706, 704 and 705 */
    kTrkReply21 = 0x21,
    kTrkReply22 = 0x22
};

/* Every message begins with 64 bytes: its size with the data behind them, what it is, and what belongs to that. */
typedef struct TrkMessage {
    u32 mSize;                      /* 0x00 */
    u8 mKind;                       /* 0x04 */
    u8 x5_[3];
    u8 mResult;                     /* 0x08 */
    u8 x9_[3];
    u32 x0c_[13];
} TrkMessage;
CHECK_SIZEOF(TrkMessage, 0x40);

typedef struct TrkMemoryRequest {
    u32 mSize;
    u8 mKind;
    u8 x5_[3];
    u8 mOptions;                    /* 0x08 */
    u8 x9_[3];
    u16 mLength;                    /* 0x0C */
    u16 x0e_;
    u32 mAddress;                   /* 0x10 */
    u32 x14_[11];
} TrkMemoryRequest;
CHECK_SIZEOF(TrkMemoryRequest, 0x40);

typedef struct TrkRegisterRequest {
    u32 mSize;
    u8 mKind;
    u8 x5_[3];
    u8 mOptions;                    /* 0x08 */
    u8 x9_[3];
    u16 mFirst;                     /* 0x0C */
    u16 x0e_;
    u16 mLast;                      /* 0x10 */
    u16 x12_;
    u32 x14_[11];
} TrkRegisterRequest;
CHECK_SIZEOF(TrkRegisterRequest, 0x40);

typedef struct TrkStepRequest {
    u32 mSize;
    u8 mKind;
    u8 x5_[3];
    u8 mOptions;                    /* 0x08 */
    u8 x9_[3];
    u8 mCount;                      /* 0x0C  for kTrkSetOption whether it is on */
    u8 x0d_[3];
    u32 mStart, mEnd;               /* 0x10 */
    u32 x18_[10];
} TrkStepRequest;
CHECK_SIZEOF(TrkStepRequest, 0x40);

typedef struct TrkStopMessage {
    u32 mSize;
    u8 mKind;
    u8 x5_[3];
    u32 mPc;                        /* 0x08 */
    u32 mInstruction;               /* 0x0C */
    u32 mException;                 /* 0x10  the vector it came by */
    u32 x14_[11];
} TrkStopMessage;
CHECK_SIZEOF(TrkStopMessage, 0x40);

/* about the other side's files */
typedef struct TrkFileMessage {
    u32 mSize;
    u8 mKind;
    u8 x5_[3];
    u32 mFile;                      /* 0x08 */
    u16 mLength;                    /* 0x0C */
    u16 x0e_;
    u32 x10_[12];
} TrkFileMessage;
CHECK_SIZEOF(TrkFileMessage, 0x40);

typedef struct TrkOpenMessage {
    u32 mSize;
    u8 mKind;
    u8 x5_[3];
    u8 mMode;                       /* 0x08 */
    u8 x9_[3];
    u16 mLength;                    /* 0x0C  of the name behind the message, with its 0 */
    u16 x0e_;
    u32 x10_[12];
} TrkOpenMessage;
CHECK_SIZEOF(TrkOpenMessage, 0x40);

typedef struct TrkPlaceMessage {
    u32 mSize;
    u8 mKind;
    u8 x5_[3];
    u32 mFile;                      /* 0x08 */
    u32 mPlace;                     /* 0x0C */
    u8 mFrom;                       /* 0x10 */
    u8 x11_[3];
    u32 x14_[11];
} TrkPlaceMessage;
CHECK_SIZEOF(TrkPlaceMessage, 0x40);

typedef struct TrkFileReply {
    u32 mSize;
    u8 mKind;
    u8 x5_[3];
    u32 mFile;                      /* 0x08  the new one */
    u32 x0c_;
    u32 mResult;                    /* 0x10 */
    u16 mLength;                    /* 0x14 */
    u16 x16_;
    u32 mPlace;                     /* 0x18 */
    u32 x1c_[9];
} TrkFileReply;
CHECK_SIZEOF(TrkFileReply, 0x40);

enum { kTrkBuffers = 3, kTrkBufferSize = 0x880, kTrkMaxData = 0x800 };

typedef struct TrkBuffer {
    u32 mLock;
    s32 mUsed;
    u32 mLength;                    /* 0x08 */
    u32 mPosition;
    u8 mData[kTrkBufferSize];       /* 0x10 */
} TrkBuffer;
CHECK_SIZEOF(TrkBuffer, 0x890);

enum { kTrkNothing, kTrkQuit, kTrkRequest, kTrkBreakpoint, kTrkExceptionStop, kTrkSupport };       /* TrkEvent::mKind */

typedef struct TrkEvent {
    s32 mKind;
    u32 mId;
    s32 mBuffer;
} TrkEvent;
CHECK_SIZEOF(TrkEvent, 0xC);

/* all registers of the program */
typedef struct TrkRegisters {
    u32 mGpr[32];
    u32 mPc;                        /* 0x080 */
    u32 mLr;
    u32 mCr;
    u32 mCtr;
    u32 mXer;
    u8 x94_[0x1A8 - 0x94];          /* the floats */
    u32 mSr[16];                    /* 0x1A8 */
    u32 mTimeLow, mTimeHigh;        /* 0x1E8 */
    u32 mHid0, mHid1;
    u32 mMsr;                       /* 0x1F8 */
    u32 mPvr;
    u32 mIbat[8];
    u32 mDbat[8];                   /* 0x220 */
    u32 x240_[7];                   /* of other processors */
    u32 mSdr1;                      /* 0x25C */
    u32 mDar;
    u32 mDsisr;
    u32 mSprg[4];
    u32 mDec;                       /* 0x278 */
    u32 mIabr;
    u32 mEar;
    u32 mDabr;                      /* 0x284 */
    u32 mPmc[4];
    u32 mSia;
    u32 mMmcr[2];
    u32 mThrm[3];
    u32 mIctc;
    u32 mL2cr;
    u32 x2b8_[16];                  /* of other processors */
    u32 mException;                 /* 0x2F8  the vector it came by */
    u32 mGqr[8];
    u32 mHid2;
    u32 mWpar;
    u32 mDma[2];
    u8 x32c_[0x42C - 0x32C];
    u32 mHeldLr;                    /* 0x42C  while the cable's interrupt is seen to */
} TrkRegisters;
CHECK_OFFSETOF(TrkRegisters, mSr, 0x1A8);
CHECK_OFFSETOF(TrkRegisters, mMsr, 0x1F8);
CHECK_OFFSETOF(TrkRegisters, mSdr1, 0x25C);
CHECK_OFFSETOF(TrkRegisters, mDabr, 0x284);
CHECK_OFFSETOF(TrkRegisters, mException, 0x2F8);
CHECK_SIZEOF(TrkRegisters, 0x430);

typedef struct TrkState {
    u32 mGpr[32];                   /* the debugger's own registers */
    u32 mLr;                        /* 0x80 */
    u32 mCtr;
    u32 mXer;
    u32 mMsr;                       /* 0x8C */
    u32 mDar;
    u32 mDsisr;
    s32 mStopped;                   /* 0x98 */
    s32 mInterrupted;               /* 0x9C  it was the cable that stopped the program */
    volatile u8* mInputPending;     /* 0xA0  set by the interrupt when the other side sends something */
} TrkState;
CHECK_SIZEOF(TrkState, 0xA4);

typedef struct TrkExceptionInfo {   /* one that the debugger itself ran into */
    u32 mPc;
    u32 mStatus;
    u16 mId;                        /* 0x8 */
    u16 xa_;
    u8 mInDebugger;                 /* 0xC  the debugger runs, not the program */
    u8 mHappened;                   /* 0xD */
    u8 xe_[2];
} TrkExceptionInfo;
CHECK_SIZEOF(TrkExceptionInfo, 0x10);

typedef struct TrkRestoreFlags {
    u8 mTime;                       /* whether the time base is given back as well */
    u8 mDec;
    u8 x2_[7];
} TrkRestoreFlags;

extern TrkState gTrkState;                      /* 801EADC4 */
extern TrkRegisters gTrkRegisters;              /* 801EAE68 */
extern TrkRestoreFlags gTrkRestore;             /* 801DE8E8 */
extern TrkExceptionInfo gTrkException;          /* 801DE8F4 */
extern s32 gTrkBigEndian;                       /* 801E93E8  whether this processor is */
extern volatile u8* gTrkInputPending;           /* 8027DF80 */

/* TrkLoop, TrkEvents, TrkInit */
void TrkMainLoop(void);                                                 /* 800072CC  until a request ends it */
void TrkFreeEvent(TrkEvent* event);                                     /* 800073C4  gives its buffer back */
void TrkMakeEvent(TrkEvent* event, s32 kind);                           /* 800073E8 */
s32 TrkPostEvent(TrkEvent* event);                                      /* 80007400 */
s32 TrkGetEvent(TrkEvent* event);                                       /* 800074E0  whether there was one */
s32 TrkInitEvents(void);                                                /* 80007594 */
void TrkGreet(void);                                                    /* 800075EC */
s32 TrkTerminate(void);                                                 /* 80007614 */
s32 TrkInit(void);                                                      /* 80007638 */

/* TrkMessages */
s32 TrkSend(TrkBuffer* buffer);                                         /* 80007784 */
s32 TrkReadU32s(TrkBuffer* buffer, u32* out, s32 count);                /* 800077C8 */
s32 TrkReadU8s(TrkBuffer* buffer, u8* out, s32 count);                  /* 800078B8 */
s32 TrkReadU64(TrkBuffer* buffer, u64* out);                            /* 80007950 */
s32 TrkAppendU32s(TrkBuffer* buffer, const u32* data, s32 count);       /* 80007A38 */
s32 TrkAppendU8s(TrkBuffer* buffer, const u8* data, s32 count);         /* 80007B34 */
s32 TrkAppendU64(TrkBuffer* buffer, u64 value);                         /* 80007B9C */
s32 TrkRead(TrkBuffer* buffer, void* data, u32 size);                   /* 80007C98 */
s32 TrkAppend(TrkBuffer* buffer, const void* data, u32 size);           /* 80007D24 */
s32 TrkSeek(TrkBuffer* buffer, u32 position);                           /* 80007DC8 */
void TrkClear(TrkBuffer* buffer, s32 keepData);                         /* 80007DF8 */
void TrkFreeBuffer(s32 id);                                             /* 80007E38 */
TrkBuffer* TrkGetBuffer(s32 id);                                        /* 80007E9C */
s32 TrkTakeBuffer(s32* id, TrkBuffer** buffer);                         /* 80007EC8 */
s32 TrkInitBuffers(void);                                               /* 80007F90 */

/* TrkSerial */
s32 TrkEndSerial(void);                                                 /* 80008004 */
s32 TrkInitSerial(void);                                                /* 8000800C */
void TrkPostRequest(s32 buffer);                                        /* 800080D0 */
void TrkPollInput(void);                                                /* 80008120  passes on a request if one came in */
s32 TrkReceive(void);                                                   /* 80008180  the buffer of a message that came in, or kTrkNoBuffer */
void TrkInitBoard(void);                                                /* 800082BC */
void TrkPrint(const char* text);                                        /* 800082C0  by OSReport, letter by letter */

/* TrkDispatch, TrkHandlers */
s32 TrkDispatch(TrkBuffer* buffer);                                     /* 80008348  answers a request */
s32 TrkInitDispatch(void);                                              /* 800084B8 */
s32 TrkOnSetOption(TrkBuffer* buffer);                                  /* 800084C0 */
s32 TrkOnStop(TrkBuffer* buffer);                                       /* 80008568 */
s32 TrkOnStep(TrkBuffer* buffer);                                       /* 80008610 */
s32 TrkOnContinue(TrkBuffer* buffer);                                   /* 80008830 */
s32 TrkOnWriteRegisters(TrkBuffer* buffer);                             /* 800088E0 */
s32 TrkOnReadRegisters(TrkBuffer* buffer);                              /* 80008B70 */
s32 TrkOnWriteMemory(TrkBuffer* buffer);                                /* 80008E50 */
s32 TrkOnReadMemory(TrkBuffer* buffer);                                 /* 80009044 */
s32 TrkOnRequest5(TrkBuffer* buffer);                                   /* 80009230 */
s32 TrkOnRequest4(TrkBuffer* buffer);                                   /* 80009238 */
s32 TrkOnOverride(TrkBuffer* buffer);                                   /* 80009240 */
s32 TrkOnReset(TrkBuffer* buffer);                                      /* 80009298 */
s32 TrkOnDisconnect(TrkBuffer* buffer);                                 /* 800092F0 */
s32 TrkOnConnect(TrkBuffer* buffer);                                    /* 80009368 */
void TrkSetConnected(s32 connected);                                    /* 800093CC */
s32 TrkIsConnected(void);                                               /* 800093D8 */

void TrkDump(const u8* data, s32 count);                                /* 800093E8 */

/* TrkFiles: files of the other side; `result` is a trouble there or 0 */
s32 TrkPlaceInFile(u32 file, u32* place, u8 from, s32* result);         /* 80009490 */
s32 TrkClose(u32 file, s32* result);                                    /* 800095A0 */
s32 TrkOpen(const char* name, u8 mode, u32* file, s32* result);         /* 80009688 */
s32 TrkAsk(TrkBuffer* buffer, s32* reply, u32 minLength, s32 retries, s32 limited);                     /* 800097A4 */
s32 TrkAccessFile(u32 file, u8* data, u32* size, s32* result, s32 answered, s32 read);                  /* 80009984 */

/* TrkLock (nothing else runs, so these do nothing), TrkNotify, TrkCache */
s32 TrkUnlock(void* lock);                                              /* 80009BC4 */
s32 TrkLock(void* lock);                                                /* 80009BCC */
s32 TrkInitLock(void* lock);                                            /* 80009BD4 */
s32 TrkNotify(s32 kind);                                                /* 80009BDC  tells the other side that the program has stopped */
void TrkFlushCache(u32 address, u32 size);                              /* 80009C74  changed instructions: to memory, out of the cache */
void TrkFillBytes(void* at, s32 value, u32 size);                       /* 80009CAC */

/* TrkAccess: `read` 1 to look at something of the program, 0 to change it */
u32 TrkGetMsr(void);                                                    /* 80009D64 */
void TrkSetMsr(u32 msr);                                                /* 80009D6C */
void TrkCopyMemory(void* to, const void* from, s32 size, u32 msrTo, u32 msrFrom);           /* 80009D74 */
void TrkInterrupt(void);                                                /* 80009DB0  where every vector goes on: r2 the old address, r3 the vector, r4 the old state */
void TrkException(void);                                                /* 80009E78  the same, once it is clear that the program stops */
void TrkRunProgram(void);                                               /* 80009FE0 */
void TrkSetInputPending(volatile u8* pending);                          /* 8000A0F8 */
s32 TrkStopProgram(void);                                               /* 8000A108 */
void TrkSetStopped(s32 stopped);                                        /* 8000A120 */
s32 TrkIsStopped(void);                                                 /* 8000A130 */
s32 TrkHandleSupport(void);                                             /* 8000A140  the program's own call for a file on the other side */
u32 TrkGetPc(void);                                                     /* 8000A340 */
s32 TrkStepRange(u32 start, u32 end, s32 over);                         /* 8000A350  steps over calls are not supported */
s32 TrkStepCount(u32 count, s32 over);                                  /* 8000A408 */
s32 TrkAddFault(TrkBuffer* buffer);                                     /* 8000A4B4  the message about an exception inside the debugger */
s32 TrkAddStop(TrkBuffer* buffer);                                      /* 8000A538  the message about the program's stop */
s32 TrkOnStopped(TrkEvent* event);                                      /* 8000A5C4 */
void TrkProgramStopped(void);                                           /* 8000A754  puts the event for it in the queue */
s32 TrkAccessPaired(u32 first, u32 last, TrkBuffer* buffer, u32* size, s32 read);           /* 8000A800 */
s32 TrkAccessSpecial(u32 first, u32 last, TrkBuffer* buffer, u32* size, s32 read);          /* 8000AC38 */
s32 TrkAccessFloats(u32 first, u32 last, TrkBuffer* buffer, u32* size, s32 read);           /* 8000ADA8 */
s32 TrkAccessRegisters(u32 first, u32 last, TrkBuffer* buffer, u32* size, s32 read);        /* 8000B274 */
s32 TrkReadInstruction(u32* out, u32 address);                          /* 8000B368 */
s32 TrkAccessMemory(void* data, u32 address, u32* size, s32 option, s32 read);              /* 8000B3B4 */
s32 TrkCheckMemory(const u8* start, u32 size, s32 write);               /* 8000B500 */

/* TrkCalls: the program's calls for files of the other side; the trap ends up in TrkHandleSupport */
u8 TrkCallFile(u8 call, u32 file, u32* count, u8* data);                /* 8000B7B0 */
u8 TrkCallOpen(u8 call, const char* name, u8 mode, u32* file);          /* 8000B7B8 */
u8 TrkCallClose(u8 call, u32 file);                                     /* 8000B7C0 */
u8 TrkCallPlace(u8 call, u32 file, u32* place, u8 from);                /* 8000B7C8 */

/* TrkRegisters, TrkStart */
void TrkSaveSpecial(void);                                              /* 8000B7D0  keeps the special registers in gTrkRegisters */
void TrkRestoreSpecial(void);                                           /* 8000B988  and gives them back */
void TrkStart(s32 argc, char** argv, s32 hardware);                     /* 8000BB40  what the program's start calls */
void TrkStartNetwork(s32 argc, char** argv);                            /* 8000BBD8  the same for the adapter to a network */
s32 TrkInitTarget(void);                                                /* 8000BC6C */
void TrkInstallVectors(void);                                           /* 8000BCB8  all that the start of the program asks for */
u32 TrkAddress(u32 address);                                            /* 8000BDE4  where the debugger finds it */
void TrkEnableInterrupts(void);                                         /* 8000BE3C  lets it hear the cable */
s32 TrkMain(void);                                                      /* 8000BE5C */

/* TrkGlue: the cable, by a table of the driver's functions, chosen by the kind of hardware */
enum { kTrkHardwareAmc, kTrkHardwareGdev, kTrkHardwareNetwork };

typedef void (*TrkInterruptFn)(s32 interrupt, void* context);

void TrkEnterWithContext(void* context, u32 exception);                 /* 8000BEB4  goes on in the debugger with a thread's registers */
void TrkCableHook(void);                                                /* 8000BF3C  empty; for each interrupt of the cable */
void TrkMarkHalt(void);                                                 /* 8000BF40 */
void TrkReportLine(const char* text);                                   /* 8000BF98 */
void TrkBeforeRun(void);                                                /* 8000BFC8 */
void TrkAfterRun(void);                                                 /* 8000BFF8 */
s32 TrkWriteCable(const void* data, u32 size);                          /* 8000C028  0, or -1 for an error */
s32 TrkReadCable(void* data, u32 size);                                 /* 8000C064 */
s32 TrkPollCable(void);                                                 /* 8000C0A0  how many bytes wait */
void TrkEnableCable(void);                                              /* 8000C0D0 */
s32 TrkOpenCable(u32 rate, u32 r4, u32 r5, volatile u8** pending);      /* 8000C118 */
s32 TrkChooseCable(s32 hardware);                                       /* 8000C168  whether there is nothing to talk to */
void TrkOnCable(s32 interrupt, void* context);                          /* 8000C3D4 */
s32 TrkContinueProgram(void);                                           /* 8000C40C  lets the program run until it stops again */

/* TrkConsole: the C library's console */
u8 TrkGetConsoleOn(void);                                               /* 8000C440 */
void TrkSetConsoleOn(u8 on);                                            /* 8000C450 */
s32 TrkConsoleClose(u32 handle);                                        /* 8000C45C  0, 1 for a trouble, 2 at the end */
s32 TrkConsoleWrite(u32 handle, u8* data, u32* count, void (*idle)(void));                  /* 8000C4E0 */
s32 TrkConsoleRead(u32 handle, u8* data, u32* count, void (*idle)(void));                   /* 8000C59C */

/* The drivers: all return 0 or an error (-10001 and below) if nothing else is said. */
enum { kTrkNotOpen = -10001, kTrkIsOpen = -10005, kTrkReadFailed = -10009 };

/* TrkNetwork: not there, all of it -1 or 0 */
s32 TrkNetBeforeRun(void);
s32 TrkNetAfterRun(void);
s32 TrkNetPoll(void);
s32 TrkNetWrite(const void* data, u32 size);
s32 TrkNetRead(void* data, u32 size);
s32 TrkNetClose(void);
s32 TrkNetOpen(void);
s32 TrkNetShutdown(void);
s32 TrkNetInit(volatile u8** pending, TrkInterruptFn interrupt);

/* TrkAmc */
s32 TrkAmcEnableInterrupts(void);
s32 TrkAmcPoll(void);
s32 TrkAmcBeforeRun(void);
s32 TrkAmcAfterRun(void);
s32 TrkAmcWrite(const void* data, u32 size);
s32 TrkAmcRead(void* data, u32 size);
s32 TrkAmcClose(void);
s32 TrkAmcOpen(void);
s32 TrkAmcShutdown(void);
s32 TrkAmcInit(volatile u8** pending, TrkInterruptFn interrupt);

/* TrkGdev */
s32 TrkGdevEnableInterrupts(void);
s32 TrkGdevPoll(void);
s32 TrkGdevBeforeRun(void);
s32 TrkGdevAfterRun(void);
s32 TrkGdevWrite(const void* data, u32 size);
s32 TrkGdevRead(void* data, u32 size);
s32 TrkGdevClose(void);
s32 TrkGdevOpen(void);
s32 TrkGdevShutdown(void);
s32 TrkGdevInit(volatile u8** pending, TrkInterruptFn interrupt);

/* 8000CF98 and up: what the next writer's files have */
typedef struct TrkCritical {
    s32 mEnabled;                   /* whether interrupts were on */
} TrkCritical;

void TrkLog(s32 level, const char* format, ...);                        /* 8000CF98  does nothing */
void TrkLeave(TrkCritical* critical);                                   /* 8000CFE8 */
void TrkEnter(TrkCritical* critical);                                   /* 8000D00C */
void TrkInitCritical(TrkCritical* critical);                            /* 8000D03C  empty */

/* TrkRing: bytes that came in and wait to be read */
typedef struct TrkRing {
    u8* mRead;                      /* 0x00 */
    u8* mWrite;                     /* 0x04 */
    u8* mStart;                     /* 0x08 */
    u32 mSize;                      /* 0x0C */
    u32 mUsed;                      /* 0x10 */
    u32 mFree;                      /* 0x14 */
    TrkCritical mLock;              /* 0x18 */
} TrkRing;
CHECK_SIZEOF(TrkRing, 0x1C);

s32 TrkRingRead(TrkRing* ring, void* data, u32 size);                   /* 8000C9E4  0, or -1 if there is less */
s32 TrkRingWrite(TrkRing* ring, const void* data, u32 size);            /* 8000CAEC  0, or -1 if there is no room */
void TrkRingInit(TrkRing* ring, u8* data, u32 size);                    /* 8000CBF4 */
u32 TrkRingUsed(TrkRing* ring);                                         /* 8000CC44 */

#endif
