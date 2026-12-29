#include "Sdk/AX.h"
#include "Sdk/OS.h"

/* What voices leave standing when they are stopped at once would click: it is summed up here and faded out. */
typedef struct DepopFade {
    u16 mValueHigh, mValueLow;
    s16 mStep;                      /* added with every sample */
} DepopFade;

typedef struct DepopBlock {
    DepopFade mLeft, mRight, mSurround;
    DepopFade mAuxALeft, mAuxARight, mAuxASurround;
    DepopFade mAuxBLeft, mAuxBRight, mAuxBSurround;
} DepopBlock;
CHECK_SIZEOF(DepopBlock, 0x36);

static DepopBlock sBlock;
static s32 sLeft, sRight, sSurround;
static s32 sAuxALeft, sAuxARight, sAuxASurround;
static s32 sAuxBLeft, sAuxBRight, sAuxBSurround;

enum { kMostStep = 20 };

u32 AXGetDepop(void) { return (u32)&sBlock; }

#define FADE(sum, fade)                                 \
    if ((step = (sum) / kAxSamples) != 0) {              \
        if (step > kMostStep) step = kMostStep;         \
        if (step < -kMostStep) step = -kMostStep;       \
        *(s32*)&(fade).mValueHigh = (sum);              \
        (sum) -= step * kAxSamples;                     \
        (fade).mStep = (s16)-step;                      \
    } else {                                            \
        (sum) = 0;                                      \
        *(s32*)&(fade).mValueHigh = 0;                  \
        (fade).mStep = 0;                               \
    }

void AXPrintDepop(void) {
    s32 step;
    FADE(sLeft, sBlock.mLeft);
    FADE(sRight, sBlock.mRight);
    FADE(sSurround, sBlock.mSurround);
    FADE(sAuxALeft, sBlock.mAuxALeft);
    FADE(sAuxARight, sBlock.mAuxARight);
    FADE(sAuxASurround, sBlock.mAuxASurround);
    FADE(sAuxBLeft, sBlock.mAuxBLeft);
    FADE(sAuxBRight, sBlock.mAuxBRight);
    FADE(sAuxBSurround, sBlock.mAuxBSurround);
    DCFlushRange(&sBlock, sizeof(sBlock));
}

void AXInitDepop(void) {
    sLeft = sRight = sSurround = sAuxALeft = sAuxARight = sAuxASurround = sAuxBLeft = sAuxBRight = sAuxBSurround = 0;
}

void AXAddDepop(AXParams* params) {
    sLeft += params->mDepop.mLeft;
    sAuxALeft += params->mDepop.mAuxALeft;
    sAuxBLeft += params->mDepop.mAuxBLeft;
    sRight += params->mDepop.mRight;
    sAuxARight += params->mDepop.mAuxARight;
    sAuxBRight += params->mDepop.mAuxBRight;
    sSurround += params->mDepop.mSurround;
    sAuxASurround += params->mDepop.mAuxASurround;
    sAuxBSurround += params->mDepop.mAuxBSurround;
}
