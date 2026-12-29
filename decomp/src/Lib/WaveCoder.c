#include "Engine/Memory.h"
#include "Lib/RangeCoder.h"
#include "Lib/WaveCoder.h"
#include "Runtime/Stdio.h"
#include "Runtime/String.h"

/* Writes and reads the coefficients of a photo (WaveCoder.h). The smallest band comes first, each point as the difference to what its
 * neighbors let expect. The others follow bit by bit, from the highest one down: for two by two points at a time one number says which of
 * them have that bit. How likely it is depends on the points around and on the same place in the next smaller band. When the file is full,
 * both sides stop. */

#ifdef __MWERKS__
#define ABS(x) __abs(x)
#else
#define ABS(x) __builtin_abs(x)
#endif
#define MAX(a, b) ((a) > (b) ? (a) : (b))
#define MIN(a, b) ((a) < (b) ? (a) : (b))

enum {
    kModels = 10,                   /* 0 to 4 of the four points were seen, + 5 if the point in the smaller band was */
    kSymbols = 16,
    kMostBit = 0x8000000,
    kMostParts = 20,
    kMarkPart = 0xBABE,             /* a part begins or the models do */
    kMarkEnd = 0xDEAD
};

/* How often each symbol came. Rare ones get an escape until they have been seen, but the models here know all from the start. */
typedef struct SymbolModel {
    RangeCoder* mCoder;             /* 0x00 */
    s32 mEscape;                    /* 0x04  the range for a new symbol */
    s32 mTotal;                     /* 0x08 */
    s32 mSymbols;                   /* 0x0C */
    s32 mMostEscape;                /* 0x10 */
    s32 mMostTotal;                 /* 0x14  then all are halved */
    s32 mStep;                      /* 0x18 */
    s32 mUnseen;                    /* 0x1C */
    u32 mKnowsAll;                  /* 0x20 */
    u16* mCounts;                   /* 0x24 */
} SymbolModel;
CHECK_SIZEOF(SymbolModel, 0x28);

typedef struct Models {
    SymbolModel** mModels;          /* 0x0 */
} Models;
CHECK_SIZEOF(Models, 0x4);

typedef struct PlaneCoder {
    u8 x0_[4];
    void (*mBegin)(struct PlaneCoder* self);    /* 0x04 */
    void (*mEnd)(struct PlaneCoder* self);      /* 0x08 */
    void (*mPut)(struct PlaneCoder* self, s16* points, s32 width, s32 height, s32 pitch, s16* smaller, s32 bit);    /* 0x0C  only writing */
    u8 x10_[8];
    void* mModels;                  /* 0x18  Models* */
    RangeCoder* mCoder;             /* 0x1C */
    WaveFile* mFile;                /* 0x20 */
} PlaneCoder;
CHECK_SIZEOF(PlaneCoder, 0x24);

static WaveBand* NewLeafBand(void);
static void PlaneCoderBegin(PlaneCoder* self);
static void PlaneCoderEnd(PlaneCoder* self);
static void PutPass(PlaneCoder* self, s16* points, s32 width, s32 height, s32 pitch, s16* smaller, s32 bit);
static void ModelsReset(PlaneCoder* self);
static void GetPass(PlaneCoder* self, s16* points, s32 width, s32 height, s32 pitch, s16* smaller, s32 bit);
static s32 BandBits(WaveBand* band);
static void PutPlanes(PlaneCoder* self, WavePicture* picture, s32* levels);
static u32 ModelPut(SymbolModel* self, s32 symbol);

static WaveBand* NewBranchBand(void) {
    WaveBand* band = AllocClear(sizeof(WaveBand));

    if (band == NULL) {
        WaveFail("WaveletAlloc subband failed");
    }
    band->mIsLeaf = 0;
    band->mDown = NewLeafBand();
    band->mDown->mParent = band;
    band->mAcross = NewLeafBand();
    band->mAcross->mParent = band;
    band->mBoth = NewLeafBand();
    band->mBoth->mParent = band;
    return band;
}

static WaveBand* NewTopBand(void) {
    WaveBand* band = AllocClear(sizeof(WaveBand));

    if (band == NULL) {
        WaveFail("WaveletAlloc subband failed");
    }
    band->mIsLeaf = 0;
    return band;
}

static WaveBand* NewLeafBand(void) {
    WaveBand* band = AllocClear(sizeof(WaveBand));

    if (band == NULL) {
        WaveFail("WaveletAlloc subband failed");
    }
    band->mIsLeaf = 1;
    return band;
}

static void BandFree(WaveBand* band) {
    if (band != NULL) {
        if (band->mIsLeaf == 0) {
            BandFree(band->mSmall);
            BandFree(band->mDown);
            BandFree(band->mAcross);
            BandFree(band->mBoth);
        }
        GV_FreeMemory(band);
    }
}

