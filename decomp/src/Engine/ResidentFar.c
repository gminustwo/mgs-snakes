#include "Engine/Resident.h"
#include "Engine/MemoryMap.h"
#include "Engine/Resource.h"

static ResidentFile* sMarked;       /* 805B0C28 */
static ResidentFile* sFirst;        /* 805B0C2C */

void ResidentFarClear(void) {
    sFirst = (ResidentFile*)gResidentFarEnd;
}

void ResidentFarMark(void) {
    sMarked = sFirst;
}

void ResidentFarBack(void) {
    sFirst = sMarked;
}

void* ResidentFarAllocAligned(s32 size, s32 id, u32 align) {
    ResidentFile* next = sFirst;
    ResidentFile* file;
    u32 at = (u32)next - size;

    at -= at % align;
    size = (u32)next - at + sizeof(ResidentFile);
    file = (ResidentFile*)((u8*)next - size);
    sFirst = file;
    file->mSize = size;
    file->mId = id;
    return file + 1;
}

void ResidentFarLoad(void) {
    ResidentFile* file;

    for (file = sFirst; file < (ResidentFile*)gResidentFarEnd; file = (ResidentFile*)((u8*)file + file->mSize)) {
        if (file->mId != 0) {
            LoadFile(file + 1, file->mId, 6);
        }
    }
}
