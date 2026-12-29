#include "Game/StageLoad.h"
#include "Engine/DiscReader.h"
#include "Engine/Memory.h"
#include "Engine/NameHash.h"
#include "Engine/Resident.h"
#include "Engine/Resource.h"
#include "Engine/Thread.h"
#include "Game/DataFiles.h"
#include "Game/DataRead.h"
#include "Game/Unpack.h"
#include "Runtime/String.h"
#include "Sdk/OS.h"

enum { kBuffer = 0x10000, kStack = 0x4000, kStages = 250 };

/* What the thread has to do. */
enum { kNothing = 0, kReadPacked = 1, kReadPlain = 2, kStop = 3 };

typedef struct ReadJob {
    DiscRequest mRequest;           /* 0x00 */
    DiscCallback mCallback;         /* 0x14 */
    s32 mUnpackedSize;              /* 0x18 */
    s32 mUnpacked;                  /* 0x1C */
    s32 mCommand;                   /* 0x20 */
} ReadJob;
CHECK_SIZEOF(ReadJob, 0x24);

typedef struct StageReader {
    u8 mBuffers[2][kBuffer];        /* 0x00000  packed data: one is filled while the other is unpacked */
    ReadJob mJob;                   /* 0x20000 */
    ReadJob mCopy;                  /* 0x20024  for another try */
    s32 mThread;                    /* 0x20048  -1: it has ended */
    s32 mAsked;                     /* 0x2004C  semaphores: there is a job, */
    s32 mIsThere;                   /* 0x20050  the disk has done its part */
    s32 mBuffer;                    /* 0x20054 */
    u8 mWork[0xB258];               /* 0x20058  zlib's memory */
    s32 mMark;                      /* 0x2B2B0  nobody reads it: whether the stack was long enough (a guess) */
    s32 x2b2b4_;
    u8 mStack[kStack];              /* 0x2B2B8 */
    s32 x2f2b8_[2];
} StageReader;
CHECK_SIZEOF(StageReader, 0x2F2C0);

/* A stage's place in stage.dat. The file begins with a list of them. */
typedef struct StagePlace {
    char mName[8];                  /* 0x0 */
    s32 mSector;                    /* 0x8 */
} StagePlace;
CHECK_SIZEOF(StagePlace, 0xC);

typedef struct StageListHead {
    s32 mKey;                       /* 0x0 */
    s16 x4_;
    s16 mSectors;                   /* 0x6  the list's size */
    s16 mCount;                     /* 0x8 */
    s16 xa_[3];
} StageListHead;
CHECK_SIZEOF(StageListHead, 0x10);

static s32 sWhere;                  /* 80561F00  these three are only written: for a debugger (a guess) */
static s32 sHeadSize;               /* 80561F04 */
static s32* sHead;                  /* 80561F08 */
static StageLoad* sLoad;            /* 80561F0C */
static StagePlace sStages[kStages]; /* 80561F10 */
static StageListHead sListHead;     /* 80562AC8 */
static s32 sSleeper;                /* 80562AD8  the thread that waits for the list */
static s32 sKey1;                   /* 80562ADC  the PlayStation 2's files were in a secret code; nobody uses these any more */
static s32 sKey2;                   /* 80562AE0 */
static StageReader* sReader;        /* 80562AE4 */

#define SECTORS(bytes) (((bytes) + kDiscSector - 1) / kDiscSector)

static void WaitForDisc(StageReader* self) {
    fn_8000D754(self->mIsThere);
}

static void WaitForJob(StageReader* self) {
    fn_8000D754(self->mAsked);
}

static void SignalJob(StageReader* self) {
    fn_8000D704(self->mAsked);
}

static void SignalDisc(StageReader* self) {
    fn_8000D704(self->mIsThere);
}

static void KeysFromData(u16* data) {
    s32 first = *data;
    s32 key = first ^ 0x9385;

    sKey2 = key | (first ^ 0xF6F3) << 16;
    sKey1 = key * 0x116;
}

/* Once: made plain data of what was in code. */
static void Decode(void* data, s32 size) {
}

static void DiscIsThere(DiscRequest* request) {
    SignalDisc(sReader);
}

static void ReadStart(u8* to, s32 where, s32 size) {
    while (DiscStatus() != kDiscIdle) {
    }
    fn_80006644(to, to + size);
    DiscReadPieces(to, where, size, DiscIsThere, -1);
}

static void RequestFinish(DiscRequest* request);