static WaveBand* NewBands(s16* points, s32 width, s32 height, s32 pitch, s32 levels, WaveBand* parent) {
    s32 gap, w, h;
    WaveBand* down;
    WaveBand* small;
    WaveBand* across;
    WaveBand* both;
    WaveBand* band = NewBranchBand();

    band->mParent = parent;
    band->mWidth = width;
    band->mHeight = height;
    band->mGap = pitch - width;
    w = width >> 1;
    h = height >> 1;
    gap = pitch - w;
    across = band->mAcross;
    down = band->mDown;
    both = band->mBoth;
    across->mWidth = w;
    across->mHeight = h;
    across->mGap = gap;
    across->mPoints = points + (width >> 1);
    down->mWidth = w;
    down->mHeight = h;
    down->mGap = gap;
    down->mPoints = points + h * pitch;
    down->x20_ = 1;
    both->mWidth = w;
    both->mHeight = h;
    both->mGap = gap;
    both->mPoints = down->mPoints + (width >> 1);
    if (levels != 0) {
        band->mSmall = NewBands(points, w, h, pitch, levels - 1, band);
    } else {
        band->mSmall = small = NewLeafBand();
        small->mParent = band;
        small->mWidth = w;
        small->mHeight = h;
        small->mGap = gap;
        small->mPoints = points;
    }
    band->mSmall->mKind = 0;
    band->mDown->mKind = 1;
    band->mAcross->mKind = 2;
    band->mBoth->mKind = 3;
    return band;
}

/* 16 * log2(i) */
static u8 sLog2[256] = {
    0, 0, 16, 25, 32, 37, 41, 45, 48, 51, 53, 55, 57, 59, 61, 63,
    64, 65, 67, 68, 69, 70, 71, 72, 73, 74, 75, 76, 77, 78, 79, 79,
    80, 81, 81, 82, 83, 83, 84, 85, 85, 86, 86, 87, 87, 88, 88, 89,
    89, 90, 90, 91, 91, 92, 92, 93, 93, 93, 94, 94, 95, 95, 95, 96,
    96, 96, 97, 97, 97, 98, 98, 98, 99, 99, 99, 100, 100, 100, 101, 101,
    101, 101, 102, 102, 102, 103, 103, 103, 103, 104, 104, 104, 104, 105, 105, 105,
    105, 106, 106, 106, 106, 107, 107, 107, 107, 107, 108, 108, 108, 108, 109, 109,
    109, 109, 109, 110, 110, 110, 110, 110, 111, 111, 111, 111, 111, 111, 112, 112,
    112, 112, 112, 113, 113, 113, 113, 113, 113, 114, 114, 114, 114, 114, 114, 115,
    115, 115, 115, 115, 115, 116, 116, 116, 116, 116, 116, 116, 117, 117, 117, 117,
    117, 117, 117, 118, 118, 118, 118, 118, 118, 118, 119, 119, 119, 119, 119, 119,
    119, 119, 120, 120, 120, 120, 120, 120, 120, 121, 121, 121, 121, 121, 121, 121,
    121, 121, 122, 122, 122, 122, 122, 122, 122, 122, 123, 123, 123, 123, 123, 123,
    123, 123, 123, 124, 124, 124, 124, 124, 124, 124, 124, 124, 125, 125, 125, 125,
    125, 125, 125, 125, 125, 125, 126, 126, 126, 126, 126, 126, 126, 126, 126, 126,
    127, 127, 127, 127, 127, 127, 127, 127, 127, 127, 127, 128, 128, 128, 128, 128
};

static s32 Log2Of(u32 number) {
    s32 bits;

    if (number < 0x100) {
        return sLog2[number];
    }
    for (bits = 9; number > 1u << bits; bits++) {
    }
    bits -= 8;
    return (bits << 4) + sLog2[number >> bits];
}

void WaveFail(char* why) {
    fn_8000D214("%s\n", why);
    exit(0);
}

/* Any number: each full step goes on with a longer one. */
static void PutRun(u32 number, RangeCoder* coder, u32 first, u32 longer) {
    u32 step = first;

    while (number >= step) {
        CoderPut(coder, step, step + 1, step + 1);
        number -= step;
        step += longer;
        if (step > coder->mMostStep) {
            step = coder->mMostStep;
        }
    }
    CoderPut(coder, number, number + 1, step + 1);
}

static s32 GetRun(RangeCoder* coder, u32 first, u32 longer) {
    u32 step = first;
    s32 number = 0;
    u32 part;

    for (;;) {
        part = CoderLook(coder, step + 1);
        CoderTake(coder, part, part + 1, step + 1);
        number += part;
        if (part != step) {
            break;
        }
        step += longer;
    }
    return number;
}

static void PlaneCoderFree(PlaneCoder* self) {
    if (self != NULL) {
        if (self->mCoder != NULL) {
            RangeCoderFree(self->mCoder);
        }
        GV_FreeMemory(self);
    }
}

static PlaneCoder* NewReader(WaveFile* file) {
    PlaneCoder* self = AllocClear(sizeof(PlaneCoder));

    if (self == NULL) {
        return NULL;
    }
    self->mBegin = PlaneCoderBegin;
    self->mEnd = PlaneCoderEnd;
    self->mFile = file;
    file->mLimit = MIN(file->mSize, file->mLimit);
    if ((self->mCoder = NewRangeCoder()) == NULL) {
        PlaneCoderFree(self);
        return NULL;
    }
    CoderBeginRead(self->mCoder, self->mFile->mData);
    return self;
}

