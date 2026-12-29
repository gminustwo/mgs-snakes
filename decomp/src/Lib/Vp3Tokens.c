#include "Lib/Vp3.h"
#include "Runtime/String.h"

/* The coefficients: codes for tokens, each a value, some zeros or the end of blocks. */

s32 Vp3FindToken(Vp3Bits* bits, Vp3Node* node) {
    while (node->mToken < 0) {
        if (Vp3ReadBit(bits)) {
            node = node->mOne;
        } else {
            node = node->mZero;
        }
    }
    return node->mToken;
}

/* While the tokens are read, the next bit is the top one of mWord. */
static inline u32 ReadTop(Vp3Bits* bits, s32 count) {
    u32 value, next;

    if (bits->mLeft >= count) {
        bits->mLeft -= count;
        value = bits->mWord >> (32 - count);
        bits->mWord = bits->mWord << count | value;
        return value;
    }
    count -= bits->mLeft;
    next = *(u32*)bits->mAt;
    bits->mAt += 4;
    value = bits->mLeft != 0 ? bits->mWord >> (32 - bits->mLeft) << count : 0;
    bits->mWord = next << count | next >> (32 - count);
    bits->mLeft = 32 - count;
    return value | next >> (32 - count);
}

static inline s32 ReadTopToken(Vp3Bits* bits, Vp3Node* node) {
    while (node->mToken < 0) {
        if (bits->mLeft == 0) {
            bits->mWord = *(u32*)bits->mAt;
            bits->mAt += 4;
            bits->mLeft = 32;
        }
        node = bits->mWord >> 31 ? node->mOne : node->mZero;
        bits->mWord <<= 1;
        bits->mLeft--;
    }
    if (bits->mLeft == 0) {
        bits->mWord <<= 1;          /* nothing is left in it, but the original does it */
    }
    return node->mToken;
}

#define SIGNED(value, isNegative) ((isNegative) ? -(value) : (value))

/* One token of a block. The original reads the bits with assembly, written out in every case; the rest of it is compiled. */
static void ReadToken(Vp3* self, Vp3Bits* bits, s16* values, Vp3Node* tree, s32 block) {
    s32 token = ReadTopToken(bits, tree);
    s32 at = self->mFilled[block];
    s32 value = 0;
    u32 more;

    switch (token) {
    case 0:                         /* 0 to 6: so many blocks end */
        at = 63;
        break;
    case 1:
        self->mEmptyRun = 1;
        at = 63;
        break;
    case 2:
        self->mEmptyRun = 2;
        at = 63;
        break;
    case 3:
        self->mEmptyRun = ReadTop(bits, 2) + 3;
        at = 63;
        break;
    case 4:
        self->mEmptyRun = ReadTop(bits, 3) + 7;
        at = 63;
        break;
    case 5:
        self->mEmptyRun = ReadTop(bits, 4) + 15;
        at = 63;
        break;
    case 6:
        self->mEmptyRun = ReadTop(bits, 12) - 1;
        at = 63;
        break;
    case 7:                         /* zeros */
        at += ReadTop(bits, 3);
        break;
    case 8:
        at += ReadTop(bits, 6);
        break;
    case 9:                         /* a value */
        value = 1;
        break;
    case 10:
        value = -1;
        break;
    case 11:
        value = 2;
        break;
    case 12:
        value = -2;
        break;
    case 13:
    case 14:
    case 15:
    case 16:
        more = ReadTop(bits, 1);
        value = SIGNED(token - 10, more);
        break;
    case 17:
        more = ReadTop(bits, 2);
        value = SIGNED((s32)(more & 1) + 7, more >> 1);
        break;
    case 18:
        more = ReadTop(bits, 3);
        value = SIGNED((s32)(more & 3) + 9, more >> 2);
        break;
    case 19:
        more = ReadTop(bits, 4);
        value = SIGNED((s32)(more & 7) + 13, more >> 3);
        break;
    case 20:
        more = ReadTop(bits, 5);
        value = SIGNED((s32)(more & 0xF) + 21, more >> 4);
        break;
    case 21:
        more = ReadTop(bits, 6);
        value = SIGNED((s32)(more & 0x1F) + 37, more >> 5);
        break;
    case 22:
        more = ReadTop(bits, 10);
        value = SIGNED((s32)(more & 0x1FF) + 69, more >> 9);
        break;
    case 23:                        /* zeros, then 1 or -1 */
    case 24:
    case 25:
    case 26:
    case 27:
        more = ReadTop(bits, 1);
        at += token - 22;
        value = SIGNED(1, more);
        break;
    case 28:
        more = ReadTop(bits, 3);
        at += (more & 3) + 6;
        value = SIGNED(1, more >> 2);
        break;
    case 29:
        more = ReadTop(bits, 4);
        at += (more & 7) + 10;
        value = SIGNED(1, more >> 3);
        break;
    case 30:                        /* zeros, then 2 or 3 */
        more = ReadTop(bits, 2);
        at += 1;
        value = SIGNED((s32)(more & 1) + 2, more >> 1);
        break;
    case 31:
        more = ReadTop(bits, 3);
        at += (more & 1) + 2;
        value = SIGNED((s32)(more >> 1 & 1) + 2, more >> 2);
        break;
    }
    if (token >= 9 && token <= 31) {
        values[self->mZigzag[at]] = value;
    }
    at++;
    if (at >= 64) {
        self->mUnfinished--;
    }
    self->mFilled[block] = at;
}