/* 0, or -1: the data is damaged */
static s32 JobReadPacked(StageReader* self) {
    Unpack unpack;
    ReadJob* job = &self->mJob;
    s32 size, left;
    s32 isFirst = 1;
    s32 result = 0;
    s32 isReading = 0;
    s32 how;

    job->mRequest.mPiece = -1;
    self->mBuffer = 0;
    left = job->mRequest.mSize;
    size = left > kBuffer ? kBuffer : left;
    ReadStart(self->mBuffers[self->mBuffer], job->mRequest.mWhere, size);
    job->mRequest.mWhere += SECTORS(size) * kDiscSector / kDiscSector;
    unpack.mData = self->mWork;
    inflateInit_(&unpack, "1.1.3", sizeof(Unpack));
    unpack.mTo = job->mRequest.mTo;
    unpack.mToLeft = self->mJob.mUnpackedSize;
    while (job->mRequest.mDone < job->mRequest.mSize) {
        WaitForDisc(self);
        left -= size;
        isReading = 0;
        job->mRequest.mDone += size;
        unpack.mFrom = self->mBuffers[self->mBuffer];
        unpack.mFromLeft = size;
        if (isFirst) {
            isFirst = 0;
            KeysFromData((u16*)unpack.mFrom);
            Decode(unpack.mFrom, size);
        } else {
            Decode(unpack.mFrom, size);
        }
        if (left > 0) {
            self->mBuffer = 1 - self->mBuffer;
            size = left > kBuffer ? kBuffer : left;
            isReading = 1;
            ReadStart(self->mBuffers[self->mBuffer], job->mRequest.mWhere, size);
            job->mRequest.mWhere += SECTORS(size) * kDiscSector / kDiscSector;
        }
        do {
            how = inflate(&unpack, 0);
            self->mJob.mUnpacked = self->mJob.mUnpackedSize - unpack.mToLeft;
            if (how != kUnpackOk && how != kUnpackDone) {
                result = -1;
                RequestFinish(&job->mRequest);
                break;
            }
            if (how == kUnpackDone) {
                break;
            }
        } while (unpack.mFromLeft != 0);
    }
    if (isReading) {
        WaitForDisc(self);
    }
    if (result == 0) {
        how = inflateEnd(&unpack);
        if (how == kUnpackOk || how == kUnpackDone) {
            if ((u32)job->mRequest.mTo >= 0x80000000) {
                DCStoreRange(job->mRequest.mTo, self->mJob.mUnpacked);
            }
        } else {
            result = -1;
        }
    }
    return result;
}

static void RequestFinish(DiscRequest* request) {
    request->mDone = request->mSize;
}

static void JobReadPlain(StageReader* self) {
    ReadJob* job = &self->mJob;
    s32 size = job->mRequest.mSize - job->mRequest.mDone;

    if (job->mRequest.mPiece > 0 && job->mRequest.mPiece < size) {
        size = job->mRequest.mPiece;
    }
    ReadStart(job->mRequest.mTo, job->mRequest.mWhere, size);
    WaitForDisc(self);
    job->mRequest.mDone += size;
    job->mRequest.mTo += size;
    job->mRequest.mWhere += SECTORS(size) * kDiscSector / kDiscSector;
}

static void StageReaderRun(s32 r3, void* data) {
    StageReader* self = data;
    ReadJob* job = &self->mJob;

    for (;;) {
        WaitForJob(self);
        while (job->mCommand != kNothing) {
            switch (job->mCommand) {
            case kReadPacked:
                self->mCopy = self->mJob;
                do {
                    self->mJob = self->mCopy;
                } while (JobReadPacked(self) != 0);
                break;
            case kReadPlain:
                JobReadPlain(self);
                break;
            case kStop:
                self->mThread = -1;
                return;
            }
            if (job->mCallback != NULL) {
                job->mCallback(&job->mRequest);
            }
            if (job->mRequest.mDone == job->mRequest.mSize) {
                job->mCommand = kNothing;
                break;
            }
        }
    }
}

static void JobStartPacked(u8* to, s32 where, s32 size, s32 unpackedSize, DiscCallback callback, s32 piece) {
    StageReader* self = sReader;
    DiscRequest* request = &self->mJob.mRequest;

    if (where > 0) {
        request->mWhere = where;
    }
    request->mTo = to;
    request->mPiece = piece;
    request->mSize = size;
    request->mDone = 0;
    self->mJob.mUnpacked = 0;
    self->mJob.mUnpackedSize = unpackedSize;
    self->mJob.mCallback = callback;
    self->mJob.mCommand = kReadPacked;
    SignalJob(self);
}