static PlaneCoder* NewWriter(WaveFile* file, s32 limit) {
    PlaneCoder* self = AllocClear(sizeof(PlaneCoder));

    if (self == NULL) {
        return NULL;
    }
    self->mBegin = PlaneCoderBegin;
    self->mEnd = PlaneCoderEnd;
    self->mPut = PutPass;
    self->mFile = file;
    file->mLimit = limit;
    if ((self->mCoder = NewRangeCoder()) == NULL) {
        PlaneCoderFree(self);
        return NULL;
    }
    CoderBeginWrite(self->mCoder, self->mFile->mData);
    return self;
}

static void ModelLearn(SymbolModel* self, s32 symbol) {
    s32 i;

    if (self->mCounts[symbol] == 0) {
        if (self->mEscape < self->mMostEscape) {
            self->mEscape++;
        }
        if (--self->mUnseen == 0) {
            self->mEscape = 0;
        }
    } else if (self->mCounts[symbol] == 1) {
        if (self->mEscape > 1) {
            self->mEscape--;
        }
    }
    self->mCounts[symbol] += self->mStep;
    self->mTotal += self->mStep;
    while (self->mTotal > self->mMostTotal) {
        self->mUnseen = 0;
        self->mEscape = 1;
        self->mTotal = 0;
        for (i = 0; i < self->mSymbols; i++) {
            self->mCounts[i] >>= 1;
            if (self->mCounts[i] == 0) {
                if (self->mKnowsAll) {
                    self->mCounts[i] = 1;
                } else {
                    self->mUnseen++;
                }
            } else if (self->mCounts[i] == 1) {
                self->mEscape++;
            }
            self->mTotal += self->mCounts[i];
            if (self->mUnseen == 0) {
                self->mEscape = 0;
            }
            if (self->mEscape > self->mMostEscape) {
                self->mEscape = self->mMostEscape;
            }
        }
    }
}

static void ModelFree(SymbolModel* self) {
    GV_FreeMemory(self->mCounts);
    GV_FreeMemory(self);
}

/* The same in ModelReset and NewModel. */
#define MODEL_SET(self, symbols, mostEscape, mostTotal, step, knowsAll)    \
    self->mTotal = 0;                                                      \
    self->mEscape = 1;                                                     \
    self->mSymbols = symbols;                                              \
    self->mUnseen = symbols;                                               \
    self->mStep = MAX(step, 1);                                            \
    self->mMostTotal = MAX(mostTotal, symbols + 3);                        \
    self->mMostEscape = MIN(MAX(mostEscape, 3), (symbols >> 2) + 2);       \
    self->mKnowsAll = knowsAll;                                            \
    if (knowsAll) {                                                        \
        for (i = 0; i < symbols; i++) {                                    \
            self->mCounts[i] = 1;                                          \
        }                                                                  \
        self->mEscape = 0;                                                 \
        self->mUnseen = 0;                                                 \
        self->mTotal = symbols;                                            \
    }

static void ModelReset(SymbolModel* self, s32 symbols, s32 mostEscape, s32 mostTotal, s32 step, u32 knowsAll) {
    s32 i;

    MODEL_SET(self, symbols, mostEscape, mostTotal, step, knowsAll)
}

static SymbolModel* NewModel(RangeCoder* coder, s32 symbols, s32 mostEscape, s32 mostTotal, s32 step, u32 knowsAll) {
    s32 i;
    SymbolModel* self = AllocClear(sizeof(SymbolModel));

    if (self == NULL) {
        return NULL;
    }
    if ((self->mCounts = AllocClear(symbols * sizeof(u16))) == NULL) {
        GV_FreeMemory(self);
        return NULL;
    }
    self->mCoder = coder;
    MODEL_SET(self, symbols, mostEscape, mostTotal, step, knowsAll)
    return self;
}

/* The next symbol, -1: a new one follows. */
static s32 ModelGet(SymbolModel* self) {
    s32 symbol, from;
    s32 at = CoderLook(self->mCoder, self->mTotal + self->mEscape);

    if (at >= self->mTotal) {
        CoderTake(self->mCoder, self->mTotal, self->mTotal + self->mEscape, self->mTotal + self->mEscape);
        return -1;
    }
    symbol = 0;
    from = 0;
    while (at >= self->mCounts[symbol]) {
        from += self->mCounts[symbol];
        at -= self->mCounts[symbol];
        symbol++;
    }
    CoderTake(self->mCoder, from, from + self->mCounts[symbol], self->mTotal + self->mEscape);
    ModelLearn(self, symbol);
    return symbol;
}

static void PutMark(PlaneCoder* self, u16 mark) {
    s32 bit;

    for (bit = 0x8000; bit > 0; bit >>= 1) {
        CoderPutBit(self->mCoder, mark & bit);
    }
}

static u16 GetMark(PlaneCoder* self) {
    u16 mark = 0;
    s32 bit;

    for (bit = 0x8000; bit > 0; bit >>= 1) {
        if (CoderGetBit(self->mCoder)) {
            mark |= bit;
        }
    }
    return mark;
}

