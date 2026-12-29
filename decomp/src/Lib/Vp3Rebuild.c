#include "Lib/Vp3.h"
#include "Engine/Math.h"
#include "Runtime/String.h"

/* How much the filter at the edges of the blocks may change, for each step of the quality. */
static s32 kLimitsByStep[64] = {
    30, 25, 20, 20, 15, 15, 14, 14, 13, 13, 12, 12, 11, 11, 10, 10,
    9, 9, 8, 8, 7, 7, 7, 7, 6, 6, 6, 6, 5, 5, 5, 5,
    4, 4, 4, 4, 3, 3, 3, 3, 2, 2, 2, 2, 2, 2, 2, 2,
    0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0
};

static s32 kLimits[64] = {
    30, 25, 20, 20, 15, 15, 14, 14, 13, 13, 12, 12, 11, 11, 10, 10,
    9, 9, 8, 8, 7, 7, 7, 7, 6, 6, 6, 6, 5, 5, 5, 5,
    4, 4, 4, 4, 3, 3, 3, 3, 2, 2, 2, 2, 2, 2, 2, 2,
    2, 2, 2, 2, 2, 2, 2, 2, 1, 1, 1, 1, 1, 1, 1, 1
};

static void PutWholeBlock(Vp3* self, s32 block);
static void PutBlock(Vp3* self, s32 block);
static void CopyCoded(Vp3* self, u8* to, u8* from);
static void CopyOthers(Vp3* self, u8* to, u8* from);
static void MakeBorders(Vp3* self, u8* picture);
static void MakeBorderRows(Vp3* self, u8* picture, u32 first);
static void MakeBorderColumns(Vp3* self, u8* picture, u32 first);
static void FilterOld(Vp3* self);
static void FilterPicture(Vp3* self);

static void UseLimits(Vp3* self) {
    self->mLimits = self->mMakeLimits(self, kLimits[self->mQuality]);
}

#define COPY_ROW()  new[0] = old[0]; new[1] = old[1]
#define NEXT_ROW()  old = (u32*)((u8*)old + pitch); new = (u32*)((u8*)new + pitch)

void Vp3CopyBlock(u8* from, u8* to, u32 pitch) {
    u32* old = (u32*)from;
    u32* new = (u32*)to;

    COPY_ROW();
    NEXT_ROW();
    COPY_ROW();
    NEXT_ROW();
    COPY_ROW();
    NEXT_ROW();
    COPY_ROW();
    NEXT_ROW();
    COPY_ROW();
    NEXT_ROW();
    COPY_ROW();
    NEXT_ROW();
    COPY_ROW();
    NEXT_ROW();
    COPY_ROW();
}

/* How a block's brightness is guessed from the blocks around it. */
typedef struct Weights {
    s16 mUpLeft, mUp, mUpRight, mLeft;
    s16 mShift, mMask;              /* the division, toward 0 */
} Weights;

typedef struct Near {
    s32 mRow, mColumn;
} Near;

/* Coded, and made from the same picture? */
#define COUNTS(other)   (self->mIsCoded[other] && frame == frames[self->mModes[other]])

