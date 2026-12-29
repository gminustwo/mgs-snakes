#include "Runtime/Files.h"
#include "Runtime/Stdio.h"
#include "Runtime/Trk.h"

static u8 sErrorBuffer[256], sOutBuffer[256], sInBuffer[256];

#define CONSOLE(number, access, buffering, buffer, next)                                                                       \
    { number, 0, access, buffering, kFileConsole, 0, 0, 0, 0, 0, 0, 0, 0, { 0 }, 0, buffer, 256, buffer, 0, 0, 0, 0, NULL,            \
      TrkConsoleRead, ConsoleWrite, TrkConsoleClose, NULL, next }

CFile gStdFiles[4] = {
    CONSOLE(0, kCanRead, kByLine, sInBuffer, &gStdFiles[1]),
    CONSOLE(1, kCanWrite, kByLine, sOutBuffer, &gStdFiles[2]),
    CONSOLE(2, kCanWrite, kUnbuffered, sErrorBuffer, &gStdFiles[3]),
};

void fn_8000F524(void) {
    CFile* file = &gStdFiles[0];
    CFile* last;
    LibraryLock(kLockFiles);
    while (file != NULL) {
        if (file->mKind != kFileClosed) fclose(file);
        last = file;
        file = file->mNext;
        if (last->mAllocated) {                                     
            free(last);
        } else {
            last->mKind = kFileMemory;
            if (file != NULL && file->mAllocated) last->mNext = NULL;
        }
    }
    LibraryUnlock(kLockFiles);
}

s32 fn_8000F4B4(void) {
    s32 result = 0;
    CFile* file = &gStdFiles[0];
    while (file != NULL) {
        if (file->mKind != kFileClosed && fflush(file)) result = -1;
        file = file->mNext;
    }
    return result;
}