/* Takes this bit off again, for a pass that was cut off. */
static void TakeBitOff(s16* points, s32 width, s32 height, s32 pitch, s16* smaller, s32 bit) {
    s16* b;
    s32 step, x, i, a0, a1;
    s16* a;
    s32 b0, y, b1;

    for (i = bit; i < kMostBit; i += i) {
    }
    step = pitch + pitch;
    for (y = 0; y < height; y += 2) {
        a = points;
        b = points + pitch;
        for (x = 0; x < width; x += 2) {
            a0 = ABS(a[0]);
            b0 = ABS(b[0]);
            a1 = ABS(a[1]);
            b1 = ABS(b[1]);
            if (a0 & bit) {
                if (a[0] < 0) {
                    a[0] += bit;
                } else {
                    a[0] -= bit;
                }
            }
            if (a1 & bit) {
                if (a[1] < 0) {
                    a[1] += bit;
                } else {
                    a[1] -= bit;
                }
            }
            if (b0 & bit) {
                if (b[0] < 0) {
                    b[0] += bit;
                } else {
                    b[0] -= bit;
                }
            }
            if (b1 & bit) {
                if (b[1] < 0) {
                    b[1] += bit;
                } else {
                    b[1] -= bit;
                }
            }
            a += 2;
            b += 2;
        }
        points += step;
    }
}

#define IS_FULL(self) (CoderBytesRead(self->mCoder) >= self->mFile->mLimit)

static void GetPlanes(PlaneCoder* self, WavePicture* picture) {
    s32 bit, plane, level, w, h;
    s16** rows;
    u32 parts = 0;
    u16 mark;

    for (bit = 1 << GetRun(self->mCoder, 16, 8); bit >= 1; bit >>= 1) {
        if (!IS_FULL(self)) {
            GetMark(self);
            ModelsReset(self);
        }
        for (level = picture->mLevels[0]; level > 0; level--) {
            for (plane = 0; plane < picture->mPlanes; plane++) {
                if (level <= picture->mLevels[plane]) {
                    w = picture->mWidth[plane] >> level;
                    h = picture->mHeight[plane] >> level;
                    rows = picture->mRows[plane];
                    if (!IS_FULL(self)) {
                        GetPass(self, rows[0] + w, w, h, picture->mWidth[plane], rows[0] + (w >> 1), bit);
                    }
                    if (!IS_FULL(self)) {
                        GetPass(self, rows[h], w, h, picture->mWidth[plane], rows[h >> 1], bit);
                    }
                    if (!IS_FULL(self)) {
                        GetPass(self, rows[h] + w, w, h, picture->mWidth[plane], rows[h >> 1] + (w >> 1), bit);
                    }
                    if (!IS_FULL(self) && GetMark(self) != kMarkEnd) {
                        TakeBitOff(rows[0] + w, w, h, picture->mWidth[plane], rows[0] + (w >> 1), bit);
                        TakeBitOff(rows[h], w, h, picture->mWidth[plane], rows[h >> 1], bit);
                        TakeBitOff(rows[h] + w, w, h, picture->mWidth[plane], rows[h >> 1] + (w >> 1), bit);
                    }
                }
            }
            if (!IS_FULL(self)) {
                GetMark(self);
                if (parts < kMostParts && picture->mPartSizes[parts] != 0) {
                    CoderSkip(self->mCoder, picture->mPartSizes[parts]);
                    mark = GetMark(self);
                    parts++;
                    if (mark != kMarkPart) {
                        return;
                    }
                    ModelsReset(self);
                }
            }
        }
    }
}

static void WriterFinish(PlaneCoder* self) {
    self->mFile->mSize = CoderFinish(self->mCoder);
}

static void GetCorner(PlaneCoder* self, s16* at, s32 width, s32 height, s32 gap);

void WaveRead(WavePicture* picture, WaveFile* file) {
    PlaneCoder* self = NewReader(file);
    s32 plane, w;

    if (self == NULL) {
        WaveFail("decoder_create main failed!");
    }
    self->mBegin(self);
    for (plane = 0; plane < picture->mPlanes; plane++) {
        w = picture->mWidth[plane] >> file->mLevels[plane];
        GetCorner(self, picture->mRows[plane][0], w, picture->mHeight[plane] >> file->mLevels[plane], picture->mWidth[plane] - w);
    }
    GetPlanes(self, picture);
    self->mEnd(self);
    PlaneCoderFree(self);
}

static void PictureToPixels(WavePicture* picture, u8* pixels);

void WaveFileToPixels(WaveFile* file, u8* pixels) {
    PictureToPixels(file->mPicture, pixels);
}

static void PictureToPixels(WavePicture* picture, u8* pixels) {
    WaveTable* table = NewWaveTableFor(picture);

    if (table == NULL) {
        WaveFail("newImageFloat failed");
    }
    WaveBandsToFloats(picture, table);
    WaveTransform(picture, table, 1, pixels);
    WaveTableFree(table);
}

