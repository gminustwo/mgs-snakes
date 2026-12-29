#include "Sdk/VI.h"

#include "Sdk/GX.h"
#include "Sdk/Hardware.h"
#include "Sdk/OS.h"
#include "Sdk/SI.h"

/* Sends the picture to the television. A new setting is worked out in a copy of the registers and gets into them between two pictures. */

typedef struct ViTiming {
    u8 mSync;                       /* 0x00  half lines of the first, second and third part of the vertical sync */
    u16 mLines;                     /* 0x02  of the picture, in one field */
    u16 mBeforeOdd;                 /* 0x04  half lines without a picture before and after it, for each field */
    u16 mBeforeEven;
    u16 mAfterOdd;
    u16 mAfterEven;
    u8 mBurstStart[4];              /* 0x0C */
    u16 mBurstEnd[4];               /* 0x10 */
    u16 mHalfLines;                 /* 0x18  of a whole field */
    u16 mHalfLine;                  /* 0x1A  its width */
    u8 mSyncWidth;                  /* 0x1C */
    u8 mColorStart;
    u8 mColorEnd;                   /* 0x1E */
    u8 mBlankEnd;
    u16 mBlankStart;                /* 0x20 */
    u8 mDigitalBlankEnd;
    u16 mDigitalBlankStart;         /* 0x24 */
} ViTiming;
CHECK_SIZEOF(ViTiming, 0x26);

typedef struct ViPicture {          /* what the game asked for, and that moved to fit the screen */
    u16 mLeft;
    u16 mTop;
    u16 mWidth;                     /* 0x04 */
    u16 mHeight;
    u16 mFitLeft;                   /* 0x08 */
    u16 mFitTop;
    u16 mFitHeight;                 /* 0x0C */
    u16 mFitFrom;
    u16 mFitLines;                  /* 0x10 */
    u16 mBufferWidth;
    u16 mBufferHeight;              /* 0x14 */
    u16 mFromX;                     /* the part of the buffer that is shown */
    u16 mFromY;                     /* 0x18 */
    u16 mLineWidth;
    u16 mLines;                     /* 0x1C */
    s32 mFields;                    /* 0x20  GXRenderModeObj::mFields */
    u32 mScan;                      /* 0x24  kViInterlaced and so on */
    u32 mTv;                        /* 0x28  kViNtsc and so on */
    u8 mWordsPerLine;               /* 0x2C  words of 32 bytes */
    u8 mWordsToNext;
    u8 mWordsToRead;
    u32 mBuffer;                    /* 0x30 */
    u32 mTopField;                  /* 0x34 */
    u32 mBottomField;
    u8 mFirstPixel;                 /* 0x3C  of the first word */
    s32 mBlack;                     /* 0x40 */
    s32 mIs3D;                      /* 0x44  then there is a buffer for the right eye */
    u32 mRightBuffer;               /* 0x48 */
    u32 mRightTopField;
    u32 mRightBottomField;          /* 0x50 */
    const ViTiming* mTiming;        /* 0x54 */
} ViPicture;
CHECK_SIZEOF(ViPicture, 0x58);

enum { kViRegs = 59 };
#define MODE(tv, scan) (((tv) << 2) + (scan))

#ifdef __MWERKS__
u32 gTelevision : 0x800000CC;       /* the kind of television the console was made for */
#define CountZeros(word) __cntlzw(word)
#else
#define gTelevision (*(u32*)0x800000CC)
static inline s32 CountZeros(u32 word) { return word == 0 ? 32 : __builtin_clz(word); }
#endif

static const char* sVersion = "<< Dolphin SDK - VI\trelease build: Apr 17 2003 12:33:22 (0x2301) >>";