void Vp3Rebuild(Vp3* self) {
    s32 upLeft, near;
    /* by which of the neighbors count: 1 left, 2 up right, 4 up, 8 up left */
    Weights weights[16] = {
        {0, 0, 0, 0, 0, 0},
        {0, 0, 0, 1, 0, 0},
        {0, 0, 1, 0, 0, 0},
        {0, 0, 53, 75, 7, 127},
        {0, 1, 0, 0, 0, 0},
        {0, 1, 0, 1, 1, 1},
        {0, 1, 0, 0, 0, 0},
        {0, 0, 53, 75, 7, 127},
        {1, 0, 0, 0, 0, 0},
        {0, 0, 0, 1, 0, 0},
        {1, 0, 1, 0, 1, 1},
        {0, 0, 53, 75, 7, 127},
        {0, 1, 0, 0, 0, 0},
        {-26, 29, 0, 29, 5, 31},
        {3, 10, 3, 0, 4, 15},
        {-26, 29, 0, 29, 5, 31},
    };
    /* by mode: 0 this picture, 1 the last one, 2 the last whole one */
    s16 frames[8] = {1, 0, 1, 1, 1, 2, 2, 1};
    s32 leftIs;
    s16 last[3];
    s32 block, upRightIs, upIs, leftValue;
    void (*put)(Vp3* self, s32 block);
    s32 upLeftValue, i, upValue, upRightValue, left, around;
    s16 sum;
    s32 up;
    u32 columns = self->mColumns;
    u32 rows = self->mRows;
    /* blocks to look at when no neighbor counts */
    Near nears[26] = {
        {0, -2}, {-2, 0}, {-1, -2}, {-2, -1}, {-2, 1}, {-1, 2}, {-2, -2}, {-2, 2},
        {0, -3}, {-3, 0}, {-1, -3}, {-3, -1}, {-3, 1}, {-1, 3}, {-2, -3}, {-3, -2},
        {-3, 2}, {-2, 3}, {0, -4}, {-4, 0}, {-1, -4}, {-4, -1}, {-4, 1}, {-1, 4},
        {-3, -3}, {-3, 3},
    };
    s32 upRight, plane;
    u32 row, first;
    s32 frame;
    u32 column;

    if (Vp3FrameType(self) == 0) {
        put = PutWholeBlock;
    } else {
        put = PutBlock;
    }
    UseLimits(self);
    for (plane = 0; plane < 3; plane++) {
        switch (plane) {
            case 0:
                first = 0;
                columns = self->mColumns;
                rows = self->mRows;
                break;
            case 1:
                first = self->mGrayBlocks;
                columns = self->mColumns >> 1;
                rows = self->mRows >> 1;
                break;
            case 2:
                first = self->mGrayBlocks + self->mColorBlocks;
                columns = self->mColumns >> 1;
                rows = self->mRows >> 1;
                break;
        }
        last[0] = 0;
        last[1] = 0;
        last[2] = 0;
        block = first;
        for (row = 0; row < rows; row++) {
            for (column = 0; column < columns; column++, block++) {
                if (self->mIsCoded[block] || Vp3FrameType(self) == 0) {
                    frame = frames[self->mModes[block]];
                    switch ((column == 0) + ((row == 0) << 1) + ((column + 1 == columns) << 2)) {
                        case 0:
                            left = block - 1;
                            up = block - columns;
                            upRight = block - columns + 1;
                            upLeft = block - columns - 1;
                            leftValue = self->mValues[left][0];
                            upValue = self->mValues[up][0];
                            upRightValue = self->mValues[upRight][0];
                            upLeftValue = self->mValues[upLeft][0];
                            leftIs = COUNTS(left);
                            upRightIs = COUNTS(upRight);
                            around = upRightIs << 1 | ((leftIs | COUNTS(up) << 2) | COUNTS(upLeft) << 3);
                            break;
                        case 1:
                            up = block - columns;
                            upRight = block - columns + 1;
                            upValue = self->mValues[up][0];
                            upRightValue = self->mValues[upRight][0];
                            upIs = COUNTS(up);
                            upRightIs = COUNTS(upRight);
                            around = upIs << 2 | upRightIs << 1;
                            break;
                        case 2:
                        case 6:
                            left = block - 1;
                            leftValue = self->mValues[left][0];
                            around = COUNTS(left);
                            break;
                        case 3:
                            around = 0;
                            break;
                        case 4:
                            left = block - 1;
                            up = block - columns;
                            upLeft = block - columns - 1;
                            leftValue = self->mValues[left][0];
                            upValue = self->mValues[up][0];
                            upLeftValue = self->mValues[upLeft][0];
                            leftIs = COUNTS(left);
                            around = (leftIs | COUNTS(up) << 2) | COUNTS(upLeft) << 3;
                            break;
                    }
                    if (around == 0) {
                        near = 1;           /* also: nothing found */
                        for (i = 0; i < 0; i++) {   /* the search is switched off */
                            near = block + nears[i].mRow * columns + nears[i].mColumn;
                            if (near - first != 0 && self->mIsCoded[near] && frame == frames[self->mModes[near]]) {
                                self->mValues[block][0] += self->mValues[near][0];
                                near = 0;
                                break;
                            }
                        }
                        if (near) {
                            self->mValues[block][0] += last[frame];
                        }
                    } else {
                        sum = weights[around].mUpLeft * upLeftValue + weights[around].mUp * upValue
                            + weights[around].mUpRight * upRightValue + weights[around].mLeft * leftValue;
                        if (weights[around].mShift) {
                            sum += (sum >> 15) & weights[around].mMask;
                            sum >>= weights[around].mShift;
                        }
                        switch (around) {
                            case 13:
                            case 15:
                                if (fn_7F030A40(sum - upValue) > 128.0) {
                                    sum = upValue;
                                } else if (fn_7F030A40(sum - leftValue) > 128.0) {
                                    sum = leftValue;
                                } else if (fn_7F030A40(sum - upLeftValue) > 128.0) {
                                    sum = upLeftValue;
                                }
                                break;
                        }
                        self->mValues[block][0] += sum;
                    }
                    last[frame] = self->mValues[block][0];
                    put(self, block);
                }
            }
        }
    }
    if (self->mCodedCount > (s32)(self->mBlocks >> 1)) {
        u8* picture = self->mThis;

        self->mThis = self->mLast;
        self->mLast = picture;
        CopyOthers(self, self->mLast, self->mThis);
    } else {
        CopyCoded(self, self->mLast, self->mThis);
    }
    if (self->mVersion == 0) {
        FilterOld(self);
    } else {
        FilterPicture(self);
    }
    if (Vp3FrameType(self) == 0) {
        CopyCoded(self, self->mGolden, self->mLast);
    }
    self->x1ed8_();
}

