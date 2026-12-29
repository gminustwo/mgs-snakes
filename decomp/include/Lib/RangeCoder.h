#ifndef LIB_RANGECODER_H
#define LIB_RANGECODER_H

#include "types.h"

/* Packs numbers into fewer bits the more likely they are (a range coder that works byte by byte, with carries). The photos use it. */

typedef struct RangeCoder {
    u32 x00_;                       /* 0x00  0x4000 */
    u32 mMostStep;                  /* 0x04  0x3E00: a step of CoderPutLength doesn't get longer */
    u8* mStart;                     /* 0x08 */
    u8* mAt;                        /* 0x0C */
    u32 mLow;                       /* 0x10 */
    u32 mRange;                     /* 0x14 */
    u32 mWaiting;                   /* 0x18  bytes of 0xFF that a carry could still change */
    u32 mByte;                      /* 0x1C  writing: the byte before those. Reading: the last one read */
} RangeCoder;
CHECK_SIZEOF(RangeCoder, 0x20);

/* How often a bit was what CoderPutLikelyBit expected: these are of all, halved when there are over 1000. */
extern s32 gCoderBits;              /* 805B174C */
extern s32 gCoderZeros;             /* 805B1750  those that were 0 */

RangeCoder* NewRangeCoder(void);                            /* 7F426338 */
void RangeCoderFree(RangeCoder* self);                      /* 7F42637C */

/* writing */
void CoderBeginWrite(RangeCoder* self, u8* to);             /* 7F4269B0 */
s32 CoderFinish(RangeCoder* self);                          /* 7F4269F4  how many bytes it wrote */
s32 CoderFlush(RangeCoder* self);                           /* 7F4261E4  how many bytes it wrote; goes on behind them */
s32 CoderBytesWritten(RangeCoder* self);                    /* 7F4264A4  with those that wait */
void CoderPut(RangeCoder* self, u32 from, u32 to, u32 all); /* 7F426B80  something that takes from..to of all */
void CoderPutBit(RangeCoder* self, u32 bit);                /* 7F4267B0  0 and 1 are as likely */
void CoderPutLikelyBit(RangeCoder* self, u32 bit, u32 left, u32 above);   /* 7F426514  likely when its neighbors are alike */
void CoderPutLength(u32 length, RangeCoder* self, u32 step, u32 factor);   /* 7F42686C */

/* reading */
void CoderBeginRead(RangeCoder* self, u8* from);            /* 7F4263A4 */
void CoderSkip(RangeCoder* self, s32 bytes);                /* 7F4264D4  begins anew that far from the start */
s32 CoderBytesRead(RangeCoder* self);                       /* 7F4264C0 */
u32 CoderLook(RangeCoder* self, u32 all);                   /* 7F4263FC  a number below all; then CoderTake */
void CoderTake(RangeCoder* self, u32 from, u32 to, u32 all);    /* 7F426470 */
s16 CoderGetBit(RangeCoder* self);                          /* 7F4267F4 */
u32 CoderGetLikelyBit(RangeCoder* self, u32 left, u32 above);  /* 7F4265F0 */
s32 CoderGetLength(RangeCoder* self, u32 step, u32 factor); /* 7F426908 */

#endif
