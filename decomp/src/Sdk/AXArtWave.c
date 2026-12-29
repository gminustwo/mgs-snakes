#include "Runtime/Convert.h"
#include "Sdk/AXArt.h"

/* The next value of a table that is read again and again, between two entries. */
void WaveStep(Wave* wave) {
    wave->mPart += wave->mStep;
    if (wave->mPart >= 1.0f) {
        f32 part = wave->mPart;

        wave->mPart -= part;        /* all of it, not only what is whole */
        wave->mAt += TO_U32(part);
        wave->mAt %= wave->mLength;
        wave->mBefore = wave->mAfter;
        wave->mAfter = wave->mTable[wave->mAt];
    }
    wave->mValue = wave->mBefore - wave->mPart * (wave->mBefore - wave->mAfter);
}