static void PutWholeBlock(Vp3* self, s32 block) {
    u32 pitch, at;

    if (block < (s32)self->mGrayBlocks) {
        pitch = self->mPitch;
        Vp3UseGrayTable(self);
    } else {
        pitch = self->mColorPitch;
        Vp3UseColorTable(self);
    }
    self->mBlockValues = self->mValues[block];
    self->mTransform[self->mFilled[block]](self->mBlockValues, self->mTable, self->mBlockPixels);
    at = Vp3PixelOf(self->mFullPixels, block);
    self->mPutWhole(self, &self->mThis[at], self->mBlockPixels, pitch);
}

static void PutBlock(Vp3* self, s32 block) {
    u32 pitch;
    s32 fraction;
    u32 at;
    s32 shift, move;
    u8* old;
    s32 mask;
    u8* old2;

    if (Vp3FrameType(self) == 0) {
        self->mMode = 1;
    } else {
        self->mMode = self->mModes[block];
    }
    if (block < (s32)self->mGrayBlocks) {
        pitch = self->mPitch;
        shift = 1;
        mask = 1;
        if (self->mMode == 1) {
            Vp3UseGrayTable(self);
        } else {
            Vp3UseChangeTable(self);
        }
    } else {
        pitch = self->mColorPitch;
        shift = 2;
        mask = 3;
        if (self->mMode == 1) {
            Vp3UseColorTable(self);
        } else {
            Vp3UseChangeTable(self);
        }
    }
    self->mBlockValues = self->mValues[block];
    self->mTransform[self->mFilled[block]](self->mBlockValues, self->mTable, self->mBlockPixels);
    at = Vp3PixelOf(self->mFullPixels, block);
    if (self->mMode == 0) {
        self->mPutChange(self, &self->mThis[at], &self->mLast[at], self->mBlockPixels, pitch);
    } else if (kVp3HasVector[self->mMode]) {
        self->mVector.x = self->mVectors[block].x;
        self->mVector.y = self->mVectors[block].y;
        move = 0;
        fraction = 0;
        if (self->mVector.x > 0) {
            move = self->mVector.x >> shift;
            if (self->mVector.x & mask) {
                fraction = 1;
            }
        } else if (self->mVector.x < 0) {
            move = -(-self->mVector.x >> shift);
            if (-self->mVector.x & mask) {
                fraction = -1;
            }
        }
        if (self->mVector.y > 0) {
            move += pitch * (self->mVector.y >> shift);
            if (self->mVector.y & mask) {
                fraction += pitch;
            }
        } else if (self->mVector.y < 0) {
            move -= pitch * (-self->mVector.y >> shift);
            if (-self->mVector.y & mask) {
                fraction -= pitch;
            }
        }
        if (self->mMode == 6) {
            old = &self->mGolden[at] + move;
        } else {
            old = &self->mLast[at] + move;
        }
        old2 = old + fraction;
        if (old - old2 == 0) {
            self->mPutChange(self, &self->mThis[at], old, self->mBlockPixels, pitch);
        } else {
            self->mPutBetween(self, &self->mThis[at], old, old2, self->mBlockPixels, pitch);
        }
    } else if (self->mMode == 5) {
        self->mPutChange(self, &self->mThis[at], &self->mGolden[at], self->mBlockPixels, pitch);
    } else {
        self->mPutWhole(self, &self->mThis[at], self->mBlockPixels, pitch);
    }
}

