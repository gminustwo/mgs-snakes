#define DVD_BOOL u8         /* the module's: see Sdk/DVD.h */
#include "Engine/DiscReader.h"
#include "Engine/Display.h"
#include "Runtime/String.h"
#include "Sdk/DVD.h"
#include "Sdk/OS.h"

enum { kFiles = 16, kBuffer = 0x8000, kStack = 0x3000 };

enum { kFileFree, kFileOpen, kFileReading, kFileRead, kFileFailed };

/* What the thread does next. */
enum { kWait, kRead, kEnd, kStay };

struct DiscReader;

typedef struct DiscFile {
    u8* mTo;                        /* 0x00 */
    s32 mOffset;                    /* 0x04 */
    s32 mLeft;                      /* 0x08  bytes */
    DVDCallback mCallback;          /* 0x0C */
    s32 mLength;                    /* 0x10 */
    s32 x14_;
    s32 mState;                     /* 0x18 */
    s32 mRead;                      /* 0x1C */
    DVDFileInfo mInfo;              /* 0x20 */
    char mName[0x40];               /* 0x5C */
    struct DiscReader* mReader;     /* 0x9C */
} DiscFile;
CHECK_SIZEOF(DiscFile, 0xA0);

typedef struct DiscReader {
    u8 mBuffer[kBuffer];            /* 0x0000  what the drive writes to, whole sectors of 32 bytes */
    s32 mBufferOffset;              /* 0x8000 */
    s32 mBufferSize;                /* 0x8004 */
    s32 mTotal;                     /* 0x8008 */
    u8* mFrom;                      /* 0x800C  where in the buffer the wanted bytes begin */
    s32 mAmount;                    /* 0x8010  and how many they are */
    u8 mIsBusy;                     /* 0x8014 */
    u8 x8015_[0xB];
    s32 mStatus;                    /* 0x8020 */
    s32 mNextTask;                  /* 0x8024 */
    u8 x8028_[8];
    DiscRequest mRequest;           /* 0x8030 */
    u8 x8044_[0x24];
    s32 mTask;                      /* 0x8068 */
    DiscCallback mCallback;         /* 0x806C */
    DiscFile mFiles[kFiles];        /* 0x8070  0 isn't used */
    OSThread mThread;               /* 0x8A70 */
    OSSemaphore mHasRead;           /* 0x8D88 */
    OSMessageQueue mQueue;          /* 0x8D94 */
    void* mMessages[1];             /* 0x8DB4 */
    u8 x8db8_[8];
} DiscReader;
CHECK_OFFSETOF(DiscReader, mFiles, 0x8070);
CHECK_SIZEOF(DiscReader, 0x8DC0);

#define FILE_OF(info) ((DiscFile*)((u8*)(info) - 0x20))

typedef s32 (*DiscReadFunc)(DiscReader* reader, void* to, u32 where, s32 size);

u8 lbl_8054A1A0[kStack];
DiscReader lbl_8054D1A0;


static u8 DiscReadChunk(DiscFile* file);

static void DiscSetBusy(DiscReader* reader) {
    reader->mIsBusy = 1;
}

static void DiscClearBusy(DiscReader* reader) {
    reader->mIsBusy = 0;
}

static s32 DiscWaitForTask(DiscReader* reader) {
    void* message;

    OSReceiveMessage(&reader->mQueue, &message, 1);
    reader->mTask = reader->mNextTask;
    return reader->mTask;
}

static void DiscSetStatus(DiscReader* reader, s32 status) {
    reader->mStatus = status;
}

static void DiscHasRead(s32 result, DVDFileInfo* info) {
    DiscReader* reader = FILE_OF(info)->mReader;

    FILE_OF(info)->mState = kFileRead;
    if (result > 0) {
        DCInvalidateRange(reader->mRequest.mTo, result);
        FILE_OF(info)->mRead += result;
    }
    OSSignalSemaphore(&reader->mHasRead);
}

