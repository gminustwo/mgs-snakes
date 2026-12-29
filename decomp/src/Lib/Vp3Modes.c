#include "Lib/Vp3.h"

/* What each macro block is made from: how (its mode) and from where (its vector). */

enum {
    kModeNew = 1,                   /* from nothing */
    kModeVector = 2,                /* the last picture, moved */
    kModeLast = 3,                  /* moved as before */
    kModeBefore = 4,                /* and as before that */
    kModeGoldenVector = 6,          /* the last whole picture, moved */
    kModeFour = 7                   /* a vector for each of the four blocks */
};

static void ReadModes(Vp3* self, u32 superRows, u32 superColumns, u32 columnsLeft, u32 rowsLeft);
static void ReadVectors(Vp3* self, u32 superRows, u32 superColumns, u32 columnsLeft, u32 rowsLeft);

void Vp3DecodeBlocks(Vp3* self) {
    u32 columnsLeft = self->mColumns % 4;
    u32 rowsLeft = self->mRows % 4;
    u32 i;

    if (self->mSkip == 0) {
        for (i = 0; i < self->mBlocks; i++) {
            self->mModes[i] = 0;
            self->mVectors[i].x = 0;
            self->mVectors[i].y = 0;
        }
        self->mEmptyRun = 0;
        self->x58_ = self->mCodedCount;
        ReadModes(self, self->mSuperRows, self->mSuperColumns, columnsLeft, rowsLeft);
        ReadVectors(self, self->mSuperRows, self->mSuperColumns, columnsLeft, rowsLeft);
        self->mReadTokens(self);
        Vp3Rebuild(self);
    }
}

/* Which modes the shortest codes stand for. The first row is read from the stream. */
static u32 sModes[7][8] = {
    {0, 0, 0, 0, 0, 0, 0, 0},
    {3, 4, 2, 0, 1, 5, 6, 7},
    {3, 4, 0, 2, 1, 5, 6, 7},
    {3, 2, 4, 0, 1, 5, 6, 7},
    {3, 2, 0, 4, 1, 5, 6, 7},
    {0, 3, 4, 2, 1, 5, 6, 7},
    {0, 5, 3, 4, 2, 1, 6, 7}
};

static void ReadModes(Vp3* self, u32 superRows, u32 superColumns, u32 columnsLeft, u32 rowsLeft) {
    u32 block, scheme, macro, i, row, column, mode, color, super, coded, x, y;

    super = 0;
    coded = 0;
    if (Vp3FrameType(self) == 0) {
        for (i = 0; i < self->mBlocks; i++) {
            self->mModes[i] = kModeNew;
        }
    } else {
        scheme = Vp3ReadBits(&self->mBits, 3);
        if (scheme == 0) {
            for (i = 0; i < 8; i++) {
                sModes[0][Vp3ReadBits(&self->mBits, 3)] = i;
            }
        }
        for (row = 0; row < superRows; row++) {
            for (column = 0; column < superColumns; column++) {
                for (macro = 0; macro < 4; macro++) {
                    if (Vp3MapMacro(self->mMap, super, macro) >= 0 && self->mMacroIsCoded[coded++]) {
                        block = Vp3MapMacro(self->mMap, super, macro);
                        if (scheme == 7) {
                            mode = Vp3ReadBits(&self->mBits, 3);
                        } else {
                            mode = sModes[scheme][Vp3ReadMode(self)];
                        }
                        self->mModes[block] = mode;
                        self->mModes[block + 1] = mode;
                        self->mModes[block + self->mColumns] = mode;
                        self->mModes[block + self->mColumns + 1] = mode;
                        x = block % self->mColumns / 2;
                        y = block / (self->mColumns * 2);
                        color = x + y * (self->mColumns / 2);
                        self->mModes[self->mGrayBlocks + color] = mode;
                        self->mModes[self->mGrayBlocks + self->mColorBlocks + color] = mode;
                    }
                }
                super++;
            }
        }
    }
}

static s32 ReadVectorPart(Vp3Bits* bits);
static s32 ReadPlainVectorPart(Vp3Bits* bits);