static void CopyCoded(Vp3* self, u8* to, u8* from) {
    u32 block, at;
    u32 pitch = self->mPitch;

    for (block = 0; block < self->mGrayBlocks; block++) {
        if (self->mIsCoded[block]) {
            at = Vp3PixelOf(self->mFullPixels, block);
            self->mCopyBlock(&from[at], &to[at], pitch);
        }
    }
    pitch = self->mColorPitch;
    for (block = self->mGrayBlocks; block < self->mBlocks; block++) {
        if (self->mIsCoded[block]) {
            at = Vp3PixelOf(self->mFullPixels, block);
            self->mCopyBlock(&from[at], &to[at], pitch);
        }
    }
    MakeBorders(self, to);
}

static void CopyOthers(Vp3* self, u8* to, u8* from) {
    u32 block, at;
    u32 pitch = self->mPitch;

    for (block = 0; block < self->mGrayBlocks; block++) {
        if (!self->mIsCoded[block]) {
            at = Vp3PixelOf(self->mFullPixels, block);
            self->mCopyBlock(&from[at], &to[at], pitch);
        }
    }
    pitch = self->mColorPitch;
    for (block = self->mGrayBlocks; block < self->mBlocks; block++) {
        if (!self->mIsCoded[block]) {
            at = Vp3PixelOf(self->mFullPixels, block);
            self->mCopyBlock(&from[at], &to[at], pitch);
        }
    }
    MakeBorders(self, to);
}

/* The pixels at the edge once more all around, for vectors that point outside. */
static void MakeBorders(Vp3* self, u8* picture) {
    u32 first = 0;

    MakeBorderColumns(self, picture, first);
    MakeBorderRows(self, picture, first);
    first = self->mGrayBlocks;
    MakeBorderColumns(self, picture, first);
    MakeBorderRows(self, picture, first);
    first = self->mGrayBlocks + self->mColorBlocks;
    MakeBorderColumns(self, picture, first);
    MakeBorderRows(self, picture, first);
}

/* Above and below, with the corners. */
static void MakeBorderRows(Vp3* self, u8* picture, u32 first) {
    s32 pitch;
    u32 i, last, blocks, columns, border;
    u8* bottom;
    u8* top;
    u8* below;
    u8* above;

    if (first == 0) {
        last = self->mPitch * (self->mBlockHeight - 1);
        pitch = self->mPitch;
        border = 16;
        blocks = self->mGrayBlocks;
        columns = self->mColumns;
    } else {
        last = self->mColorPitch * (self->mBlockHeight - 1);
        pitch = self->mColorPitch;
        border = 8;
        blocks = self->mColorBlocks;
        columns = self->mColumns >> 1;
    }
    top = &picture[Vp3PixelOf(self->mFullPixels, first) - border];
    above = top - border * pitch;
    bottom = &picture[last + Vp3PixelOf(self->mFullPixels, first + blocks - columns) - border];
    below = bottom + pitch;
    for (i = 0; i < border; i++) {
        memcpy(above, top, pitch);
        memcpy(below, bottom, pitch);
        above += pitch;
        below += pitch;
    }
}