static ViTiming sTimings[10] = {
    {6, 240, 24, 25, 3, 2, {12, 13, 12, 13}, {520, 519, 520, 519}, 525, 429, 64, 71, 105, 162, 373, 122, 412},
    {6, 240, 24, 24, 4, 4, {12, 12, 12, 12}, {520, 520, 520, 520}, 526, 429, 64, 71, 105, 162, 373, 122, 412},
    {5, 287, 35, 36, 1, 0, {13, 12, 11, 10}, {619, 618, 617, 620}, 625, 432, 64, 75, 106, 172, 380, 133, 420},
    {5, 287, 33, 33, 2, 2, {13, 11, 13, 11}, {619, 621, 619, 621}, 624, 432, 64, 75, 106, 172, 380, 133, 420},
    {6, 240, 24, 25, 3, 2, {16, 15, 14, 13}, {518, 517, 516, 519}, 525, 429, 64, 78, 112, 162, 373, 122, 412},
    {6, 240, 24, 24, 4, 4, {16, 14, 16, 14}, {518, 520, 518, 520}, 526, 429, 64, 78, 112, 162, 373, 122, 412},
    {12, 480, 48, 48, 6, 6, {24, 24, 24, 24}, {1038, 1038, 1038, 1038}, 1050, 429, 64, 71, 105, 162, 373, 122, 412},
    {12, 480, 44, 44, 10, 10, {24, 24, 24, 24}, {1038, 1038, 1038, 1038}, 1050, 429, 64, 71, 105, 168, 379, 122, 412},
    {6, 241, 24, 25, 1, 0, {12, 13, 12, 13}, {520, 519, 520, 519}, 525, 429, 64, 71, 105, 159, 370, 122, 412},
    {12, 480, 48, 48, 6, 6, {24, 24, 24, 24}, {1038, 1038, 1038, 1038}, 1050, 429, 64, 71, 105, 180, 391, 122, 412},
};
static u16 sFilter[25] = {496, 476, 430, 372, 297, 219, 142, 70, 12, 226, 203, 192, 196, 207, 222, 236, 252, 8, 15, 19, 19, 15, 12, 8, 1};

static u16 sNext[kViRegs];
static u16 sFlushed[kViRegs];
static ViPicture sPicture;

static s32 sInitialized;
static volatile u32 sRetraces;
static volatile u32 sIsFlushed;
static OSThreadQueue sQueue;
static VIRetraceCallback sBefore;
static VIRetraceCallback sAfter;
static void (*sOnPosition)(s16 x, s16 y);
static u32 sEncoder;
static s16 sMoveX;
static s16 sMoveY;
static volatile u32 sModeChanges;
static volatile u64 sChanged;
static volatile u32 sFlushedModeChanges;
static volatile u64 sFlushedChanged;
static const ViTiming* sCurrentTiming;
static u32 sCurrentTv;
static u32 sNextBuffer;
static u32 sCurrentBuffer;
static u32 sHasBuffer;
static u32 sWarned;                 /* of the kind of television nobody has */

static u32 ViIsFirstHalf(void);
static void ViPosition(s16* x, s16* y);

#define BIT_OF(index) (1ull << (63 - (index)))
#define SET_NEXT(index, value)                                                                 \
    sNext[index] = (value);                                                                    \
    sChanged |= BIT_OF(index)

static inline s32 FirstOf(u64 bits) {
    u32 high;
    u32 low;
    s32 zeros;
    high = (u32)(bits >> 32);
    low = (u32)(bits & 0xFFFFFFFF);
    zeros = CountZeros(high);
    if (zeros < 32) return zeros;
    return 32 + CountZeros(low);
}

static inline s32 WriteRegs(void) {
    s32 reg;
    if (!(sFlushedModeChanges == 1 && ViIsFirstHalf() == 0)) {
        while (sFlushedChanged != 0) {
            reg = FirstOf(sFlushedChanged);
            gViRegs[reg] = sFlushed[reg];
            sFlushedChanged &= ~BIT_OF(reg);
        }
        sFlushedModeChanges = 0;
        sCurrentTiming = sPicture.mTiming;
        sCurrentTv = sPicture.mTv;
        sCurrentBuffer = sNextBuffer;
        return 1;
    }
    return 0;
}

static void ViInterrupt(s16 interrupt, OSContext* context) {
    OSContext own;
    s16 x;
    s16 y;
    u16 reg;
    u32 from = 0;
    reg = gViRegs[24];
    if (reg & 0x8000) {
        gViRegs[24] = reg & ~0x8000;
        from |= 1;
    }
    reg = gViRegs[26];
    if (reg & 0x8000) {
        gViRegs[26] = reg & ~0x8000;
        from |= 2;
    }
    reg = gViRegs[28];
    if (reg & 0x8000) {
        gViRegs[28] = reg & ~0x8000;
        from |= 4;
    }
    reg = gViRegs[30];
    if (reg & 0x8000) {
        gViRegs[30] = reg & ~0x8000;
        from |= 8;
    }
    if ((from & 4) || (from & 8)) {
        OSClearContext(&own);
        OSSetCurrentContext(&own);
        if (sOnPosition != NULL) {
            ViPosition(&x, &y);
            sOnPosition(x, y);
        }
        OSClearContext(&own);
        OSSetCurrentContext(context);
        return;
    }
    sRetraces++;
    OSClearContext(&own);
    OSSetCurrentContext(&own);
    if (sBefore != NULL) sBefore(sRetraces);
    if (sIsFlushed) {
        if (WriteRegs()) {
            sIsFlushed = 0;
            SIRefreshSamplingRate();
        }
    }
    if (sAfter != NULL) {
        OSClearContext(&own);
        sAfter(sRetraces);
    }
    OSWakeupThread(&sQueue);
    OSClearContext(&own);
    OSSetCurrentContext(context);
}

