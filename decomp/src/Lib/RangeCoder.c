#include "Engine/Memory.h"
#include "Lib/RangeCoder.h"
#include "Lib/WavePicture.h"

#define TOP 0x80000000              /* where the range begins */
#define BOTTOM 0x800000             /* it is made larger when it is no more than this */

static u32 sStep;
s32 gCoderBits;
s32 gCoderZeros;

static void CoderReadFirst(RangeCoder* self, u8* from);
static void CoderPutChance(RangeCoder* self, u32 zeros, u32 all, u32 bit);
static u32 CoderGetChance(RangeCoder* self, u32 zeros, u32 all);
static void CoderWriteFirst(RangeCoder* self, u8* to);

s32 CoderFlush(RangeCoder* self) {
    s32 size = CoderFinish(self);
    u8* start = self->mStart;

    CoderBeginWrite(self, start + size);
    self->mStart = start;
    return size;
}

static void CoderWriteBytes(RangeCoder* self, u32 low, u32 range) {
    u32 byte, carry;

    while (range <= BOTTOM) {
        byte = low >> 23;
        if (byte == 0xFF) {
            self->mWaiting++;
        } else {
            carry = low >> 31;
            *self->mAt++ = self->mByte + carry;
            if (self->mWaiting != 0) {
                *self->mAt++ = carry + 0xFF;
                while (--self->mWaiting != 0) {
                    *self->mAt++ = carry + 0xFF;
                }
            }
            self->mByte = byte;
        }
        low = low << 8 & 0x7FFFFF00;
        range <<= 8;
    }
    self->mLow = low;
    self->mRange = range;
}

static void CoderReadBytes(RangeCoder* self, u32* low, u32* range) {
    u32 r = self->mRange;
    u32 l = self->mLow;

    while (r <= BOTTOM) {
        l = (l << 8) + (self->mByte << 7 & 0x80);
        self->mByte = *self->mAt++;
        l += self->mByte >> 1;
        r <<= 8;
    }
    *range = r;
    *low = l;
}

RangeCoder* NewRangeCoder(void) {
    RangeCoder* self = AllocClear(sizeof(RangeCoder));

    if (self == NULL) {
        return NULL;
    }
    self->x00_ = 0x4000;
    self->mMostStep = 0x3E00;
    return self;
}

void RangeCoderFree(RangeCoder* self) {
    if (self != NULL) {
        GV_FreeMemory(self);
    }
}

void CoderBeginRead(RangeCoder* self, u8* from) {
    self->mStart = self->mAt = from;
    CoderReadFirst(self, from);
}

/* The first byte is the 0 that writing begins with. */
static void CoderReadFirst(RangeCoder* self, u8* from) {
    self->mAt = from + 1;
    self->mLow = (self->mByte = *self->mAt++) >> 1;
    self->mRange = 0x80;
}

u32 CoderLook(RangeCoder* self, u32 all) {
    u32 range, low, number;

    CoderReadBytes(self, &low, &range);
    sStep = range / all;
    number = low / sStep;
    self->mRange = range;
    self->mLow = low;
    return number >= all ? all - 1 : number;
}

void CoderTake(RangeCoder* self, u32 from, u32 to, u32 all) {
    sStep = self->mRange / all;
    self->mLow -= sStep * from;
    self->mRange = sStep * (to - from);
}

s32 CoderBytesWritten(RangeCoder* self) {
    s32 size = self->mAt - self->mStart;

    size = self->mWaiting + size;
    return size + 1;
}

s32 CoderBytesRead(RangeCoder* self) {
    return self->mAt - self->mStart - 4;
}

void CoderSkip(RangeCoder* self, s32 bytes) {
    u8* start = self->mStart;

    CoderBeginRead(self, start + bytes);
    self->mStart = start;
}

/* Two neighbors that are alike say what to expect: it writes whether the bit is not 0 as they are, or the same as theirs. */
void CoderPutLikelyBit(RangeCoder* self, u32 bit, u32 left, u32 above) {
    if (above == left) {
        if (above == 0) {
            bit = !bit;
        }
        CoderPutChance(self, gCoderZeros, gCoderBits, bit);
        gCoderBits += 5;
        if (bit == 0) {
            gCoderZeros += 5;
        }
        if (gCoderBits > 1000) {
            gCoderBits >>= 1;
            gCoderZeros >>= 1;
            gCoderBits += 2;
            gCoderZeros += 1;
        }
    } else {
        CoderPutBit(self, bit);
    }
}