static void MakeBorderColumns(Vp3* self, u8* picture, u32 first) {
    u32 border, columns, pitch, height, at;
    u8* left;
    u32 i;
    u8* right;
    u8* before;
    u8* behind;

    if (first == 0) {
        pitch = self->mPitch;
        border = 16;
        columns = self->mColumns;
        height = self->mHeight;
    } else {
        pitch = self->mColorPitch;
        border = 8;
        columns = self->mColumns >> 1;
        height = self->mHeight >> 1;
    }
    at = Vp3PixelOf(self->mFullPixels, first);
    left = &picture[at];
    before = &picture[at - border];
    at = Vp3PixelOf(self->mFullPixels, first + columns - 1);
    at += self->mBlockWidth - 1;
    right = &picture[at];
    behind = right + 1;
    for (i = 0; i < height; i++) {
        memset(before, *left, border);
        memset(behind, *right, border);
        left += pitch;
        right += pitch;
        before += pitch;
        behind += pitch;
    }
}

#define CLEAR8(at)                                          \
    values[(at)] = 0;     values[(at) + 1] = 0;             \
    values[(at) + 2] = 0; values[(at) + 3] = 0;             \
    values[(at) + 4] = 0; values[(at) + 5] = 0;             \
    values[(at) + 6] = 0; values[(at) + 7] = 0

void Vp3ClearCoded(Vp3* self) {
    s32 i;
    s16* values;

    for (i = 0; i < self->mCodedCount; i++) {
        values = self->mValues[self->mCoded[i]];
        CLEAR8(0);
        CLEAR8(8);
        CLEAR8(16);
        CLEAR8(24);
        CLEAR8(32);
        CLEAR8(40);
        CLEAR8(48);
        CLEAR8(56);
    }
}

/* The four pixels across an edge: the two next to it are brought together. */
#define SMOOTH(a, b, c, d)                                                  \
    change = limits[((a) - (b) * 3 + (c) * 3 - (d) + 4) >> 3];              \
    (b) = clamp[(b) + change];                                              \
    (c) = clamp[(c) - change]

void Vp3FilterAcross(Vp3* self, u8* at, u32 pitch, s32* limits) {
    s32 change;
    u8* clamp = &gVp3Clamp[0x100];

    SMOOTH(at[0], at[1], at[2], at[3]);
    at += pitch;
    SMOOTH(at[0], at[1], at[2], at[3]);
    at += pitch;
    SMOOTH(at[0], at[1], at[2], at[3]);
    at += pitch;
    SMOOTH(at[0], at[1], at[2], at[3]);
    at += pitch;
    SMOOTH(at[0], at[1], at[2], at[3]);
    at += pitch;
    SMOOTH(at[0], at[1], at[2], at[3]);
    at += pitch;
    SMOOTH(at[0], at[1], at[2], at[3]);
    at += pitch;
    SMOOTH(at[0], at[1], at[2], at[3]);
}

#define SMOOTH_DOWN(x)  SMOOTH(*(at + (x) - pitch * 2), *(at + (x) - pitch), at[x], at[(x) + pitch])

void Vp3FilterDown(Vp3* self, u8* at, u32 pitch, s32* limits) {
    s32 change;
    u8* clamp = &gVp3Clamp[0x100];

    SMOOTH_DOWN(0);
    SMOOTH_DOWN(1);
    SMOOTH_DOWN(2);
    SMOOTH_DOWN(3);
    SMOOTH_DOWN(4);
    SMOOTH_DOWN(5);
    SMOOTH_DOWN(6);
    SMOOTH_DOWN(7);
}

