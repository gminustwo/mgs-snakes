#include "Runtime/String.h"

s32 TextSourceStep(void* data, s32 c, s32 what) {
    TextSource* source = (TextSource*)data;
    s32 next;
    switch (what) {
    case kTextNext:
        next = (u8)*source->mAt;
        if ((char)next == '\0') {
            source->mEnded = 1;
            return -1;
        }
        source->mAt++;
        return next;
    case kTextBack:
        if (!source->mEnded) {
            source->mAt--;
        } else {
            source->mEnded = 0;
        }
        return c;
    case kTextEnded:
        return source->mEnded;
    }
    return 0;
}
