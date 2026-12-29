#include "Runtime/Files.h"
#include "Runtime/String.h"

enum { kNoPlace = 0x28 };           /* errno: the file can't be moved in */

static inline s32 Tell(CFile* file) {
    s32 place;
    if ((file->mKind != kFileDisk && file->mKind != kFileConsole) || file->mError) {
        lbl_8027DFB8 = kNoPlace;
        return -1;
    }
    if (file->mState == kFileIdle) return file->mPlace;
    place = file->mBufferPlace + (file->mAt - file->mBuffer);
    if (file->mState >= kFileReadingBack) place -= file->mState - kFileReading;
    return place;
}

s32 ftell(CFile* file) {
    s32 place;
    LibraryLock(kLockFiles);
    place = Tell(file);
    LibraryUnlock(kLockFiles);
    return place;
}

s32 FileSeek(CFile* file, u32 place, s32 from) {
    if (file->mKind != kFileDisk || file->mError) {
        lbl_8027DFB8 = kNoPlace;
        return -1;
    }
    if (file->mState == kFileWriting) {
        if (FileWriteBuffer(file, NULL)) {
            file->mError = 1;
            file->mLeft = 0;
            lbl_8027DFB8 = kNoPlace;
            return -1;
        }
    }
    if (from == kFromHere) {
        from = kFromStart;
        place += Tell(file);
    }
    if (from != kFromEnd && file->mAccess != (kCanRead | kCanWrite) && (file->mState == kFileReading || file->mState == kFileReadingBack)) {
        if (place >= file->mPlace || place < file->mBufferPlace) {
            file->mState = kFileIdle;
        } else {
            file->mAt = file->mBuffer + (place - file->mBufferPlace);
            file->mLeft = file->mPlace - place;
            file->mState = kFileReading;
        }
    } else {
        file->mState = kFileIdle;
    }
    if (file->mState == kFileIdle) {
        if (file->mPosition != NULL && file->mPosition(file->mHandle, &place, from, file->mIdle)) {
            file->mError = 1;
            file->mLeft = 0;
            lbl_8027DFB8 = kNoPlace;
            return -1;
        }
        file->mAtEnd = 0;
        file->mPlace = place;
        file->mLeft = 0;
    }
    return 0;
}

s32 fseek(CFile* file, u32 place, s32 from) {
    s32 trouble;
    LibraryLock(kLockFiles);
    trouble = FileSeek(file, place, from);
    LibraryUnlock(kLockFiles);
    return trouble;
}