static void DiscHasReadChunk(s32 result, DVDFileInfo* info) {
    DiscFile* file;
    DiscReader* reader;

    if (fn_8004DBAC() != 0) {
        return;
    }
    file = FILE_OF(info);
    if (result > 0) {
        file->mReader->mTotal += file->mReader->mAmount;
        DCInvalidateRange(file->mReader->mBuffer, kBuffer);
        memcpy(file->mTo, file->mReader->mFrom, file->mReader->mAmount);
        DCFlushRange(file->mTo, file->mReader->mAmount);
        file->mTo += file->mReader->mAmount;
        file->mLeft -= file->mReader->mAmount;
        file->mOffset += file->mReader->mAmount;
        reader = file->mReader;
        if (file->mLeft > 0) {
            DiscReadChunk(file);
        } else {
            DiscClearBusy(reader);
            if (file->mCallback != NULL) {
                file->mCallback(file->mReader->mTotal, info);
            }
        }
    } else {
        DiscReadChunk(file);
    }
}

static u8 DiscReadChunk(DiscFile* file) {
    s32 skip;
    u32 size;
    u8 ok;

    if (fn_8004DBAC() != 0) {
        return 0;
    }
    skip = file->mOffset & 3;
    size = (file->mLeft + skip + 31) & ~31;
    if (size > kBuffer) {
        file->mReader->mBufferSize = kBuffer;
        file->mReader->mAmount = file->mReader->mBufferSize - skip;
    } else {
        file->mReader->mBufferSize = size;
        file->mReader->mAmount = file->mLeft;
    }
    file->mReader->mBufferOffset = file->mOffset & ~3;
    file->mReader->mFrom = file->mReader->mBuffer + skip;
    do {
        ok = DVDReadAsyncPrio(&file->mInfo, file->mReader->mBuffer, file->mReader->mBufferSize, file->mReader->mBufferOffset,
                              DiscHasReadChunk, 2);
    } while (!ok);
    return ok;
}

static u8 DiscReadFile(DiscFile* file, void* to, s32 size, s32 sector, DVDCallback callback) {
    s32 offset = sector * kDiscSector;

    if (file->mLength < size) {
        size = file->mLength - offset;
    }
    file->mOffset = offset;
    file->mCallback = callback;
    file->mTo = to;
    file->mReader->mFrom = NULL;
    file->mReader->mBufferOffset = offset & 3;
    if ((u32)(file->mLength - offset) < size) {
        size = file->mLength - offset;
    }
    size = (size + 31) & ~31;
    file->mLeft = size;
    file->mReader->mBufferSize = size;
    file->mReader->mTotal = 0;
    file->mReader->mAmount = 0;
    file->x14_ = 0;
    return DiscReadChunk(file);
}

static s32 DiscReadWhere(DiscReader* reader, void* to, u32 where, s32 size) {
    s32 ok;
    DiscFile* file = &reader->mFiles[where >> 24];

    file->mState = kFileReading;
    ok = 0;
    file->mRead = 0;
    file->mReader = reader;
    if (DiscReadFile(file, to, size, where & 0xFFFFFF, DiscHasRead)) {
        ok = 1;
    } else {
        file->mState = kFileFailed;
    }
    return ok;
}

static void DiscWaitForRead(DiscReader* reader) {
    OSWaitSemaphore(&reader->mHasRead);
}

static s32 DiscDoRequest(DiscReader* reader) {
    volatile DiscRequest* request;
    s32 isPiece;
    DiscReadFunc read = DiscReadWhere;
    s32 size;

    DiscSetStatus(reader, kDiscReading);
    request = &reader->mRequest;
    isPiece = 0;
    while (request->mDone < request->mSize) {
        if (request->mPiece > 0) {
            size = request->mPiece;
            isPiece = 1;
        } else {
            size = request->mSize - request->mDone;
        }
        DiscSetBusy(reader);
        while (!read(reader, request->mTo, request->mWhere, size)) {
            DiscSetStatus(reader, kDiscStuck);
            OSSuspendThread(&reader->mThread);
        }
        DiscWaitForRead(reader);
        request->mDone += size;
        request->mTo += size;
        if (request->mPiece > 0) {
            request->mPiece -= size;
        }
        request->mWhere += (size + kDiscSector - 1) / kDiscSector;
        if (isPiece || request->mDone == request->mSize) {
            if (reader->mCallback != NULL) {
                reader->mCallback((DiscRequest*)request);
            }
            isPiece = 0;
        }
    }
    reader->mCallback = NULL;
    return kWait;
}

