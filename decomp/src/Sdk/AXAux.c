#include "Sdk/AX.h"
#include "Sdk/OS.h"

/* What goes out to the two effects and comes back. Of three buffers the sound processor fills one, the effect works on the next, and
   the sound processor adds the last to the output. */
typedef s32 AuxChannel[kAxSamples];
typedef struct AuxBuffer {
    AuxChannel mLeft, mRight, mSurround;
} AuxBuffer;
CHECK_SIZEOF(AuxBuffer, 0x780);

typedef struct AuxChannels {
    s32* mLeft;
    s32* mRight;
    s32* mSurround;
} AuxChannels;

/* AXSetMode(2): one effect with a fourth channel, in the second one's buffers */
typedef struct AuxChannels4 {
    s32* mLeft;
    s32* mRight;
    s32* mSurround;
    s32* mSurround2;
} AuxChannels4;

static AuxBuffer sAuxA[3];
static AuxBuffer sAuxB[3];
static AXAuxCallback sCallbackA;
static AXAuxCallback sCallbackB;
static void* sContextA;
static void* sContextB;
static AuxBuffer* sInputA;
static AuxBuffer* sOutputA;
static AuxBuffer* sInputB;
static AuxBuffer* sOutputB;
static u32 sInputIndex;
static u32 sOutputIndex;
static u32 sSecondIndex;
static u32 sSecondNextIndex;
static u32 sEffectIndex;

void AXInitAux(void) {
    s32 i;
    s32* a;
    s32* b;
    sCallbackA = NULL;
    sCallbackB = NULL;
    sContextA = NULL;
    sContextB = NULL;
    sInputIndex = 0;
    sOutputIndex = 1;
    sSecondIndex = 0;
    sSecondNextIndex = 1;
    sEffectIndex = 2;
    a = (s32*)sAuxA;
    b = (s32*)sAuxB;
    for (i = 0; i < 3 * kAxSamples; i++) {              /* only the first of the three */
        *a++ = 0;
        *b++ = 0;
    }
}

void AXGetAuxAInput(u32* at) {
    if (sCallbackA != NULL) {
        *at = (u32)&sAuxA[sInputIndex];
    } else {
        *at = 0;
    }
}

void AXGetAuxAInputSurround(u32* at) { *at = (u32)sAuxB[sInputIndex].mSurround; }

void AXGetAuxAOutput(u32* at) { *at = (u32)&sAuxA[sOutputIndex]; }

void AXGetAuxAOutputRight(u32* at) { *at = (u32)sAuxA[sOutputIndex].mRight; }

void AXGetAuxAOutputSurround(u32* at) { *at = (u32)sAuxA[sOutputIndex].mSurround; }

void AXGetAuxBOutputSurround(u32* at) { *at = (u32)sAuxB[sOutputIndex].mSurround; }

void AXGetAuxBInput(u32* at) {
    if (sCallbackB != NULL) {
        *at = (u32)&sAuxB[sInputIndex];
    } else {
        *at = 0;
    }
}

void AXGetAuxBOutput(u32* at) { *at = (u32)&sAuxB[sOutputIndex]; }

void AXGetSecondOutput(u32* at) { *at = (u32)&sAuxB[sSecondIndex]; }

void AXGetSecondOutputNext(u32* at) { *at = (u32)&sAuxB[sSecondNextIndex]; }

void AXProcessAux(void) {
    sInputA = &sAuxA[sInputIndex];
    sOutputA = &sAuxA[sOutputIndex];
    sInputB = &sAuxB[sInputIndex];
    sOutputB = &sAuxB[sOutputIndex];
    if (sCallbackA != NULL) {
        if (gAxMode == 2) {
            AuxChannels4 channels;
            channels.mLeft = sAuxA[sEffectIndex].mLeft;
            channels.mRight = sAuxA[sEffectIndex].mRight;
            channels.mSurround = sAuxA[sEffectIndex].mSurround;
            channels.mSurround2 = sAuxB[sEffectIndex].mSurround;
            DCInvalidateRange(channels.mLeft, sizeof(AuxBuffer));
            DCInvalidateRange(channels.mSurround2, sizeof(AuxChannel));
            sCallbackA(&channels, sContextA);
            DCFlushRangeNoSync(channels.mLeft, sizeof(AuxBuffer));
            DCFlushRangeNoSync(channels.mSurround2, sizeof(AuxChannel));
        } else {
            AuxChannels channels;
            channels.mLeft = sAuxA[sEffectIndex].mLeft;
            channels.mRight = sAuxA[sEffectIndex].mRight;
            channels.mSurround = sAuxA[sEffectIndex].mSurround;
            DCInvalidateRange(channels.mLeft, sizeof(AuxBuffer));
            sCallbackA(&channels, sContextA);
            DCFlushRangeNoSync(channels.mLeft, sizeof(AuxBuffer));
        }
    }
    if (sCallbackB != NULL && gAxMode != 2) {
        AuxChannels channels;
        channels.mLeft = sAuxB[sEffectIndex].mLeft;
        channels.mRight = sAuxB[sEffectIndex].mRight;
        channels.mSurround = sAuxB[sEffectIndex].mSurround;
        DCInvalidateRange(channels.mLeft, sizeof(AuxBuffer));
        sCallbackB(&channels, sContextB);
        DCFlushRangeNoSync(channels.mLeft, sizeof(AuxBuffer));
    }
    sInputIndex++;
    sInputIndex %= 3;
    sOutputIndex++;
    sOutputIndex %= 3;
    sSecondIndex++;
    sSecondIndex %= 2;
    sSecondNextIndex++;
    sSecondNextIndex %= 2;
    sEffectIndex++;
    sEffectIndex %= 3;
}

void AXRegisterAuxACallback(AXAuxCallback callback, void* context) {
    sCallbackA = callback;
    sContextA = context;
}