VIRetraceCallback VISetPreRetraceCallback(VIRetraceCallback function) {
    s32 enabled;
    VIRetraceCallback old = sBefore;
    enabled = OSDisableInterrupts();
    sBefore = function;
    OSRestoreInterrupts(enabled);
    return old;
}

VIRetraceCallback VISetPostRetraceCallback(VIRetraceCallback function) {
    s32 enabled;
    VIRetraceCallback old = sAfter;
    enabled = OSDisableInterrupts();
    sAfter = function;
    OSRestoreInterrupts(enabled);
    return old;
}

static const ViTiming* ViTimingOf(u32 mode) {
    switch (mode) {
    case MODE(kViNtsc, kViInterlaced): return &sTimings[0];
    case MODE(kViNtsc, kViOneField): return &sTimings[1];
    case MODE(kViPal, kViInterlaced): return &sTimings[2];
    case MODE(kViPal, kViOneField): return &sTimings[3];
    case MODE(kViEurgb60, kViInterlaced): return &sTimings[0];
    case MODE(kViEurgb60, kViOneField): return &sTimings[1];
    case MODE(kViMpal, kViInterlaced): return &sTimings[4];
    case MODE(kViMpal, kViOneField): return &sTimings[5];
    case MODE(kViNtsc, kViProgressive): return &sTimings[6];
    case MODE(kViNtsc, kVi3D): return &sTimings[7];
    case MODE(kViDebugPal, kViInterlaced): return &sTimings[2];
    case MODE(kViDebugPal, kViOneField): return &sTimings[3];
    case 24: return &sTimings[8];   /* like kViNtsc, moved a little */
    case 26: return &sTimings[9];
    }
    return NULL;
}

static void ViStart(s32 mode) {
    volatile u32 i;
    const ViTiming* timing;
    u32 scan;
    u32 tv;
    u32 line;
    u32 across;
    u16 config;
    scan = mode & 2;
    tv = (u32)mode >> 2;
    gTelevision = tv;
    timing = ViTimingOf(mode);

    gViRegs[1] = 2;
    for (i = 0; i < 1000; i++) {}
    gViRegs[1] = 0;
    gViRegs[3] = timing->mHalfLine;
    gViRegs[2] = timing->mColorEnd | timing->mColorStart << 8;
    gViRegs[5] = timing->mSyncWidth | timing->mBlankEnd << 7;
    gViRegs[4] = timing->mBlankStart << 1;
    gViRegs[0] = timing->mSync;
    gViRegs[7] = timing->mBeforeOdd + timing->mLines * 2 - 2;
    gViRegs[6] = timing->mAfterOdd + 2;
    gViRegs[9] = timing->mBeforeEven + timing->mLines * 2 - 2;
    gViRegs[8] = timing->mAfterEven + 2;
    gViRegs[11] = timing->mBurstStart[0] | timing->mBurstEnd[0] << 5;
    gViRegs[10] = timing->mBurstStart[2] | timing->mBurstEnd[2] << 5;
    gViRegs[13] = timing->mBurstStart[1] | timing->mBurstEnd[1] << 5;
    gViRegs[12] = timing->mBurstStart[3] | timing->mBurstEnd[3] << 5;
    gViRegs[36] = 0x2828;
    gViRegs[27] = 1;
    gViRegs[26] = 0x1001;
    line = timing->mHalfLines / 2 + 1;
    across = timing->mHalfLine + 1;
    gViRegs[25] = across;
    gViRegs[24] = line | 0x1000;
    if (mode != 2 && mode != 3 && mode != 26) {
        config = scan << 2 | 1 | tv << 8;
        gViRegs[1] = config;
        gViRegs[54] = 0;
    } else {
        config = tv << 8 | 5;
        gViRegs[1] = config;
        gViRegs[54] = 1;
    }
}

#define CLAMPED(x, low, high) ((x) > (high) ? (high) : (x) < (low) ? (low) : (x))
#define LARGER(a, b) ((a) > (b) ? (a) : (b))
#define SMALLER(a, b) ((a) < (b) ? (a) : (b))