static void JobStartPlain(u8* to, s32 where, s32 size, DiscCallback callback, s32 piece) {
    StageReader* self = sReader;
    DiscRequest* request = &self->mJob.mRequest;

    if (where > 0) {
        request->mWhere = where;
    }
    request->mTo = to;
    request->mPiece = piece;
    request->mSize = size;
    request->mDone = 0;
    self->mJob.mCallback = callback;
    self->mJob.mCommand = kReadPlain;
    SignalJob(self);
}

static void StageReaderStart(StageReader* self) {
    self->mBuffer = 0;
    sReader = self;
    self->mMark = 0x1234;
    self->mThread = fn_8000D96C("STGDEC", StageReaderRun, 14, self->mStack, kStack, self);
}

static void StageReaderStop(StageReader* self) {
    self->mJob.mCommand = kStop;
    SignalJob(self);
}

static void StageListRead(DiscRequest* request) {
    u8* data;

    if (request->mDone == kDiscSector) {
        data = request->mTo - kDiscSector;
        memcpy(&sListHead, data, sizeof(StageListHead));
        sKey2 = *(s32*)data;
        sKey1 = sKey2 ^ 0xF0F0;
        Decode(&sListHead.x4_, sizeof(StageListHead) - 4);
        request->mSize = sListHead.mSectors * kDiscSector;
    }
    if (request->mSize == request->mDone) {
        fn_8000D4C0(sSleeper);
    }
}

void StagesFind(void) {
    s32 size;
    u8* memory;
    s32 i, where;
    StagePlace* places;

    size = HeapLargest(kHeapMain);
    sSleeper = fn_8000D7A4();
    memory = GV_AllocMemory(size);
    fn_80006644(memory, memory + size);
    DiscReadPieces(memory, gDataFiles[kDataFileStage].mPlace, size, StageListRead, kDiscSector);
    fn_8000D478();
    places = (StagePlace*)(memory + sizeof(StageListHead));
    where = gDataFiles[kDataFileStage].mPlace;
    Decode(places, sListHead.mCount * (s32)sizeof(StagePlace));
    for (i = 0; i < sListHead.mCount; i++) {
        memcpy(&sStages[i], &places[i], sizeof(places[i].mName));
        sStages[i].mSector = where + places[i].mSector;
    }
    GV_FreeMemory(memory);
}

/* -1: there is no such stage */
static s32 StageFind(const char* name) {
    s32 i;

    for (i = 0; i < sListHead.mCount; i++) {
        if (strcmp(sStages[i].mName, name) == 0) {
            return sStages[i].mSector;
        }
    }
    return -1;
}

/* StageFile.mKind of a group. */
enum {
    kGroupMark = 0x7F000000, kGroup1, kGroupResident, kGroupLoad2, kGroupHeap4, kGroupResidentFar,
    kGroupFirst = 0x7F010000                    /* skipped (a guess: the files the console needs before the others) */
};

static s32 GroupIsRead(s32 kind) {
    s32 isRead = 0;

    switch (kind) {
    case kGroup1:
    case kGroupResident:
    case kGroupLoad2:
    case kGroupFirst:
        isRead = 1;
        break;
    case kGroupHeap4:
        isRead = 1;
        break;
    case kGroupResidentFar:
        isRead = 1;
        break;
    }
    return isRead;
}

/* LoadFile's mode for each group's files */
static s32 GroupMode(s32 kind) {
    s32 mode = 0;

    switch (kind) {
    case kGroup1:
        mode = 0;
        break;
    case kGroupResident:
        mode = 1;
        break;
    case kGroupLoad2:
        mode = 2;
        break;
    case kGroupHeap4:
        mode = 4;
        break;
    case kGroupResidentFar:
        mode = 5;
        break;
    }
    return mode;
}

#define IS_PACKED(file) (((u32)(file)[1].mKind & 0xFF000000) == 0x7E000000)
#define PACKED_SIZE(file) ((file)[1].mKind & 0xFFFFFF)

/* The thread goes on with the next group. 0: there is none yet. */
static s32 StageReadNext(StageLoad* self, DiscRequest* request) {
    StageFile* file;

    if (self->mNext == NULL) {
        return 0;
    }
    file = self->mNext->mFile;
    if (file == NULL || file->mKind == 0) {
        self->mReading = self->mNext;
        self->mNext = NULL;
        return 0;
    }
    self->mReadTo = self->mNextMemory;
    request->mTo = self->mNextMemory;
    request->mDone = 0;
    request->mPiece = -1;
    if (IS_PACKED(file)) {
        request->mSize = PACKED_SIZE(file);
        sReader->mJob.mUnpackedSize = file->mSize;
        sReader->mJob.mUnpacked = 0;
        sReader->mJob.mCommand = kReadPacked;
    } else {
        request->mSize = file->mSize;
        sReader->mJob.mCommand = kReadPlain;
    }
    self->mReading = self->mNext;
    self->mNext = NULL;
    self->mReadState = 2;
    return 1;
}