s32* Vp3MakeLimits(Vp3* self, s32 limit) {
    s32* middle = &self->mFilterLimits[256];
    s32 i;

    memset(self->mFilterLimits, 0, sizeof(self->mFilterLimits));
    for (i = 0; i < limit; i++) {
        middle[-i - limit] = i - limit;
        middle[-i] = -i;
        middle[i] = i;
        middle[i + limit] = limit - i;
    }
    return middle;
}

#define ACROSS(block, move)                                                                     \
    self->mFilterAcross(self, &self->mLast[Vp3PixelOf(self->mFullPixels, block) + (move)], pitch, limits)
#define DOWN(block)                                                                             \
    self->mFilterDown(self, &self->mLast[Vp3PixelOf(self->mFullPixels, block)], pitch, limits)

/* Only the last plane's last row is filtered: the first version did it so. */
static void FilterOld(Vp3* self) {
    s32 block;
    s32* limits;
    s32 columns = self->mColumns;
    s32 first;
    s32 rows = self->mRows;
    s32 limit, line;
    u32 pitch;
    s32 plane, i, row, column;

    for (i = 63; i >= 0; i--) {
        if (i == 0 || self->mSteps[i] >= self->mStep) {
            break;
        }
    }
    limit = kLimitsByStep[i];
    if (limit == 0) {
        return;
    }
    limits = self->mMakeLimits(self, limit);
    for (plane = 0; plane < 3; plane++) {
        switch (plane) {
            case 0:
                first = 0;
                columns = self->mColumns;
                rows = self->mRows;
                pitch = self->mPitch;
                line = self->mColumns;
                break;
            case 1:
                first = self->mGrayBlocks;
                columns = (s32)self->mColumns >> 1;
                rows = (s32)self->mRows >> 1;
                pitch = self->mColorPitch;
                line = (s32)self->mColumns / 2;
                break;
            case 2:
                first = self->mGrayBlocks + self->mColorBlocks;
                columns = (s32)self->mColumns >> 1;
                rows = (s32)self->mRows >> 1;
                pitch = self->mColorPitch;
                line = (s32)self->mColumns / 2;
                break;
        }
        /* the first row */
        block = first;
        if (self->mIsCoded[block]) {
            if (!self->mIsCoded[block + 1]) {
                ACROSS(block, 6);
            }
            if (!self->mIsCoded[block + line]) {
                DOWN(block + line);
            }
        }
        block = first + 1;
        for (column = 1; column < columns - 1; column++, block++) {
            if (self->mIsCoded[block]) {
                ACROSS(block, -2);
                if (!self->mIsCoded[block + 1]) {
                    ACROSS(block, 6);
                }
                if (!self->mIsCoded[block + line]) {
                    DOWN(block + line);
                }
            }
        }
        if (self->mIsCoded[block]) {
            ACROSS(block, -2);
            if (!self->mIsCoded[block + line]) {
                DOWN(block + line);
            }
        }
        block++;
        /* the rows between */
        for (row = 1; row < rows - 1; row++) {
            if (self->mIsCoded[block]) {
                DOWN(block);
                if (!self->mIsCoded[block + 1]) {
                    ACROSS(block, 6);
                }
                if (!self->mIsCoded[block + line]) {
                    DOWN(block + line);
                }
            }
            block++;
            for (column = 1; column < columns - 1; column++, block++) {
                if (self->mIsCoded[block]) {
                    ACROSS(block, -2);
                    DOWN(block);
                    if (!self->mIsCoded[block + 1]) {
                        ACROSS(block, 6);
                    }
                    if (!self->mIsCoded[block + line]) {
                        DOWN(block + line);
                    }
                }
            }
            if (self->mIsCoded[block]) {
                ACROSS(block, -2);
                DOWN(block);
                if (!self->mIsCoded[block + line]) {
                    DOWN(block + line);
                }
            }
            block++;
        }
    }
    /* the last row */
    if (self->mIsCoded[block]) {
        DOWN(block);
        if (!self->mIsCoded[block + 1]) {
            ACROSS(block, 6);
        }
    }
    block++;
    for (i = 1; i < columns - 1; i++, block++) {
        if (self->mIsCoded[block]) {
            ACROSS(block, -2);
            DOWN(block);
            if (!self->mIsCoded[block + 1]) {
                ACROSS(block, 6);
            }
        }
    }
    if (self->mIsCoded[block]) {
        ACROSS(block, -2);
        DOWN(block);
    }
}