/* Moves the picture as far as the console's owner set it, and cuts off what is then beside the screen. */
static inline void Fit(u16 lines) {
    s32 divisor;
    s32 half;       /* a long: 0 is an int, and the compiler works out each bound twice */
    sPicture.mFitLeft = CLAMPED((s16)sPicture.mLeft + sMoveX, 0, 720 - sPicture.mWidth);
    divisor = sPicture.mFields == 0 ? 2 : 1;
    half = sPicture.mTop & 1;
    sPicture.mFitTop = LARGER((s16)sPicture.mTop + sMoveY, half);
    sPicture.mFitHeight = sPicture.mHeight + SMALLER((s16)sPicture.mTop + sMoveY - half, 0) -
                          LARGER((s16)sPicture.mTop + (s16)sPicture.mHeight + sMoveY - ((s16)lines * 2 - half), 0);
    sPicture.mFitFrom = sPicture.mFromY - SMALLER((s16)sPicture.mTop + sMoveY - half, 0) / divisor;
    sPicture.mFitLines = sPicture.mLines + SMALLER((s16)sPicture.mTop + sMoveY - half, 0) / divisor -
                         LARGER((s16)sPicture.mTop + (s16)sPicture.mHeight + sMoveY - ((s16)lines * 2 - half), 0) / divisor;
}

static inline void ReadMove(void) {
    OSSram* sram = OSLockSram();
    sMoveX = sram->mDisplayOffset;
    sMoveY = 0;
    OSUnlockSram(0);
}

void VIInit(void) {
    u16 config;
    u32 tv;
    u32 television;
    if (sInitialized) return;
    OSRegisterVersion(sVersion);
    sInitialized = 1;
    sEncoder = 1;
    if (!(gViRegs[1] & 1)) ViStart(0);
    sRetraces = 0;
    sChanged = 0;
    sFlushedChanged = 0;
    sModeChanges = 0;
    sFlushedModeChanges = 0;
    sIsFlushed = 0;

    gViRegs[39] = sFilter[0] | (sFilter[1] & 0x3F) << 10;
    gViRegs[38] = sFilter[1] >> 6 | sFilter[2] << 4;
    gViRegs[41] = sFilter[3] | (sFilter[4] & 0x3F) << 10;
    gViRegs[40] = sFilter[4] >> 6 | sFilter[5] << 4;
    gViRegs[43] = sFilter[6] | (sFilter[7] & 0x3F) << 10;
    gViRegs[42] = sFilter[7] >> 6 | sFilter[8] << 4;
    gViRegs[45] = sFilter[9] | sFilter[10] << 8;
    gViRegs[44] = sFilter[11] | sFilter[12] << 8;
    gViRegs[47] = sFilter[13] | sFilter[14] << 8;
    gViRegs[46] = sFilter[15] | sFilter[16] << 8;
    gViRegs[49] = sFilter[17] | sFilter[18] << 8;
    gViRegs[48] = sFilter[19] | sFilter[20] << 8;
    gViRegs[51] = sFilter[21] | sFilter[22] << 8;
    gViRegs[50] = sFilter[23] | sFilter[24] << 8;
    gViRegs[56] = 640;

    ReadMove();
    config = gViRegs[1];
    television = gTelevision;
    sPicture.mScan = config >> 2 & 1;
    sPicture.mTv = (config & 0x300) >> 8;
    if (television == kViPal && sPicture.mTv == kViNtsc) sPicture.mTv = kViEurgb60;
    tv = sPicture.mTv == kViDebug ? kViNtsc : sPicture.mTv;
    sPicture.mTiming = ViTimingOf(MODE(tv, sPicture.mScan));
    sNext[1] = config;
    sCurrentTiming = sPicture.mTiming;
    sCurrentTv = sPicture.mTv;
    sPicture.mWidth = 640;
    sPicture.mHeight = sCurrentTiming->mLines * 2;
    sPicture.mLeft = (720 - sPicture.mWidth) / 2;
    sPicture.mTop = 0;
    Fit(sCurrentTiming->mLines);
    sPicture.mBufferWidth = 640;
    sPicture.mBufferHeight = sCurrentTiming->mLines * 2;
    sPicture.mFromX = 0;
    sPicture.mFromY = 0;
    sPicture.mLineWidth = 640;
    sPicture.mLines = sCurrentTiming->mLines * 2;
    sPicture.mFields = 0;
    sPicture.mWordsPerLine = 40;
    sPicture.mWordsToNext = 40;
    sPicture.mWordsToRead = 40;
    sPicture.mFirstPixel = 0;
    sPicture.mBlack = 1;
    sPicture.mIs3D = 0;

    OSInitThreadQueue(&sQueue);
    gViRegs[24] = gViRegs[24] & 0x7FFF;
    gViRegs[26] = gViRegs[26] & 0x7FFF;
    sBefore = NULL;
    sAfter = NULL;
    OSSetInterruptHandler(0x18, ViInterrupt);
    OSUnmaskInterrupts(0x80);
}