static void* DiscThread(void* argument) {
    DiscReader* reader = argument;
    s32 task = kWait;

    for (;;) {
        switch (task) {
        case kWait:
            DiscSetStatus(reader, kDiscIdle);
            task = DiscWaitForTask(reader);
            DiscSetStatus(reader, kDiscReading);
            break;
        case kRead:
            task = DiscDoRequest(reader);
            break;
        case kStay:
            break;
        case kEnd:
        default:
            task = kWait;
            break;
        }
    }
}

static void DiscAsk(s32 task) {
    lbl_8054D1A0.mNextTask = task;
    lbl_8054D1A0.mStatus = kDiscAsked;
    OSSendMessage(&lbl_8054D1A0.mQueue, &lbl_8054D1A0.mRequest, 1);
}

s32 DiscClose(s32 handle) {
    DiscFile* file = &lbl_8054D1A0.mFiles[handle >> 24];

    DVDClose(&file->mInfo);
    file->mState = kFileFree;
    return 0;
}

s32 DiscOpen(const char* path) {
    DiscReader* reader = &lbl_8054D1A0;
    s32 handle = -1;
    s32 i;
    DiscFile* file;

    for (i = 1; i < kFiles; i++) {
        file = &reader->mFiles[i];
        if (file->mState == kFileFree) {
            strcpy(file->mName, path);
            if (DVDOpen(path, &file->mInfo)) {
                file->mState = kFileOpen;
                handle = i << 24;
                file->mLength = file->mInfo.mLength;
            }
            break;
        }
    }
    return handle;
}

s32 DiscStatus(void) {
    return lbl_8054D1A0.mStatus;
}

void DiscReadPieces(void* to, s32 where, s32 size, DiscCallback callback, s32 piece) {
    lbl_8054D1A0.mRequest.mWhere = where;
    lbl_8054D1A0.mRequest.mTo = to;
    lbl_8054D1A0.mRequest.mSize = size;
    lbl_8054D1A0.mRequest.mDone = 0;
    lbl_8054D1A0.mRequest.mPiece = piece;
    lbl_8054D1A0.mCallback = callback;
    DiscAsk(kRead);
}

void DiscRead(void* to, s32 where, s32 size) {
    DiscReadPieces(to, where, size, NULL, -1);
}

void fn_7F00A88C(void) {
}

static void DiscReaderInit(DiscReader* reader) {
    OSInitSemaphore(&reader->mHasRead, 0);
    OSInitMessageQueue(&reader->mQueue, reader->mMessages, 1);
}

void DiscReaderStart(void) {
    memset(&lbl_8054D1A0, 0, sizeof(DiscReader));
    DiscReaderInit(&lbl_8054D1A0);
    OSCreateThread(&lbl_8054D1A0.mThread, DiscThread, &lbl_8054D1A0, lbl_8054A1A0 + kStack, kStack, 10, 1);
    OSResumeThread(&lbl_8054D1A0.mThread);
}

void DiscOpenAll(DiscName* names) {
    char path[0x40];

    for (; names->mName != NULL; names++) {
        switch (names->mKind) {
        case 0:
            sprintf(path, "%s%s", "./", names->mName);
            break;
        case 1:
            sprintf(path, "%s%s", "./", names->mName);
            break;
        case 2:
            sprintf(path, "%s%s", "./", names->mName);
            break;
        }
        names->mHandle = DiscOpen(path);
    }
}
