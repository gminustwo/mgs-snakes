#ifndef RUNTIME_FILES_H
#define RUNTIME_FILES_H

#include "types.h"

/* The C library's files. Only three exist, the console's: 0 is read, 1 and 2 are written, all through the debugger's cable. */

typedef s32 (*CFileCall)(u32 handle, u8* data, u32* count, void (*idle)(void));                 /* 0 when it worked, else a trouble */
typedef s32 (*CFilePlaceCall)(u32 handle, u32* place, s32 from, void (*idle)(void));

enum { kFileClosed, kFileDisk, kFileConsole, kFileMemory };         /* mKind (a guess, but for 0 and 1) */
enum { kUnbuffered, kByLine, kFullyBuffered };                      /* mBuffering */
enum { kCanRead = 1, kCanWrite = 2, kAppends = 4 };                 /* mAccess, bits */
enum { kFileIdle, kFileWriting, kFileReading, kFileReadingBack };   /* mState; above 2: that many characters less 2 were put back */
enum { kFromStart, kFromHere, kFromEnd };                           /* fseek */

typedef struct CFile {
    u32 mHandle;                    /* 0x00 */
    u32 mOpenMode : 2;              /* 0x04 */
    u32 mAccess : 3;
    u32 mBuffering : 2;
    u32 mKind : 3;
    u32 mOrientation : 2;           /* 1: bytes, 2: wide characters, once one of them was used */
    u32 mBinary : 1;
    u32 : 19;
    u8 mState : 3;                  /* 0x08 */
    u8 mOwnsBuffer : 1;             /* closing frees it */
    u8 : 4;
    u8 mAtEnd;                      /* 0x09 */
    u8 mError;                      /* 0x0A */
    u8 x0b_;
    u8 mAllocated;                  /* 0x0C  not one of gStdFiles: closing it frees it */
    u8 x0d_[11];
    u32 mPlace;                     /* 0x18  in the file: where the next buffer goes */
    u8* mBuffer;                    /* 0x1C */
    u32 mBufferSize;                /* 0x20 */
    u8* mAt;                        /* 0x24  in the buffer */
    u32 mLeft;                      /* 0x28  bytes from there: free ones when writing */
    u32 mPlaceMask;                 /* 0x2C  the bits of mPlace that lie in one buffer */
    u32 x30_;
    u32 mBufferPlace;               /* 0x34  where in the file the buffer starts */
    CFilePlaceCall mPosition;       /* 0x38 */
    CFileCall mRead;                /* 0x3C */
    CFileCall mWrite;               /* 0x40 */
    s32 (*mClose)(u32 handle);      /* 0x44 */
    void (*mIdle)(void);            /* 0x48 */
    struct CFile* mNext;            /* 0x4C */
} CFile;
CHECK_OFFSETOF(CFile, mAtEnd, 0x09);
CHECK_OFFSETOF(CFile, mPlace, 0x18);
CHECK_OFFSETOF(CFile, mPosition, 0x38);
CHECK_SIZEOF(CFile, 0x50);

extern CFile gStdFiles[4];                                              /* 801DEA68  the last one is not in use */

s32 FileWriteBuffer(CFile* file, u32* written);                         /* 80011530  writes out what the buffer holds */
void FileEmptyBuffer(CFile* file);                                      /* 800115F4 */
u32 FileWrite(const void* data, u32 size, u32 count, CFile* file);      /* 80011658  fwrite without the lock */
u32 fwrite(const void* data, u32 size, u32 count, CFile* file);         /* 80011964 */
s32 fflush(CFile* file);                                                /* 800119E0 */
s32 fclose(CFile* file);                                                /* 80011B18 */
s32 fseek(CFile* file, u32 place, s32 from);                            /* 80011CD4 */
s32 FileSeek(CFile* file, u32 place, s32 from);                         /* 80011D40  fseek without the lock */
s32 ftell(CFile* file);                                                 /* 80011F7C */
s32 fwide(CFile* file, s32 mode);                                       /* 8001508C */
s32 fn_8000F4B4(void);                                                  /* writes out all files */
void fn_8000F524(void);                                                 /* closes all files */

extern void (*lbl_8027DFA8)(void);                                      /* closes the files when the program ends */
void FilesCloseAtExit(void);                                            /* 8001257C */

/* What only one thread at a time may use. This program has no locks: the functions are empty. */
enum { kLockFiles = 2 };
void LibraryUnlock(s32 which);                                          /* 80011628 */
void LibraryLock(s32 which);                                            /* 8001162C */
void LibraryFreeLocks(void);                                            /* 80011630 */

/* The console's call in the table of files */
s32 ConsoleWrite(u32 handle, u8* data, u32* count, void (*idle)(void));         /* 80014FBC */

#endif