void VIWaitForRetrace(void) {
    s32 enabled;
    u32 now;
    enabled = OSDisableInterrupts();
    now = sRetraces;
    do {
        OSSleepThread(&sQueue);
    } while (now == sRetraces);
    OSRestoreInterrupts(enabled);
}

/* Where the two fields of a buffer begin. */
static inline void FieldsOf(u32 buffer, u16 fromX, u16 fromY, u8 wordsPerLine, s32 fields, u16 top, u32* topField, u32* bottomField) {
    u32 across;
    u32 size;
    u32 other;
    across = (u32)fromX / 16;
    size = wordsPerLine << 5;
    *topField = buffer + across * 32 + size * fromY;
    *bottomField = fields == 0 ? *topField : *topField + size;
    if (top % 2 == 1) {
        other = *topField;
        *topField = *bottomField;
        *bottomField = other;
    }
    *topField &= 0x3FFFFFFF;
    *bottomField &= 0x3FFFFFFF;
}

static void ViSetBuffers(ViPicture* picture, u32* topField, u32* bottomField, u32* rightTopField, u32* rightBottomField) {
    u32 isFar;
    FieldsOf(picture->mBuffer, picture->mFromX, picture->mFitFrom, picture->mWordsPerLine, picture->mFields, picture->mFitTop,
             topField, bottomField);
    if (picture->mIs3D) {
        FieldsOf(picture->mRightBuffer, picture->mFromX, picture->mFitFrom, picture->mWordsPerLine, picture->mFields,
                 picture->mFitTop, rightTopField, rightBottomField);
    }
    if (*topField < 0x1000000 && *bottomField < 0x1000000 && *rightTopField < 0x1000000 && *rightBottomField < 0x1000000)
        isFar = 0;
    else
        isFar = 1;
    if (isFar) {
        *topField >>= 5;
        *bottomField >>= 5;
        *rightTopField >>= 5;
        *rightBottomField >>= 5;
    }
    SET_NEXT(15, *topField & 0xFFFF);
    SET_NEXT(14, *topField >> 16 | picture->mFirstPixel << 8 | isFar << 12);
    SET_NEXT(19, *bottomField & 0xFFFF);
    SET_NEXT(18, *bottomField >> 16);
    if (picture->mIs3D) {
        SET_NEXT(17, *rightTopField & 0xFFFF);
        SET_NEXT(16, *rightTopField >> 16);
        SET_NEXT(21, *rightBottomField & 0xFFFF);
        SET_NEXT(20, *rightBottomField >> 16);
    }
}

static void ViSetLines(u16 top, u16 height, u8 sync, u16 lines, u16 beforeOdd, u16 beforeEven, u16 afterOdd, u16 afterEven, s32 black) {
    u16 firstBefore;
    u16 secondBefore;
    u16 firstAfter;
    u16 shown;
    u16 secondAfter;
    u16 perField;
    u16 perLine;
    if (sNext[54] & 1) {
        perField = 1;
        perLine = 2;
    } else {
        perField = 2;
        perLine = 1;
    }
    if (top % 2 == 0) {
        firstBefore = beforeOdd + perLine * top;
        firstAfter = afterOdd + perLine * (perField * lines - height - top);
        secondBefore = beforeEven + perLine * top;
        secondAfter = afterEven + perLine * (perField * lines - height - top);
    } else {
        firstBefore = beforeEven + perLine * top;
        firstAfter = afterEven + perLine * (perField * lines - height - top);
        secondBefore = beforeOdd + perLine * top;
        secondAfter = afterOdd + perLine * (perField * lines - height - top);
    }
    shown = height / perField;
    if (black) {
        firstBefore += shown * 2 - 2;
        firstAfter += 2;
        secondBefore += shown * 2 - 2;
        secondAfter += 2;
        shown = 0;
    }
    SET_NEXT(0, sync | shown << 4);
    SET_NEXT(7, firstBefore);
    SET_NEXT(6, firstAfter);
    SET_NEXT(9, secondBefore);
    SET_NEXT(8, secondAfter);
}

static inline void SetInterrupt(const ViTiming* timing) {
    u16 line;
    u16 across;
    u16 odd;
    line = timing->mHalfLines / 2;
    odd = timing->mHalfLines % 2;
    across = odd ? timing->mHalfLine : (u16)0;
    line++;
    across++;
    SET_NEXT(25, across);
    SET_NEXT(24, line | 0x1000);
}

