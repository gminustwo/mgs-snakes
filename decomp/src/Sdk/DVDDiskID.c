#include "Runtime/String.h"
#include "Sdk/DVD.h"

enum { kAny = 0xFF };

/* A name that is empty on one side fits any game, but no company. */
s32 DVDCompareDiskID(const DVDDiskID* a, const DVDDiskID* b) {
    if (a->mGame[0] != '\0' && b->mGame[0] != '\0' && strncmp(a->mGame, b->mGame, 4) != 0) return 0;
    if (a->mCompany[0] == '\0' || b->mCompany[0] == '\0' || strncmp(a->mCompany, b->mCompany, 2) != 0) return 0;
    if (a->mDisk != kAny && b->mDisk != kAny && a->mDisk != b->mDisk) return 0;
    if (a->mVersion != kAny && b->mVersion != kAny && a->mVersion != b->mVersion) return 0;
    return 1;
}