/* What the points to the left and above let expect, and how far off that may be. */
#define EXPECT(at, x, y, width, above, expected, spread)                   \
    if (y == 0) {                                                          \
        if (x == 0) {                                                      \
            expected = 0;                                                  \
            spread = 99;                                                   \
        } else if (x == 1) {                                               \
            expected = at[-1];                                             \
            spread = 99;                                                   \
        } else {                                                           \
            expected = (at[-1] + at[-2]) >> 1;                             \
            spread = ABS(at[-1] - at[-2]);                                 \
        }                                                                  \
    } else if (x == 0) {                                                   \
        expected = (above[0] + above[1]) >> 1;                             \
        spread = ABS(above[0] - above[1]);                                 \
    } else if (x == width - 1) {                                           \
        expected = (at[-1] + above[0]) >> 1;                               \
        spread = ABS(at[-1] - above[0]);                                   \
    } else {                                                               \
        /* a mistake of the game's, it seems: the first difference is 0 */  \
        expected = (at[-1] + 3 * (at[-1] + above[0]) + above[1]) >> 3;     \
        spread = MAX(ABS(0), ABS(above[0] - above[1]));                    \
    }

static void PutCorner(PlaneCoder* self, s16* points, s32 width, s32 height, s32 gap) {
    s32 x, y;
    RangeCoder* coder = self->mCoder;
    s16* at = points;
    s16* above;
    s32 last = 99;
    s32 expected, spread, away;
    u32 isLess;

    gCoderZeros = 10;
    gCoderBits = 20;
    for (y = 0; y < height; y++) {
        for (x = 0; x < width; x++, at++) {
            above = at - (width + gap);
            EXPECT(at, x, y, width, above, expected, spread)
            away = at[0] - expected;
            if (away < 0) {
                away = -away;
                isLess = 1;
            } else {
                isLess = 0;
            }
            CoderPutLength(away, coder, ((last + (spread + spread)) >> 3) + 2, 2);
            if (away > 0) {
                if (x == 0 || y == 0) {
                    CoderPutBit(coder, isLess);
                } else {
                    CoderPutLikelyBit(coder, isLess, at[-1] < 0, above[0] < 0);
                }
            }
            last = away;
        }
        at += gap;
    }
}

static void GetCorner(PlaneCoder* self, s16* points, s32 width, s32 height, s32 gap) {
    s32 x, y;
    s32 last = 99;
    s16 expected;
    RangeCoder* coder = self->mCoder;
    s16* at = points;
    s16* above;
    s32 spread;
    s16 away;

    gCoderZeros = 10;
    gCoderBits = 20;
    for (y = 0; y < height; y++) {
        for (x = 0; x < width; x++) {
            above = at - (width + gap);
            EXPECT(at, x, y, width, above, expected, spread)
            away = CoderGetLength(coder, (((spread + spread) + last) >> 3) + 2, 2);
            last = away;
            if (away > 0) {
                if (x == 0 || y == 0) {
                    if (CoderGetBit(coder)) {
                        away = -away;
                    }
                } else if (CoderGetLikelyBit(coder, at[-1] < 0, above[0] < 0)) {
                    away = -away;
                }
            }
            *at = away + expected;
            at++;
        }
        at += gap;
    }
}

static void ModelsReset(PlaneCoder* self) {
    Models* models = self->mModels;
    s32 i;

    for (i = 0; i < kModels; i++) {
        ModelReset(models->mModels[i], kSymbols, 0, 15000, 30, 1);
    }
}

static void PlaneCoderBegin(PlaneCoder* self) {
    Models* models = AllocClear(sizeof(Models));
    s32 i;

    self->mModels = models;
    models->mModels = AllocClear(kModels * sizeof(SymbolModel*));
    for (i = 0; i < kModels; i++) {
        models->mModels[i] = NewModel(self->mCoder, kSymbols, 0, 15000, 30, 1);
    }
}

static void PlaneCoderEnd(PlaneCoder* self) {
    Models* models;
    s32 i;

    if (self->mModels != NULL) {
        models = self->mModels;
        if (models->mModels != NULL) {
            for (i = 0; i < kModels; i++) {
                if (models->mModels[i] != NULL) {
                    ModelFree(models->mModels[i]);
                }
            }
            GV_FreeMemory(models->mModels);
        }
        GV_FreeMemory(models);
        self->mModels = NULL;
    }
}

/* This bit of a point that has it: if it is its first one, the sign follows. */
#define GET_POINT(point, size)                           \
    if (size == 0) {                                     \
        point = CoderGetBit(coder) ? (s16)minus : (s16)bit;  \
    } else if (point < 0) {                              \
        point -= bit;                                    \
    } else {                                             \
        point += bit;                                    \
    }