static inline void SetWidth(u16 from, u16 to, s32 is3D) {
    u32 scale;
    from = is3D ? from * 2 : from;
    if (from < to) {
        scale = (256 * (u32)from + to - 1) / to;
        SET_NEXT(37, scale | 0x1000);
        SET_NEXT(56, from);
    } else {
        SET_NEXT(37, 0x100);
    }
}

static inline void SetAcross(const ViTiming* timing, u16 left, u16 width) {
    u32 end;
    u32 start;
    SET_NEXT(3, timing->mHalfLine);
    SET_NEXT(2, timing->mColorEnd | timing->mColorStart << 8);
    end = timing->mBlankEnd - 40 + left;
    start = timing->mBlankStart + 40 + left - (720 - width);
    SET_NEXT(5, timing->mSyncWidth | (end & 0x1FF) << 7);
    SET_NEXT(4, end >> 9 | start << 1);
}

static inline void SetBursts(const ViTiming* timing) {
    SET_NEXT(11, timing->mBurstStart[0] | timing->mBurstEnd[0] << 5);
    SET_NEXT(10, timing->mBurstStart[2] | timing->mBurstEnd[2] << 5);
    SET_NEXT(13, timing->mBurstStart[1] | timing->mBurstEnd[1] << 5);
    SET_NEXT(12, timing->mBurstStart[3] | timing->mBurstEnd[3] << 5);
}

static inline void SetReading(u16 bufferWidth, s32 fields, u16 fromX, u16 width, u8* wordsPerLine, u8* toNext, u8* toRead, u8* first) {
    *wordsPerLine = (bufferWidth + 15) / 16;
    *toNext = fields == 0 ? *wordsPerLine : (u8)(*wordsPerLine * 2);
    *first = fromX % 16;
    *toRead = (*first + width + 15) / 16;
    SET_NEXT(36, *toNext | *toRead << 8);
}

void VIConfigure(const GXRenderModeObj* mode) {
    u32 reg;
    u32 value;
    u32 kind;
    u32 scan;
    s32 television;
    u32 tv;
    s32 enabled;
    const ViTiming* timing;
    enabled = OSDisableInterrupts();
    kind = mode->mTvMode;
    scan = kind & 3;
    if (sPicture.mScan != scan) {
        sModeChanges = 1;
        sPicture.mScan = scan;
    }
    tv = mode->mTvMode >> 2;
    television = gTelevision;
    if (tv == kViDebugPal && !sWarned) {
        sWarned = 1;
        OSReport("***************************************\n");
        OSReport(" ! ! ! C A U T I O N ! ! !             \n");
        OSReport("This TV format \"DEBUG_PAL\" is only for \n");
        OSReport("temporary solution until PAL DAC board \n");
        OSReport("is available. Please do NOT use this   \n");
        OSReport("mode in real games!!!                  \n");
        OSReport("***************************************\n");
    }
    switch (television) {
    case kViNtsc:
    case kViMpal:
    case 6:
        if (tv == kViNtsc || tv == kViMpal || tv == 6) break;
        goto forbidden;
    case kViPal:
    case kViEurgb60:
        if (tv == kViPal || tv == kViEurgb60) break;
    default:
    forbidden:
        OSPanic("vi.c", 1908, "VIConfigure(): Tried to change mode from (%d) to (%d), which is forbidden\n", television, tv);
    }
    if (tv == kViNtsc || tv == kViMpal) sPicture.mTv = television;
    else sPicture.mTv = tv;

    sPicture.mLeft = mode->mLeft;
    sPicture.mTop = sPicture.mScan == kViOneField ? (u16)(mode->mTop * 2) : mode->mTop;
    sPicture.mWidth = mode->mShownWidth;
    sPicture.mBufferWidth = mode->mWidth;
    sPicture.mBufferHeight = mode->mCopiedHeight;
    sPicture.mFields = mode->mFields;
    sPicture.mLineWidth = sPicture.mBufferWidth;
    sPicture.mLines = sPicture.mBufferHeight;
    sPicture.mFromX = 0;
    sPicture.mFromY = 0;
    sPicture.mHeight = sPicture.mScan == kViProgressive ? sPicture.mLines
                       : sPicture.mScan == kVi3D        ? sPicture.mLines
                       : sPicture.mFields == 0          ? (u16)(sPicture.mLines * 2)
                                                        : sPicture.mLines;
    sPicture.mIs3D = sPicture.mScan == kVi3D ? 1 : 0;
    timing = ViTimingOf(MODE(sPicture.mTv, sPicture.mScan));
    sPicture.mTiming = timing;
    Fit(timing->mLines);
    if (sEncoder == 0) sPicture.mTv = kViDebug;
    SetInterrupt(timing);
    reg = sNext[1];
    if (sPicture.mScan == kViProgressive || sPicture.mScan == kVi3D) reg = (reg & ~4) | 4;
    else reg = (reg & ~4) | (sPicture.mScan & 1) << 2;
    reg = (reg & ~8) | sPicture.mIs3D << 3;
    if (sPicture.mTv == kViDebugPal || sPicture.mTv == kViEurgb60 || sPicture.mTv == 6) value = reg & ~0x300;
    else value = (reg & ~0x300) | sPicture.mTv << 8;
    SET_NEXT(1, value);
    reg = sNext[54];
    if ((int)mode->mTvMode == 2 || (int)mode->mTvMode == 3 || (int)mode->mTvMode == 26) value = (reg & ~1) | 1;
    else value = reg & ~1;
    SET_NEXT(54, value);
    SetWidth(sPicture.mLineWidth, sPicture.mWidth, sPicture.mIs3D);
    SetAcross(timing, sPicture.mFitLeft, sPicture.mWidth);
    SetBursts(timing);
    SetReading(sPicture.mBufferWidth, sPicture.mFields, sPicture.mFromX, sPicture.mLineWidth, &sPicture.mWordsPerLine,
               &sPicture.mWordsToNext, &sPicture.mWordsToRead, &sPicture.mFirstPixel);
    if (sHasBuffer) {
        ViSetBuffers(&sPicture, &sPicture.mTopField, &sPicture.mBottomField, &sPicture.mRightTopField, &sPicture.mRightBottomField);
    }
    ViSetLines(sPicture.mFitTop, sPicture.mFitHeight, timing->mSync, timing->mLines, timing->mBeforeOdd, timing->mBeforeEven,
               timing->mAfterOdd, timing->mAfterEven, sPicture.mBlack);
    OSRestoreInterrupts(enabled);
}

