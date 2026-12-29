#include "Runtime/Files.h"
#include "Runtime/Stdio.h"

s32 fclose(CFile* file) {
    s32 flushed, closed;
    if (file == NULL) return -1;
    if (file->mKind == kFileClosed) return 0;
    flushed = fflush(file);
    closed = file->mClose(file->mHandle);
    file->mKind = kFileClosed;
    file->mHandle = 0;
    if (file->mOwnsBuffer) free(file->mBuffer);
    return flushed || closed ? -1 : 0;
}

s32 fflush(CFile* file) {
    u32 place;
    if (file == NULL) return fn_8000F4B4();
    if (file->mError || file->mKind == kFileClosed) return -1;
    if (file->mAccess == kCanRead) return 0;
    if (file->mState >= kFileReadingBack) file->mState = kFileReading;
    if (file->mState == kFileReading) file->mLeft = 0;
    if (file->mState != kFileWriting) {
        file->mState = kFileIdle;
        return 0;
    }
    if (file->mKind != kFileDisk) {
        place = 0;
    } else {
        place = ftell(file);
    }
    if (FileWriteBuffer(file, NULL)) {
        file->mError = 1;
        file->mLeft = 0;
        return -1;
    }
    file->mState = kFileIdle;
    file->mPlace = place;
    file->mLeft = 0;
    return 0;
}