static void GetPass(PlaneCoder* self, s16* points, s32 width, s32 height, s32 pitch, s16* smaller, s32 bit) {
    s32 i, symbol;
    s16* a;
    s16* b;
    s32 minus, x;
    s16* row;
    s16* small;
    s32 a0, a1, b0, b1;
    SymbolModel** models = ((Models*)self->mModels)->mModels;
    RangeCoder* coder = self->mCoder;
    s32 higher;
    s32 bits = 0;                   /* this one and all above it */
    s32 y, before, model;

    for (i = bit; i < kMostBit; i += i) {
        bits += i;
    }
    row = points;
    small = smaller;
    higher = bits - bit;
    minus = -bit;
    for (y = 0; y < height; y += 2) {
        if (CoderBytesRead(self->mCoder) >= self->mFile->mLimit) {
            break;
        }
        a = row;
        b = row + pitch;
        for (x = 0; x < width; x += 2) {
            before = ABS(small[x >> 1]);
            a0 = ABS(a[0]);
            b0 = ABS(b[0]);
            a1 = ABS(a[1]);
            b1 = ABS(b[1]);
            model = ((a0 & higher) ? 1 : 0) + ((a1 & higher) ? 1 : 0) + ((b0 & higher) ? 1 : 0) + ((b1 & higher) ? 1 : 0);
            if (before & bits) {
                model += 5;
            }
            symbol = ModelGet(models[model]);
            if (symbol & 1) {
                GET_POINT(a[0], a0)
            }
            if (symbol & 2) {
                GET_POINT(a[1], a1)
            }
            if (symbol & 4) {
                GET_POINT(b[0], b0)
            }
            if (symbol & 8) {
                GET_POINT(b[1], b1)
            }
            a += 2;
            b += 2;
        }
        small += pitch;
        row += pitch + pitch;
    }
}

/* Transforms and rounds all planes. */
static Quantizer* PictureTransform(WavePicture* picture, s32 r4, f64 step) {
    s32 n, i, k;
    Quantizer* quantizer = NewQuantizer(r4, step);
    f32** rows = AllocClear((picture->mHeight[0] + 1) * sizeof(f32*));
    s32 level, w, h;
    s16** to;

    for (k = 0; k <= picture->mHeight[0]; k++) {
        rows[k] = AllocClear(picture->mWidth[0] * sizeof(f32));
    }
    for (i = 0; i < picture->mPlanes; i++) {
        WaveTransformPlane(picture, rows, i);
        to = picture->mRows[i];
        for (level = picture->mLevels[i]; level > 0; level--) {
            w = picture->mWidth[i] >> level;
            h = picture->mHeight[i] >> level;
            if (level == picture->mLevels[i]) {
                WaveRound(rows, to, w, h, picture->mWidth[i], 0, 1.0f);
            }
            WaveRound(rows, to, w, h, picture->mWidth[i], w, 1.0f);
            WaveRound(rows + h, to + h, w, h, picture->mWidth[i], 0, 1.0f);
            WaveRound(rows + h, to + h, w, h, picture->mWidth[i], w, 1.0f);
        }
    }
    for (n = 0; n <= picture->mHeight[0]; n++) {
        GV_FreeMemory(rows[n]);
    }
    GV_FreeMemory(rows);
    return quantizer;
}

static WaveFile* NewEmptyWaveFile(WavePicture* picture, s32* levels);
static WaveBand* NewBandsFor(WavePicture* picture);
static void BandMeasure(WaveBand* band);

WaveFile* NewWaveFile(WavePicture* picture, s32 r4, f64 step, s32 limit) {
    WaveFile* file = NewEmptyWaveFile(picture, picture->mLevels);

    if (file == NULL) {
        return NULL;
    }
    file->mLimit = limit;
    file->mQuantizer = PictureTransform(picture, r4, step);
    file->mBands = NewBandsFor(picture);
    BandMeasure(file->mBands);
    return file;
}

static WaveFile* NewEmptyWaveFile(WavePicture* picture, s32* levels) {
    WaveFile* file = AllocClear(sizeof(WaveFile));
    s32 i;

    if (file == NULL) {
        return NULL;
    }
    for (i = 0; i < picture->mPlanes; i++) {
        file->mWidth[i] = picture->mWidth[i];
        file->mHeight[i] = picture->mHeight[i];
        file->mLevels[i] = levels[i];
    }
    file->mPlanes = picture->mPlanes;
    file->mSize = 32000;
    if ((file->mData = AllocClear(file->mSize)) == NULL) {
        WaveFileFree(file);
        return NULL;
    }
    memset(file->mData, 0, file->mSize);
    file->mLastRow = -1;
    file->mPicture = picture;
    return file;
}

void WaveFileFree(WaveFile* file) {
    if (file != NULL) {
        BandFree(file->mBands);
        if (file->mQuantizer != NULL) {
            GV_FreeMemory(file->mQuantizer);
            file->mQuantizer = NULL;
        }
        if (file->mData != NULL) {
            GV_FreeMemory(file->mData);
            file->mData = NULL;
        }
        GV_FreeMemory(file);
    }
}

static WaveBand* NewBandsFor(WavePicture* picture) {
    s32 planes = picture->mPlanes;
    WaveBand* band = NewTopBand();

    band->mSmall = NULL;
    band->mDown = NULL;
    band->mAcross = NULL;
    band->mBoth = NULL;
    if (planes >= 1) {
        band->mSmall = NewBands(picture->mRows[0][0], picture->mWidth[0], picture->mHeight[0], picture->mWidth[0], picture->mLevels[0] - 1, NULL);
    }
    if (planes >= 2) {
        band->mDown = NewBands(picture->mRows[1][0], picture->mWidth[1], picture->mHeight[1], picture->mWidth[1], picture->mLevels[1] - 1, NULL);
    }
    if (planes >= 3) {
        band->mAcross = NewBands(picture->mRows[2][0], picture->mWidth[2], picture->mHeight[2], picture->mWidth[2], picture->mLevels[2] - 1, NULL);
    }
    return band;
}