/* A piece of the head (state 0, 1) or a whole group (2) is there. */
static void StageRead(DiscRequest* request) {
    StageLoad* self = sLoad;
    s32 count, size;

    switch (self->mReadState) {
    case 0:
        sKey2 = (self->mName << 7) + 0xA78925D9 + self->mName + sListHead.mKey;
        sKey1 = (self->mName << 7) + 0x7A88FB59 + self->mName;
        Decode(self->mMemory, kDiscSector);
        sHead = self->mHead = (s32*)self->mMemory;
        count = self->mHead[0];
        self->mCount = count;
        size = count * (s32)sizeof(StageFile) + 4;
        sHeadSize = self->mHeadSize = size;
        size = SECTORS(size) * kDiscSector;
        self->mFile = (StageFile*)(self->mHead + 1);
        if (request->mDone < size) {
            request->mPiece = size - request->mDone;
            self->mReadState = 1;
            break;
        }
        self->mReadState = 1;
    case 1:
        if (request->mDone > kDiscSector) {
            Decode(self->mMemory + kDiscSector, request->mDone - kDiscSector);
        }
        if (self->mFile->mKind == kGroupMark) {
            self->mFile++;
        }
        self->mNext = NULL;
        self->mReading = NULL;
        self->mReadState = 3;
        RequestFinish(request);
        break;
    case 2:
        if (StageReadNext(self, request) == 0) {
            self->mReadState = 3;
            RequestFinish(request);
        }
        break;
    }
}

static u8* GroupAlloc(StageLoad* self, StageFile* file) {
    s32 size = file->mSize;
    u8* memory;

    switch (file->mKind) {
    default:
        memory = HeapAlloc(kHeapMain, NULL, size, 0x80);
        break;
    case kGroupHeap4:
        memory = HeapAlloc(kHeapStage, NULL, size, 0x20);
        break;
    }
    self->mNextMemory = memory;
    fn_80006644(memory, memory + size);
    return memory;
}

static s32 GroupRead(s32 where, u8* to, StageFile* file) {
    if (IS_PACKED(file)) {
        JobStartPacked(to, where, SECTORS(PACKED_SIZE(file)) * kDiscSector, file->mSize, StageRead, -1);
        return 1;
    }
    JobStartPlain(to, where, file->mSize, StageRead, -1);
    return 0;
}

StageLoad* StageLoadBegin(const char* name) {
    s32 size, where;
    u8* memory;
    StageReader* reader;
    SemaphoreSetup setup;

    sLoad = GV_AllocMemory(sizeof(StageLoad));
    MemClear(sLoad, sizeof(StageLoad));
    sLoad->mReadState = 0;
    sLoad->mState = 0;
    size = HeapLargest(kHeapMain);
    memory = sLoad->mMemory = HeapAlloc(kHeapMain, NULL, size - (s32)sizeof(StageReader) - 0xC0, 0x40);
    reader = HeapAlloc(kHeapMain, NULL, sizeof(StageReader), 0x40);
    MemClear(reader, sizeof(StageReader));
    setup.mCount = 0;
    setup.mMost = 1;
    setup.mFirst = 0;
    reader->mAsked = fn_8000D660(&setup);
    setup.mCount = 0;
    setup.mMost = 1;
    setup.mFirst = 0;
    reader->mIsThere = fn_8000D660(&setup);
    reader->mThread = -1;
    StageReaderStart(reader);
    where = StageFind(name);
    sLoad->mWhere = where;
    sWhere = where;
    sLoad->mName = NameHash(name);
    while (DiscStatus() != kDiscIdle) {
    }
    fn_7F0FEDB4(0);
    JobStartPlain(memory, where, size - (s32)sizeof(StageReader) - 0x80, StageRead, kDiscSector);
    fn_7F0FEE48(name);
    return sLoad;
}

static s32 StageLoadStep(StageLoad* self);

s32 StageLoadUpdate(StageLoad* self) {
    s32 goesOn = StageLoadStep(self);

    if (goesOn == 0 && sReader->mThread >= 0) {
        goesOn = 1;
    }
    return goesOn;
}

/* 1 for one more group behind the last one */
static u32 FileAlignment(u32 id);

