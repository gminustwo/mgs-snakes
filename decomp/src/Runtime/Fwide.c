#include "Runtime/Files.h"

enum { kNeither, kBytes, kWide };

/* Decides once whether a file holds bytes (mode below 0) or wide characters (above 0). Returns which it is, in the same way. */
s32 fwide(CFile* file, s32 mode) {
    s32 result;

    if (file == NULL || file->mKind == kFileClosed) return 0;
    switch (file->mOrientation) {
    case kNeither:
        if (mode > 0) {
            file->mOrientation = kWide;
        } else if (mode < 0) {
            file->mOrientation = kBytes;
        }
        result = mode;
        break;
    case kWide:
        result = 1;
        break;
    case kBytes:
        result = -1;
        break;
    }
    return result;
}