u32 CoderGetLikelyBit(RangeCoder* self, u32 left, u32 above) {
    u32 bit;

    if (above == left) {
        bit = CoderGetChance(self, gCoderZeros, gCoderBits);
        gCoderBits += 5;
        if (bit == 0) {
            gCoderZeros += 5;
        }
        if (gCoderBits > 1000) {
            gCoderBits >>= 1;
            gCoderZeros >>= 1;
            gCoderBits += 2;
            gCoderZeros += 1;
        }
        if (bit != 0) {
            return above;
        }
        return above == 0;
    }
    return CoderGetBit(self);
}

static void CoderPutChance(RangeCoder* self, u32 zeros, u32 all, u32 bit) {
    u32 low = self->mLow;
    u32 range = self->mRange;
    u32 part = zeros * (range / all);

    if (bit != 0) {
        low += part;
        range -= part;
    } else {
        range = part;
    }
    CoderWriteBytes(self, low, range);
}

static u32 CoderGetChance(RangeCoder* self, u32 zeros, u32 all) {
    u32 range, low, part, bit;

    CoderReadBytes(self, &low, &range);
    part = zeros * (range / all);
    if (low >= part) {
        low -= part;
        range -= part;
        bit = 1;
    } else {
        bit = 0;
        range = part;
    }
    self->mRange = range;
    self->mLow = low;
    return bit;
}

void CoderPutBit(RangeCoder* self, u32 bit) {
    u32 low = self->mLow;
    u32 range = self->mRange;
    u32 half;

    if (bit != 0) {
        half = range >> 1;
        low += half;
        range -= half;
    } else {
        range >>= 1;
    }
    CoderWriteBytes(self, low, range);
}

s16 CoderGetBit(RangeCoder* self) {
    u32 range, low, half;
    s16 bit;

    CoderReadBytes(self, &low, &range);
    half = range >> 1;
    if (low >= half) {
        low -= half;
        range -= half;
        bit = 1;
    } else {
        bit = 0;
        range = half;
    }
    self->mRange = range;
    self->mLow = low;
    return bit;
}

void CoderPutLength(u32 length, RangeCoder* self, u32 step, u32 factor) {
    u32 size = step;

    while (length >= size) {
        CoderPutBit(self, 1);
        length -= size;
        size *= factor;
        if (size > self->mMostStep) {
            size = self->mMostStep;
        }
    }
    CoderPutBit(self, 0);
    CoderPut(self, length, length + 1, size);
}

s32 CoderGetLength(RangeCoder* self, u32 step, u32 factor) {
    u32 size = step;
    s32 length = 0;
    u32 rest;

    for (;;) {
        if (CoderGetBit(self) == 0) {
            rest = CoderLook(self, size);
            CoderTake(self, rest, rest + 1, size);
            return length + rest;
        }
        length += size;
        size *= factor;
        if (size > self->mMostStep) {
            size = self->mMostStep;
        }
    }
}

void CoderBeginWrite(RangeCoder* self, u8* to) {
    self->mStart = to;
    CoderWriteFirst(self, to);
}

static void CoderWriteFirst(RangeCoder* self, u8* to) {
    self->mLow = 0;
    self->mRange = TOP;
    self->mWaiting = 0;
    self->mByte = 0;
    self->mAt = to;
}

s32 CoderFinish(RangeCoder* self) {
    u32 bit, mask;

    self->mLow += self->mRange - 1;
    if (self->mLow & 0x80000000) {
        *self->mAt++ = self->mByte + 1;
        while (self->mWaiting-- != 0) {
            *self->mAt++ = 0;
        }
    } else {
        *self->mAt++ = self->mByte;
        while (self->mWaiting-- != 0) {
            *self->mAt++ = 0xFF;
        }
    }
    if (self->mRange >= 0x80000000) {
        bit = 0x80000000;
    } else {
        bit = 1;
        while (bit <= self->mRange) {
            bit <<= 1;
        }
        bit >>= 1;
    }
    bit >>= 1;
    mask = 0;
    while (bit != 0) {
        mask |= bit;
        bit >>= 1;
    }
    self->mLow &= ~mask;
    self->mLow &= 0x7FFFFFFF;
    while (self->mLow != 0) {
        *self->mAt++ = self->mLow >> 23;
        self->mLow <<= 8;
        self->mLow &= 0x7FFFFFFF;
    }
    self->mAt[0] = 0;
    self->mAt[1] = 0;
    self->mAt[2] = 0;
    self->mAt[3] = 0;
    self->mAt[4] = 0;
    self->mAt[5] = 0;
    return self->mAt - self->mStart;
}

void CoderPut(RangeCoder* self, u32 from, u32 to, u32 all) {
    u32 low = self->mLow;
    u32 range = self->mRange;
    u32 step = range / all;

    low += step * from;
    range = step * (to - from);
    CoderWriteBytes(self, low, range);
}