void VIConfigurePan(u16 fromX, u16 fromY, u16 width, u16 height) {
    s32 enabled;
    const ViTiming* timing;
    enabled = OSDisableInterrupts();
    sPicture.mFromX = fromX;
    sPicture.mFromY = fromY;
    sPicture.mLineWidth = width;
    sPicture.mLines = height;
    sPicture.mHeight = sPicture.mScan == kViProgressive ? sPicture.mLines
                       : sPicture.mScan == kVi3D        ? sPicture.mLines
                       : sPicture.mFields == 0          ? (u16)(sPicture.mLines * 2)
                                                        : sPicture.mLines;
    timing = sPicture.mTiming;
    Fit(timing->mLines);
    SetWidth(sPicture.mLineWidth, sPicture.mWidth, sPicture.mIs3D);
    SetReading(sPicture.mBufferWidth, sPicture.mFields, sPicture.mFromX, sPicture.mLineWidth, &sPicture.mWordsPerLine,
               &sPicture.mWordsToNext, &sPicture.mWordsToRead, &sPicture.mFirstPixel);
    if (sHasBuffer) {
        ViSetBuffers(&sPicture, &sPicture.mTopField, &sPicture.mBottomField, &sPicture.mRightTopField, &sPicture.mRightBottomField);
    }
    ViSetLines(sPicture.mFitTop, sPicture.mHeight, timing->mSync, timing->mLines, timing->mBeforeOdd, timing->mBeforeEven,
               timing->mAfterOdd, timing->mAfterEven, sPicture.mBlack);
    OSRestoreInterrupts(enabled);
}

void VIFlush(void) {
    s32 enabled;
    s32 reg;
    enabled = OSDisableInterrupts();
    sFlushedModeChanges |= sModeChanges;
    sModeChanges = 0;
    sFlushedChanged |= sChanged;
    while (sChanged != 0) {
        reg = FirstOf(sChanged);
        sFlushed[reg] = sNext[reg];
        sChanged &= ~BIT_OF(reg);
    }
    sIsFlushed = 1;
    sNextBuffer = sPicture.mBuffer;
    OSRestoreInterrupts(enabled);
}

void VISetNextFrameBuffer(void* pixels) {
    s32 enabled;
    enabled = OSDisableInterrupts();
    sPicture.mBuffer = (u32)pixels;
    sHasBuffer = 1;
    ViSetBuffers(&sPicture, &sPicture.mTopField, &sPicture.mBottomField, &sPicture.mRightTopField, &sPicture.mRightBottomField);
    OSRestoreInterrupts(enabled);
}

