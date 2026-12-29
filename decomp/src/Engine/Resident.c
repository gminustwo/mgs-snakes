#include "Engine/Resident.h"
#include "Engine/MemoryMap.h"
#include "Engine/Resource.h"

static s32 sSharedUsers2;           /* 805AC8F0 */
static s32 sSharedSize2;            /* 805AC8F4 */
static void* sShared2;              /* 805AC8F8 */
static s32 sSharedUsers1;           /* 805AC8FC */
static s32 sSharedSize1;            /* 805AC900 */
static void* sShared1;              /* 805AC904 */
static ResidentFile* sMarked;       /* 805AC908 */
static ResidentFile* sFirst;        /* 805AC90C */

void ResidentClear(void) {
    sFirst = (ResidentFile*)gResidentEnd;
    sShared1 = NULL;
    sSharedSize1 = 0;
    sSharedUsers1 = 0;
    sShared2 = NULL;
    sSharedSize2 = 0;
    sSharedUsers2 = 0;
}

void ResidentMark(void) {
    sMarked = sFirst;
}

void ResidentBack(void) {
    sFirst = sMarked;
    sShared1 = NULL;
    sSharedSize1 = 0;
    sSharedUsers1 = 0;
    sShared2 = NULL;
    sSharedSize2 = 0;
    sSharedUsers2 = 0;
}

void* ResidentAlloc(s32 size, s32 id) {
    ResidentFile* next = sFirst;
    ResidentFile* file;

    sFirst = (ResidentFile*)(((u32)next - size & ~31) - sizeof(ResidentFile));
    file = sFirst;
    file->mSize = (u8*)next - (u8*)file;
    file->mId = id;
    return file + 1;
}

void* ResidentAllocAligned(s32 size, s32 id, u32 align) {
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

void ResidentLoad(void) {
    ResidentFile* file;

    for (file = sFirst; file < (ResidentFile*)gResidentEnd; file = (ResidentFile*)((u8*)file + file->mSize)) {
        if (file->mId != 0) {
            LoadFile(file + 1, file->mId, 3);
        }
    }
}

void* ResidentShare(s32 which, s32 size, s32 user) {
    void* at;

    if (which == 0) {
        if ((at = sShared1) == NULL) {
            at = ResidentAlloc(size, 0);
            sShared1 = at;
            sSharedSize1 = size;
        }
        sSharedUsers1 |= user;
    } else {
        if ((at = sShared2) == NULL) {
            at = ResidentAlloc(size, 0);
            sShared2 = at;
            sSharedSize2 = size;
        }
        sSharedUsers2 |= user;
    }
    return at;
}
