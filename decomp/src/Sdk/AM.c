#include "Sdk/AM.h"

#include "Sdk/AR.h"
#include "Sdk/DVD.h"
#include "Sdk/OS.h"

#define kPieces 16
#define ROUND32(x) (((x) + 31) & ~31)

typedef struct AMPiece {
    DVDFileInfo mFile;              /* 0x00 */
    ARQRequest mRequest;            /* 0x3C */
    void (*mDone)(const char* path);    /* 0x5C */
    const char* mPath;              /* 0x60 */
    void* mBuffer;                  /* 0x64 */
    volatile u32 mLength;                    /* 0x68 */
    volatile u32 mRead;             /* 0x6C  so far */
    volatile u32 mPart;                      /* 0x70  the most that fits into the buffer */
    volatile u32 mStart;                     /* 0x74  in the sound memory */
    volatile u32 mAt;                        /* 0x78 */
    volatile s32 mArrived;          /* 0x7C */
} AMPiece;
CHECK_SIZEOF(AMPiece, 0x80);

static u32 sStarts[kPieces];        /* of each piece; the one after the last: where the next one goes */
static AMPiece sPieces[kPieces];
static u32 sCount;
static u32 sFree;
static u32 sReading;       /* files on their way */

static void AMPartArrived(ARQRequest* request);

/* How much to read next, in the drive's pieces of 32 bytes. */
static inline u32 NextPart(AMPiece* piece) {
    u32 left = piece->mLength - piece->mRead;
    return ROUND32(piece->mPart > left ? left : piece->mPart);
}

static void AMPartRead(s32 length, DVDFileInfo* file) {
    u32 i;
    AMPiece* piece;
    for (i = 0; i < kPieces; i++) {
        if (file == &sPieces[i].mFile) {
            piece = &sPieces[i];
            break;
        }
    }
    if (DVDGetCommandBlockStatus(&piece->mFile.mBlock) == 0) {
        ARQPostRequest(&piece->mRequest, i, kArToSoundMemory, kArqHigh, (u32)piece->mBuffer, piece->mAt, length, AMPartArrived);
        piece->mAt += length;
        piece->mRead += length;
    }
}

static void AMPartArrived(ARQRequest* request) {
    u32 i;
    AMPiece* piece;
    for (i = 0; i < kPieces; i++) {
        if (request == &sPieces[i].mRequest) {
            piece = &sPieces[i];
            break;
        }
    }
    if (piece->mRead < piece->mLength) {
        DVDReadAsyncPrio(&piece->mFile, piece->mBuffer, NextPart(piece), piece->mRead, AMPartRead, 2);
    } else {
        sReading--;
        if (piece->mDone != NULL) piece->mDone(piece->mPath);
    }
}

static void AMArrived(ARQRequest* request) {
    u32 i;
    AMPiece* piece;
    for (i = 0; i < kPieces; i++) {
        if (request == &sPieces[i].mRequest) {
            piece = &sPieces[i];
            break;
        }
    }
    piece->mArrived = 1;
}

u32 AMPush(void* data, u32 length) {
    u32 size = ROUND32(length);
    s32 enabled;
    AMPiece* piece;
    if (sFree >= size && sCount < kPieces - 1) {
        piece = &sPieces[sCount];
        enabled = OSDisableInterrupts();
        piece->mStart = sStarts[sCount];
        sCount++;
        sStarts[sCount] = piece->mStart + size;
        sFree -= size;
        piece->mArrived = 0;
        ARQPostRequest(&piece->mRequest, sCount - 1, kArToSoundMemory, kArqHigh, (u32)data, piece->mStart, size, AMArrived);
        OSRestoreInterrupts(enabled);
        while (!piece->mArrived) {}
        return piece->mStart;
    }
    return 0;
}

u32 AMPushBuffered(const char* path, void* buffer, u32 size, void (*done)(const char* path), s32 background) {
    u32 length;
    u32 index;
    AMPiece* piece;
    s32 enabled;
    s32 read;
    if (sCount < kPieces - 1) {
        index = sCount;
        piece = &sPieces[index];
        if (!DVDOpen(path, &piece->mFile)) {
            OSReport("AMPushBuffered(): Unable to open file '%s'\n", path);
            OSPanic("am.c", 494, "AM: FATAL ERROR\n");
        }
        piece->mLength = piece->mFile.mLength;
        length = ROUND32(piece->mLength);
        if (sFree >= length) {
            piece->mStart = sStarts[sCount];
            enabled = OSDisableInterrupts();
            sCount++;
            sStarts[sCount] = piece->mStart + length;
            sFree -= length;
            piece->mRead = 0;
            piece->mAt = piece->mStart;
            piece->mPart = size & ~31;
            piece->mDone = done;
            piece->mPath = path;
            piece->mBuffer = buffer;
            OSRestoreInterrupts(enabled);
            if (background == 1) {
                DVDReadAsyncPrio(&piece->mFile, piece->mBuffer, piece->mPart, 0, AMPartRead, 2);
                sReading++;
            } else {
                while (piece->mRead < piece->mLength) {
                    read = DVDReadPrio(&piece->mFile, piece->mBuffer, NextPart(piece), piece->mRead, 2);
                    piece->mRead += read;
                    piece->mArrived = 0;
                    ARQPostRequest(&piece->mRequest, index, kArToSoundMemory, kArqHigh, (u32)piece->mBuffer, piece->mAt, read, AMArrived);
                    piece->mAt += read;
                    while (!piece->mArrived) {}
                }
            }
        } else {
            return 0;
        }
    } else {
        return 0;
    }
    return piece->mStart;
}

void AMPop(void) {
    s32 enabled = OSDisableInterrupts();
    if (sReading == 0 && sCount > 1) {
        sFree += sStarts[sCount] - sStarts[sCount - 1];
        sCount--;
    }
    OSRestoreInterrupts(enabled);
}

u32 AMGetZeroBuffer(void) { return sStarts[0]; }

void AMInit(u32 memory, u32 size) {
    u8 room[256 + 32];
    u8* zeros;
    u32 i;
    sCount = 0;
    sStarts[0] = memory;
    sFree = size;
    sReading = 0;
    zeros = (u8*)ROUND32((u32)room);
    for (i = 0; i < 256; i++) zeros[i] = 0;
    AMPush(zeros, 256);
}
