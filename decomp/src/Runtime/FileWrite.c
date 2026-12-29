#include "Runtime/Files.h"
#include "Runtime/String.h"

u32 fwrite(const void* data, u32 size, u32 count, CFile* file) {
    u32 written;
    LibraryLock(kLockFiles);
    written = FileWrite(data, size, count, file);
    LibraryUnlock(kLockFiles);
    return written;
}

u32 FileWrite(const void* data, u32 size, u32 count, CFile* file) {
    const u8* from;
    u32 left;
    u32 written;
    u32 part;
    s32 gather;
    u8* lineEnd;
    u8* buffer;
    u32 bufferSize;
    if (fwide(file, 0) == 0) fwide(file, -1);
    left = size * count;
    if (left == 0 || file->mError || file->mKind == kFileClosed) return 0;
    if (file->mKind == kFileConsole) FilesCloseAtExit();

    gather = !file->mBinary || file->mBuffering == kFullyBuffered || file->mBuffering == kByLine;
    if (file->mState == kFileIdle && file->mAccess & kCanWrite) {
        if (file->mAccess & kAppends) {
            if (fseek(file, 0, kFromEnd)) return 0;
        }
        file->mState = kFileWriting;
        FileEmptyBuffer(file);
    }
    if (file->mState != kFileWriting) {
        file->mError = 1;
        file->mLeft = 0;
        return 0;
    }

    from = (const u8*)data;
    written = 0;
    if (left && (file->mAt != file->mBuffer || gather)) {
        file->mLeft = file->mBufferSize - (file->mAt - file->mBuffer);
        do {
            lineEnd = NULL;
            part = file->mLeft;
            if (part > left) part = left;
            if (file->mBuffering == kByLine && part) {
                if ((lineEnd = (u8*)memrchr(from, '\n', part)) != NULL) part = lineEnd + 1 - from;
            }
            if (part) {
                memcpy(file->mAt, from, part);
                from += part;
                written += part;
                left -= part;
                file->mAt += part;
                file->mLeft -= part;
            }
            if (file->mLeft == 0 || lineEnd != NULL || file->mBuffering == kUnbuffered) {
                if (FileWriteBuffer(file, NULL)) {
                    file->mError = 1;
                    left = 0;
                    file->mLeft = 0;
                    break;
                }
            }
        } while (left && gather);
    }
    if (left && !gather) {              /* straight from the caller's data */
        buffer = file->mBuffer;
        bufferSize = file->mBufferSize;
        file->mBuffer = (u8*)from;
        file->mBufferSize = left;
        file->mAt = (u8*)from + left;
        if (FileWriteBuffer(file, &part)) {
            file->mError = 1;
            file->mLeft = 0;
        }
        written += part;
        file->mBuffer = buffer;
        file->mBufferSize = bufferSize;
        FileEmptyBuffer(file);
        file->mLeft = 0;
    }
    if (file->mBuffering != kFullyBuffered) file->mLeft = 0;
    return (written + size - 1) / size;
}