/* Adds one quarter to the whole. */
#define MEASURE(part)                                                \
    if (part != NULL) {                                              \
        BandMeasure(part);                                           \
        band->mBits += part->mBits;                                  \
        band->mLargest = MAX(band->mLargest, part->mLargest);        \
        count++;                                                     \
    }

/* The largest coefficient and the average cost of every band. Nobody reads them. */
static void BandMeasure(WaveBand* band) {
    s32 x, y, count, size;
    s16* at;

    if (band == NULL) {
        return;
    }
    if (band->mIsLeaf) {
        at = band->mPoints;
        band->mBits = 0;
        band->mLargest = 0;
        for (y = 0; y < band->mHeight; y++) {
            for (x = 0; x < band->mWidth; x++) {
                s32 point = *at++;
                size = point < 0 ? -point : point;
                if (size > band->mLargest) {
                    band->mLargest = size;
                }
                if (size != 0) {
                    band->mBits++;
                }
            }
            at += band->mGap;
        }
        band->mBits = BandBits(band);
    } else {
        count = 0;
        band->mLargest = 0;
        band->mBits = 0;
        MEASURE(band->mSmall)
        MEASURE(band->mDown)
        MEASURE(band->mAcross)
        MEASURE(band->mBoth)
        if (count != 0) {
            band->mBits /= count;
        }
    }
}

enum { kSizes = 64 };

/* Estimates how many bits a point takes if it is coded with a model for each average of the points to the left and above. */
static s32 BandBits(WaveBand* band) {
    s32 totals[kSizes];
    s32 escapes[kSizes];
    s32 x, y;
    s16* at;
    s32 bits;
    s32* counts = AllocClear(kSizes * kSizes * sizeof(s32));
    s32 i, up;

    if (counts == NULL) {
        return 0;
    }
    memset(counts, 0, kSizes * kSizes * sizeof(s32));
    for (i = 0; i < kSizes; i++) {
        totals[i] = 1;
        escapes[i] = 1;
    }
    at = band->mPoints;
    bits = 0;
    up = -(band->mWidth + band->mGap);
    for (y = 0; y < band->mHeight; y++) {
        for (x = 0; x < band->mWidth; x++) {
            s32 around;
            s32 size = ABS(*at);

            if (x != 0 && y != 0) {
                around = (ABS(at[-1]) + ABS(at[up])) >> 1;
            } else if (x != 0) {
                around = ABS(at[-1]);
            } else if (y != 0) {
                around = ABS(at[up]);
            } else {
                around = 0;
            }
            at++;
            size = MIN(size >> 2, kSizes - 1);
            around = MIN(around >> 2, kSizes - 1);
            bits += Log2Of(totals[around]);
            if (counts[around * kSizes + size] != 0) {
                bits -= Log2Of(counts[around * kSizes + size]);
                if (counts[around * kSizes + size] == 1 && escapes[around] > 1) {
                    escapes[around]--;
                    totals[around]--;
                }
            } else {
                bits -= Log2Of(escapes[around]);
                bits += Log2Of(size + 1) + 1;
                escapes[around]++;
                totals[around]++;
            }
            counts[around * kSizes + size]++;
            totals[around]++;
        }
        at += band->mGap;
    }
    bits /= band->mHeight * band->mWidth;
    GV_FreeMemory(counts);
    return bits;
}

void WaveWrite(WavePicture* picture, WaveFile* file, s32 limit) {
    PlaneCoder* self = NewWriter(file, limit);
    s32 plane, w;

    if (self == NULL) {
        WaveFail("coder_create_write failed!");
    }
    self->mBegin(self);
    for (plane = 0; plane < picture->mPlanes; plane++) {
        w = picture->mWidth[plane] >> file->mLevels[plane];
        PutCorner(self, picture->mRows[plane][0], w, picture->mHeight[plane] >> file->mLevels[plane], picture->mWidth[plane] - w);
    }
    PutPlanes(self, picture, file->mLevels);
    WriterFinish(self);
    self->mEnd(self);
    PlaneCoderFree(self);
    memcpy(file->mPartSizes, picture->mPartSizes, sizeof(file->mPartSizes));
}

#undef IS_FULL
#define IS_FULL(self) (CoderBytesWritten(self->mCoder) >= self->mFile->mLimit)