/* The files begin after a second mark in some groups. */
#define SKIP_MARK(file) if (((u32)(file)->mKind & 0xF0000000) == 0x70000000) { (file)++; }

static s32 StageLoadStep(StageLoad* self) {
    StageGroup* group;

    switch (self->mState) {
    case 0: {
        s32 headSize;
        StageGroup* group;
        s32 i, count, sectors;
        StageFile* file;

        if (self->mReadState <= 1) {
            break;
        }
        headSize = self->mHeadSize;
        group = (StageGroup*)(self->mMemory + headSize);
        self->mGroups = group;
        sectors = SECTORS(headSize) * kDiscSector;
        file = (StageFile*)(self->mHead + 1);
        count = 0;
        for (i = 0; i < self->mCount; file++, i++) {
            if (((u32)file->mKind & 0xFF000000) == 0x7F000000 && file->mKind != kGroupMark && GroupIsRead(file->mKind)) {
                group->mFile = file;
                group->mMemory = NULL;
                group->mSector = sectors / kDiscSector;
                if (IS_PACKED(file)) {
                    sectors += SECTORS(PACKED_SIZE(file)) * kDiscSector;
                } else {
                    sectors += SECTORS(file->mSize) * kDiscSector;
                }
                group++;
                count++;
            }
        }
        group->mFile = NULL;
        group->mMemory = NULL;
        MemoryShrink(self->mMemory, headSize + (count + 1) * (s32)sizeof(StageGroup));
        self->mState = 2;
        group = self->mGroups;
        self->mReading = group;
        if (group->mFile->mKind == kGroupFirst) {
            group++;
        }
        self->mUsing = group;
        self->mMode = GroupMode(group->mFile->mKind);
        self->mFile = group->mFile + 1;
        SKIP_MARK(self->mFile);
        group = self->mReading;
        group->mMemory = GroupAlloc(self, group->mFile);
        self->mReadState = 2;
        self->mNext = NULL;
        GroupRead(self->mWhere + group->mSector, self->mNextMemory, group->mFile);
    }
    case 2:
        if (self->mReading == NULL) {
            break;
        }
        if (self->mNext == NULL) {
            group = self->mReading + 1;
            if (group->mFile == NULL) {
                self->mState = 3;
                self->mNext = group;
                if (self->mReadState == 3) {
                    self->mReading = group;
                }
            } else {
                s32 isIdle = 0;
                u8 on;

                group->mMemory = GroupAlloc(self, group->mFile);
                on = OSDisableInterrupts();
                if (self->mReadState == 3) {
                    self->mReadState = 2;
                    isIdle = 1;
                    self->mReading = group;
                    self->mNext = NULL;
                } else {
                    self->mNext = group;
                }
                OSRestoreInterrupts(on);
                if (isIdle) {
                    GroupRead(self->mWhere + group->mSector, self->mNextMemory, group->mFile);
                }
            }
        }
    case 3:
        for (;;) {
            StageFile* file;
            u8* data;
            s32 size;

            if (self->mUsing >= self->mReading) {
                break;
            }
            file = self->mFile;
            SKIP_MARK(file);
            data = self->mUsing->mMemory + file->mSize;
            if (self->mMode == 2) {
                s32 size = file[1].mSize - file->mSize;
                u8* from = data;

                data = ResidentAllocAligned(size, file->mKind, FileAlignment(file->mKind));
                memcpy(data, from, size);
            }
            if (self->mMode == 5) {
                s32 size = file[1].mSize - file->mSize;
                u8* from = data;

                data = ResidentFarAllocAligned(size, file->mKind, FileAlignment(file->mKind));
                memcpy(data, from, size);
            }
            LoadFile(data, file->mKind, self->mMode);
            file++;
            if (file->mKind == kGroupMark) {
                self->mUsing++;
                file = self->mUsing->mFile;
                if (file == NULL) {
                    self->mState = 4;
                    StageReaderStop(sReader);
                    return 0;
                }
                self->mMode = GroupMode(file->mKind);
                file++;
            }
            self->mFile = file;
        }
        break;
    case 4:
        return 0;
    }
    return 1;
}

static u32 FileAlignment(u32 id) {
    switch (id >> 24) {
    case 0x13:
        return 0x20;
    default:
        return 0x10;
    }
}

void StageLoadEnd(StageLoad* self) {
    fn_8000D6C0(sReader->mAsked);
    fn_8000D6C0(sReader->mIsThere);
    GV_FreeMemory(self);
    GV_FreeMemory(sReader);
    sReader = NULL;
    fn_7F0FEE4C();
}