void VISetBlack(s32 black) {
    s32 enabled;
    const ViTiming* timing;
    enabled = OSDisableInterrupts();
    sPicture.mBlack = black;
    timing = sPicture.mTiming;
    ViSetLines(sPicture.mFitTop, sPicture.mHeight, timing->mSync, timing->mLines, timing->mBeforeOdd, timing->mBeforeEven,
               timing->mAfterOdd, timing->mAfterEven, sPicture.mBlack);
    OSRestoreInterrupts(enabled);
}

u32 VIGetRetraceCount(void) { return sRetraces; }

/* Where the beam is: the line, and how far it is along that. */
static inline void ReadBeam(u32* across, u32* line) {
    u32 before;
    u32 now;
    u32 along;
    now = gViRegs[22] & 0x7FF;
    do {
        before = now;
        along = gViRegs[23] & 0x7FF;
        now = gViRegs[22] & 0x7FF;
    } while (before != now);
    *across = along;
    *line = now;
}

static inline u32 ReadPlace(void) {
    u32 across;
    u32 line;
    ReadBeam(&across, &line);
    return (line - 1) * 2 + (across - 1) / sCurrentTiming->mHalfLine;
}

static u32 ViIsFirstHalf(void) { return ReadPlace() < sCurrentTiming->mHalfLines ? 1 : 0; }

u32 VIGetCurrentLine(void) {
    u32 place;
    const ViTiming* timing;
    s32 enabled;
    timing = sCurrentTiming;
    enabled = OSDisableInterrupts();
    place = ReadPlace();
    OSRestoreInterrupts(enabled);
    if (place >= timing->mHalfLines) place -= timing->mHalfLines;
    return place >> 1;
}

u32 VIGetTvFormat(void) {
    u32 format;
    s32 enabled;
    enabled = OSDisableInterrupts();
    switch (sCurrentTv) {
    case kViNtsc:
    case kViDebug:
    case 6:
        format = kViNtsc;
        break;
    case kViPal:
    case kViDebugPal:
        format = kViPal;
        break;
    case kViMpal:
    case kViEurgb60:
        format = sCurrentTv;
        break;
    }
    OSRestoreInterrupts(enabled);
    return format;
}

u32 VIGetDTVStatus(void) {
    s32 enabled;
    u32 status;
    enabled = OSDisableInterrupts();
    status = gViRegs[55] & 3;
    OSRestoreInterrupts(enabled);
    return status & 1;
}

/* What is shown while the beam is there; y is -1 above and below the picture. */
static void ViPixelOf(u32 across, u32 line, s16* x, s16* y) {
    const ViTiming* timing = sCurrentTiming;
    u32 place = (line - 1) * 2 + (across - 1) / timing->mHalfLine;
    if (sPicture.mScan == kViInterlaced) {
        if (place < timing->mHalfLines) {
            if (place < timing->mSync * 3 + timing->mBeforeOdd) *y = -1;
            else if (place >= timing->mHalfLines - timing->mAfterOdd) *y = -1;
            else *y = (place - timing->mSync * 3 - timing->mBeforeOdd) & ~1;
        } else {
            place -= timing->mHalfLines;
            if (place < timing->mSync * 3 + timing->mBeforeEven) *y = -1;
            else if (place >= timing->mHalfLines - timing->mAfterEven) *y = -1;
            else *y = ((place - timing->mSync * 3 - timing->mBeforeEven) & ~1) + 1;
        }
    } else if (sPicture.mScan == kViOneField) {
        if (place >= timing->mHalfLines) place -= timing->mHalfLines;
        if (place < timing->mSync * 3 + timing->mBeforeOdd) *y = -1;
        else if (place >= timing->mHalfLines - timing->mAfterOdd) *y = -1;
        else *y = (place - timing->mSync * 3 - timing->mBeforeOdd) & ~1;
    } else if (sPicture.mScan == kViProgressive) {
        if (place < timing->mHalfLines) {
            if (place < timing->mSync * 3 + timing->mBeforeOdd) *y = -1;
            else if (place >= timing->mHalfLines - timing->mAfterOdd) *y = -1;
            else *y = place - timing->mSync * 3 - timing->mBeforeOdd;
        } else {
            place -= timing->mHalfLines;
            if (place < timing->mSync * 3 + timing->mBeforeEven) *y = -1;
            else if (place >= timing->mHalfLines - timing->mAfterEven) *y = -1;
            else *y = (place - timing->mSync * 3 - timing->mBeforeEven) & ~1;
        }
    }
    *x = across - 1;
}

static void ViPosition(s16* x, s16* y) {
    u32 across;
    u32 line;
    ReadBeam(&across, &line);
    ViPixelOf(across, line, x, y);
}