static void PutPlanes(PlaneCoder* self, WavePicture* picture, s32* levels) {
    s16** rows;
    s32 w, planes, bits, h, plane, level, bit, largest;
    u32 parts = 0;

    memset(picture->mPartSizes, 0, sizeof(picture->mPartSizes));
    self->mFile->mLastRow = -1;
    largest = 0;
    planes = picture->mPlanes;
    for (plane = 0; plane < planes; plane++) {
        s32 end, width, point, size, height, bandWidth, bandHeight, x, y;
        s16* at;
        s16** all;
        s32 count;

        all = picture->mRows[plane];
        width = picture->mWidth[plane];
        height = picture->mHeight[plane];
        bandWidth = width >> levels[plane];
        bandHeight = height >> levels[plane];
        for (y = 0; y < bandHeight; y++) {
            at = &all[y][bandWidth];
            end = picture->mWidth[plane];
            for (x = bandWidth; x < end; x++) {
                point = *at++;
                size = point < 0 ? -point : point;
                if (size > largest) {
                    largest = size;
                }
            }
        }
        at = all[y];
        count = width * (height - bandHeight);
        while (count != 0) {
            point = *at++;
            count--;
            size = point < 0 ? -point : point;
            if (size > largest) {
                largest = size;
            }
        }
    }
    for (bits = 0; 1 << (bits + 1) <= largest; bits++) {
    }
    PutRun(bits, self->mCoder, 16, 8);
    for (bit = 1 << bits; bit >= 1; bit >>= 1) {
        if (!IS_FULL(self)) {
            PutMark(self, kMarkPart);
            ModelsReset(self);
        }
        for (level = levels[0]; level > 0; level--) {
            for (plane = 0; plane < picture->mPlanes; plane++) {
                if (level <= levels[plane]) {
                    w = picture->mWidth[plane] >> level;
                    h = picture->mHeight[plane] >> level;
                    rows = picture->mRows[plane];
                    if (!IS_FULL(self)) {
                        self->mPut(self, rows[0] + w, w, h, picture->mWidth[plane], rows[0] + (w >> 1), bit);
                    }
                    if (!IS_FULL(self)) {
                        self->mPut(self, rows[h], w, h, picture->mWidth[plane], rows[h >> 1], bit);
                    }
                    if (!IS_FULL(self)) {
                        self->mPut(self, rows[h] + w, w, h, picture->mWidth[plane], rows[h >> 1] + (w >> 1), bit);
                    }
                    if (!IS_FULL(self)) {
                        PutMark(self, kMarkEnd);
                    }
                }
            }
            if (!IS_FULL(self) && parts < kMostParts) {
                PutMark(self, kMarkEnd);
                picture->mPartSizes[parts] = CoderFlush(self->mCoder);
                parts++;
                PutMark(self, kMarkPart);
                ModelsReset(self);
            }
        }
    }
    if (self->mFile->mLastRow < 0) {
        self->mFile->mLastRow = picture->mHeight[plane] + 1;    /* plane is behind the last one here: that is mPlanes + 1 */
    }
}

/* A point whose first bit this is: its sign. */
#define PUT_SIGN(point, size)                 \
    if ((size & bits) == bit) {               \
        CoderPutBit(coder, point < 0);        \
    }

static void PutPass(PlaneCoder* self, s16* points, s32 width, s32 height, s32 pitch, s16* smaller, s32 bit) {
    s16* a;
    s16* b;
    s32 x, y;
    s16* row;
    s16* small;
    s32 a0, a1, b0, b1;
    SymbolModel** models = ((Models*)self->mModels)->mModels;
    RangeCoder* coder = self->mCoder;
    s32 higher;
    s32 bits = 0;
    s32 before, model, i, symbol;

    for (i = bit; i < kMostBit; i += i) {
        bits += i;
    }
    row = points;
    small = smaller;
    higher = bits - bit;
    for (y = 0; y < height; y += 2) {
        if (CoderBytesWritten(self->mCoder) >= self->mFile->mLimit) {
            if (self->mFile->mLastRow < 0) {
                self->mFile->mLastRow = y;
            }
            break;
        }
        a = row;
        b = row + pitch;
        for (x = 0; x < width; x += 2) {
            before = ABS(small[x >> 1]);
            a0 = ABS(a[0]);
            a1 = ABS(a[1]);
            b0 = ABS(b[0]);
            b1 = ABS(b[1]);
            model = ((a0 & higher) ? 1 : 0) + ((a1 & higher) ? 1 : 0) + ((b0 & higher) ? 1 : 0) + ((b1 & higher) ? 1 : 0);
            if (before & bits) {
                model += 5;
            }
            symbol = 0;
            if (a0 & bit) {
                symbol = 1;
            }
            if (a1 & bit) {
                symbol += 2;
            }
            if (b0 & bit) {
                symbol += 4;
            }
            if (b1 & bit) {
                symbol += 8;
            }
            ModelPut(models[model], symbol);
            PUT_SIGN(a[0], a0)
            PUT_SIGN(a[1], a1)
            PUT_SIGN(b[0], b0)
            PUT_SIGN(b[1], b1)
            a += 2;
            b += 2;
        }
        small += pitch;
        row += pitch + pitch;
    }
}

/* 0: only the escape was written, the symbol is new. */
static u32 ModelPut(SymbolModel* self, s32 symbol) {
    u32 count = self->mCounts[symbol];
    s32 i, from;

    if (count == 0) {
        CoderPut(self->mCoder, self->mTotal, self->mTotal + self->mEscape, self->mTotal + self->mEscape);
        ModelLearn(self, symbol);
        return 0;
    }
    from = 0;
    for (i = 0; i < symbol; i++) {
        from += self->mCounts[i];
    }
    CoderPut(self->mCoder, from, from + count, self->mTotal + self->mEscape);
    ModelLearn(self, symbol);
    return 1;
}
