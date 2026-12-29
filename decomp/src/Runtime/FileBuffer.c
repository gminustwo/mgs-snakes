#include "Runtime/Files.h"

void FileEmptyBuffer(CFile* file) {
    file->mAt = file->mBuffer;
    file->mLeft = file->mBufferSize;
    file->mLeft -= file->mPlace & file->mPlaceMask;
    file->mBufferPlace = file->mPlace;
}

s32 FileWriteBuffer(CFile* file, u32* written) {
    u32 count = file->mAt - file->mBuffer;
    s32 trouble;
    if (count) {
        file->mLeft = count;
        trouble = file->mWrite(file->mHandle, file->mBuffer, &file->mLeft, file->mIdle);
        if (written) *written = file->mLeft;
        if (trouble) return trouble;
        file->mPlace += file->mLeft;
    }
    FileEmptyBuffer(file);
    return 0;
}