/* The edges of all blocks that were coded. */
static void FilterPicture(Vp3* self) {
    s32 block;
    s32* limits;
    s32 limit;
    s32 columns = self->mColumns;
    s32 first;
    s32 rows = self->mRows;
    s32 line;
    u32 pitch;
    s32 plane, i, row, column;

    for (i = 63; i >= 0; i--) {
        if (i == 0 || self->mSteps[i] >= self->mStep) {
            break;
        }
    }
    limit = kLimitsByStep[i];
    if (limit == 0) {
        return;
    }
    limits = self->mMakeLimits(self, limit);
    for (plane = 0; plane < 3; plane++) {
        switch (plane) {
            case 0:
                first = 0;
                columns = self->mColumns;
                rows = self->mRows;
                pitch = self->mPitch;
                line = self->mColumns;
                break;
            case 1:
                first = self->mGrayBlocks;
                columns = (s32)self->mColumns >> 1;
                rows = (s32)self->mRows >> 1;
                pitch = self->mColorPitch;
                line = (s32)self->mColumns / 2;
                break;
            case 2:
                first = self->mGrayBlocks + self->mColorBlocks;
                columns = (s32)self->mColumns >> 1;
                rows = (s32)self->mRows >> 1;
                pitch = self->mColorPitch;
                line = (s32)self->mColumns / 2;
                break;
        }
        /* the first row */
        block = first;
        if (self->mIsCoded[block]) {
            if (!self->mIsCoded[block + 1]) {
                ACROSS(block, 6);
            }
            if (!self->mIsCoded[block + line]) {
                DOWN(block + line);
            }
        }
        block = first + 1;
        for (column = 1; column < columns - 1; column++, block++) {
            if (self->mIsCoded[block]) {
                ACROSS(block, -2);
                if (!self->mIsCoded[block + 1]) {
                    ACROSS(block, 6);
                }
                if (!self->mIsCoded[block + line]) {
                    DOWN(block + line);
                }
            }
        }
        if (self->mIsCoded[block]) {
            ACROSS(block, -2);
            if (!self->mIsCoded[block + line]) {
                DOWN(block + line);
            }
        }
        block++;
        /* the rows between */
        for (row = 1; row < rows - 1; row++) {
            if (self->mIsCoded[block]) {
                DOWN(block);
                if (!self->mIsCoded[block + 1]) {
                    ACROSS(block, 6);
                }
                if (!self->mIsCoded[block + line]) {
                    DOWN(block + line);
                }
            }
            block++;
            for (column = 1; column < columns - 1; column++, block++) {
                if (self->mIsCoded[block]) {
                    ACROSS(block, -2);
                    DOWN(block);
                    if (!self->mIsCoded[block + 1]) {
                        ACROSS(block, 6);
                    }
                    if (!self->mIsCoded[block + line]) {
                        DOWN(block + line);
                    }
                }
            }
            if (self->mIsCoded[block]) {
                ACROSS(block, -2);
                DOWN(block);
                if (!self->mIsCoded[block + line]) {
                    DOWN(block + line);
                }
            }
            block++;
        }
        /* the last row */
        if (self->mIsCoded[block]) {
            DOWN(block);
            if (!self->mIsCoded[block + 1]) {
                ACROSS(block, 6);
            }
        }
        block++;
        for (column = 1; column < columns - 1; column++, block++) {
            if (self->mIsCoded[block]) {
                ACROSS(block, -2);
                DOWN(block);
                if (!self->mIsCoded[block + 1]) {
                    ACROSS(block, 6);
                }
            }
        }
        if (self->mIsCoded[block]) {
            ACROSS(block, -2);
            DOWN(block);
        }
    }
}
