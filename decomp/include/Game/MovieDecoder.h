#ifndef GAME_MOVIEDECODER_H
#define GAME_MOVIEDECODER_H

#include "types.h"

/* The decoders that a movie (Game/mpegGCN.c) can choose from, and the memory they share. */

struct MovieDecoder;

/* One kind of decoder. */
typedef struct MovieCodec {
    const char* mName;              /* 0x00 */
    s32 x04_;
    s32 mKind;                      /* 0x08 */
    s32 mWorkSize;                  /* 0x0C  0: needs none of its own */
    s32 (*mOpen)(struct MovieDecoder* self);        /* 0x10  below 0: it failed */
    void* x14_;
    s32 (*mClose)(struct MovieDecoder* self);       /* 0x18 */
    s32 (*mDecode)(struct MovieDecoder* self, u8* to, s32 isPlain, u8* from, s32 size);     /* 0x1C  how many bytes it took */
    void* x20_;
    struct MovieCodec* mNext;       /* 0x24 */
} MovieCodec;
CHECK_SIZEOF(MovieCodec, 0x28);

/* A movie's decoder. */
typedef struct MovieDecoder {
    u8 x00_[0x1C];
    s32 x1c_;                       /* 0x1C */
    s32 mWidth, mHeight;            /* 0x20 */
    u8 x28_[0x24];
    s32 mFrame;                     /* 0x4C  pictures so far */
    u8 x50_[0x40];
    MovieCodec* mCodec;             /* 0x90 */
    void* mWork;                    /* 0x94 */
    u8 x98_[0x64];
    s32 xfc_;                       /* 0xFC */
    s32 mKind;                      /* 0x100  which decoder it needs */
    s32 x104_;                      /* 0x104 */
    u8 x108_[0x168];
} MovieDecoder;
CHECK_SIZEOF(MovieDecoder, 0x270);

extern MovieCodec gVp3Codec;                                /* 7F4968E8 */

void MovieCodecAdd(MovieCodec* codec);                      /* 7F41BEF8 */
s32 MovieDecoderOpen(MovieDecoder* self, MovieCodec* codec);        /* 7F41BF28  below 0: it failed */
s32 MovieDecoderDecode(MovieDecoder* self, u8* to, s32 isPlain, u8* from, s32 size);        /* 7F41BFC4  how many bytes it took, below 0: it failed */
s32 MovieDecoderClose(MovieDecoder* self);                  /* 7F41C008 */
MovieCodec* MovieCodecFind(s32 kind);                       /* 7F41C05C  NULL: there is none */

/* Game/MovieMemory.c */
void MovieMemoryInit(void** memory, s32* sizes, s32 count); /* 7F41C348  at most 3 pieces */
void* MovieAlloc(u32 size);                                 /* 7F41C3C4  NULL: no piece has that much */
void MovieFree(void* at);                                   /* 7F41C458 */

#endif