#define BITS_TO_TOP()                                                \
    if (self->mBits.mLeft != 0) {                                    \
        self->mBits.mWord <<= 32 - self->mBits.mLeft;                \
    } else {                                                         \
        self->mBits.mWord = 0;                                       \
    }

#define BITS_TO_BOTTOM()                                             \
    if (self->mBits.mLeft != 0) {                                    \
        self->mBits.mWord >>= 32 - self->mBits.mLeft;                \
    } else {                                                         \
        self->mBits.mWord = 0;                                       \
    }

/* First every block's first coefficient, then the second of all that go on, and so forth. */
void Vp3ReadTokens(Vp3* self) {
    s32 block;
    Vp3Link* before2;
    Vp3Link* link2;
    s16* values;
    s32 n;
    u8 grayTree2, colorTree2;
    Vp3Link* link;
    u8 tree2, colorTree3, tree;
    s32 i;
    s32* coded;
    Vp3Link first;
    u8 colorTree;
    Vp3Link* before;

    if (self->mSkip != 0) {
        return;
    }
    memset(self->mFilled, 0, self->mBlocks);
    self->mUnfinished = self->mCodedCount;
    tree = Vp3ReadBits(&self->mBits, 4);
    colorTree = Vp3ReadBits(&self->mBits, 4);
    coded = self->mCoded;
    for (i = 0; i < self->mCodedCount - 1; i++) {
        self->mLinks[i].mBlock = coded[i];
        self->mLinks[i].mNext = &self->mLinks[i + 1];
    }
    self->mLinks[i].mBlock = coded[i];
    self->mLinks[i].mNext = NULL;
    first.mBlock = 0;
    first.mNext = self->mLinks;
    before = &first;
    link = self->mLinks;
    BITS_TO_TOP();
    self->mEmptyRun = 0;
    while (link != NULL) {
        block = link->mBlock;
        values = self->mValues[block];
        link = link->mNext;
        memset(values, 0, sizeof(self->mValues[0]));
        if (self->mEmptyRun != 0) {
            self->mFilled[block] = 1;
            self->mEmptyRun--;
            self->mUnfinished--;
            before->mNext = link;
        } else {
            self->mStays = 1;
            if (block >= (s32)self->mGrayBlocks) {
                tree = colorTree;
            }
            ReadToken(self, &self->mBits, values, self->mTrees[tree], block);
            if (self->mFilled[block] >= 64) {
                self->mFilled[block] = 1;
                self->mStays = 0;
                if (before != NULL) {
                    before->mNext = link;
                }
            }
            if (self->mStays) {
                before = before->mNext;
            }
        }
    }
    BITS_TO_BOTTOM();
    grayTree2 = Vp3ReadBits(&self->mBits, 4) + 16;
    colorTree2 = Vp3ReadBits(&self->mBits, 4) + 16;
    BITS_TO_TOP();
    n = 1;
    do {
        tree2 = grayTree2;
        colorTree3 = colorTree2;
        if (n > 27) {
            tree2 += 48;
            colorTree3 += 48;
        } else if (n > 14) {
            tree2 += 32;
            colorTree3 += 32;
        } else if (n > 5) {
            tree2 += 16;
            colorTree3 += 16;
        }
        before2 = &first;
        link2 = first.mNext;
        while (link2 != NULL) {
            block = link2->mBlock;
            link2 = link2->mNext;
            if (self->mFilled[block] <= n) {
                if (self->mEmptyRun != 0) {
                    self->mFilled[block] = n + 1;
                    self->mEmptyRun--;
                    self->mUnfinished--;
                    before2->mNext = link2;
                } else {
                    self->mStays = 1;
                    if (block >= (s32)self->mGrayBlocks) {
                        tree2 = colorTree3;
                    }
                    ReadToken(self, &self->mBits, self->mValues[block], self->mTrees[tree2], block);
                    if (self->mFilled[block] >= 64) {
                        self->mFilled[block] = n + 1;
                        self->mStays = 0;
                        if (before2 != NULL) {
                            before2->mNext = link2;
                        }
                    }
                    if (self->mStays) {
                        before2 = before2->mNext;
                    }
                }
            } else {
                before2 = before2->mNext;
            }
        }
        n++;
    } while (n < 64 && self->mUnfinished != 0);
}