static void ReadVectors(Vp3* self, u32 superRows, u32 superColumns, u32 columnsLeft, u32 rowsLeft) {
    u32 block;
    s32 x0;
    s32 y0;
    s32 lastX;
    s32 lastY;
    s32 beforeX;
    s32 beforeY;
    s32 x1;
    s32 x2;
    s32 x3;
    s32 x4;
    s32 x5;
    s32 y1;
    s32 y2;
    s32 y3;
    s32 y4;
    s32 y5;
    u32 macro;
    u32 mode;
    s32 (*read)(Vp3Bits* bits);
    u32 row;
    u32 column;
    u32 super = 0;
    u32 coded = 0;
    u32 color, x, y;
    s32 oldX;
    s32 oldY;

    if (Vp3FrameType(self) == 0) {
        return;
    }
    beforeY = beforeX = lastY = lastX = 0;
    if (Vp3ReadBit(&self->mBits) == 0) {
        read = ReadVectorPart;
    } else {
        read = ReadPlainVectorPart;
    }
    for (row = 0; row < superRows; row++) {
        for (column = 0; column < superColumns; column++) {
            for (macro = 0; macro < 4; macro++) {
                if (Vp3MapMacro(self->mMap, super, macro) >= 0 && self->mMacroIsCoded[coded++]) {
                    block = Vp3MapMacro(self->mMap, super, macro);
                    y0 = x0 = 0;            /* x1 to y5 keep what is in them, a slip of the authors */
                    mode = self->mModes[block];
                    if (mode == kModeVector || mode == kModeGoldenVector) {
                        x0 = read(&self->mBits);
                        x1 = x0;
                        x2 = x0;
                        x3 = x0;
                        x4 = x0;
                        x5 = x0;
                        y0 = read(&self->mBits);
                        y1 = y0;
                        y2 = y0;
                        y3 = y0;
                        y4 = y0;
                        y5 = y0;
                    } else if (mode == kModeFour) {
                        x0 = read(&self->mBits);
                        y0 = read(&self->mBits);
                        x1 = read(&self->mBits);
                        y1 = read(&self->mBits);
                        x2 = read(&self->mBits);
                        y2 = read(&self->mBits);
                        x3 = read(&self->mBits);
                        y3 = read(&self->mBits);
                        x4 = x0 + x1 + x2 + x3;
                        if (x4 >= 0) {
                            x4 = (x4 + 2) / 4;
                        } else {
                            x4 = (x4 - 2) / 4;
                        }
                        x5 = x4;
                        y4 = y0 + y1 + y2 + y3;
                        if (y4 >= 0) {
                            y4 = (y4 + 2) / 4;
                        } else {
                            y4 = (y4 - 2) / 4;
                        }
                        y5 = y4;
                    }
                    if (mode == kModeVector) {
                        beforeX = lastX;
                        beforeY = lastY;
                        lastX = x0;
                        lastY = y0;
                    } else if (mode == kModeLast) {
                        x0 = lastX;
                        x1 = lastX;
                        x2 = lastX;
                        x3 = lastX;
                        x4 = lastX;
                        x5 = lastX;
                        y0 = lastY;
                        y1 = lastY;
                        y2 = lastY;
                        y3 = lastY;
                        y4 = lastY;
                        y5 = lastY;
                    } else if (mode == kModeBefore) {
                        x0 = beforeX;
                        x1 = beforeX;
                        x2 = beforeX;
                        x3 = beforeX;
                        x4 = beforeX;
                        x5 = beforeX;
                        y0 = beforeY;
                        y1 = beforeY;
                        y2 = beforeY;
                        y3 = beforeY;
                        y4 = beforeY;
                        y5 = beforeY;
                        oldX = beforeX;
                        oldY = beforeY;
                        beforeX = lastX;
                        beforeY = lastY;
                        lastX = oldX;
                        lastY = oldY;
                    } else if (mode == kModeFour) {
                        beforeX = lastX;
                        beforeY = lastY;
                        lastX = x3;
                        lastY = y3;
                    }
                    self->mVectors[block].x = x0;
                    self->mVectors[block].y = y0;
                    self->mVectors[block + 1].x = x1;
                    self->mVectors[block + 1].y = y1;
                    self->mVectors[block + self->mColumns].x = x2;
                    self->mVectors[block + self->mColumns].y = y2;
                    self->mVectors[block + self->mColumns + 1].x = x3;
                    self->mVectors[block + self->mColumns + 1].y = y3;
                    x = block % self->mColumns / 2;
                    y = block / (self->mColumns * 2);
                    color = x + y * (self->mColumns / 2);
                    self->mVectors[self->mGrayBlocks + color].x = x4;
                    self->mVectors[self->mGrayBlocks + color].y = y4;
                    self->mVectors[self->mGrayBlocks + self->mColorBlocks + color].x = x5;
                    self->mVectors[self->mGrayBlocks + self->mColorBlocks + color].y = y5;
                }
            }
            super++;
        }
    }
}

/* Half pixels, -31 to 31: short ones have shorter codes. */
static s32 ReadVectorPart(Vp3Bits* bits) {
    s32 value;

    switch (Vp3ReadBits(bits, 3)) {
    case 0:
        value = 0;
        break;
    case 1:
        value = 1;
        break;
    case 2:
        value = -1;
        break;
    case 3:
        if (Vp3ReadBit(bits)) {
            value = -2;
        } else {
            value = 2;
        }
        break;
    case 4:
        if (Vp3ReadBit(bits)) {
            value = -3;
        } else {
            value = 3;
        }
        break;
    case 5:
        value = Vp3ReadBits(bits, 2) + 4;
        if (Vp3ReadBit(bits)) {
            value = -value;
        }
        break;
    case 6:
        value = Vp3ReadBits(bits, 3) + 8;
        if (Vp3ReadBit(bits)) {
            value = -value;
        }
        break;
    case 7:
        value = Vp3ReadBits(bits, 4) + 16;
        if (Vp3ReadBit(bits)) {
            value = -value;
        }
        break;
    }
    return value;
}

static s32 ReadPlainVectorPart(Vp3Bits* bits) {
    s32 value = Vp3ReadBits(bits, 5);

    if (Vp3ReadBit(bits)) {
        value = -value;
    }
    return value;
}
