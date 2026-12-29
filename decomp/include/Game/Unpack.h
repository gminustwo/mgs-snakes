#ifndef GAME_UNPACK_H
#define GAME_UNPACK_H

#include "types.h"

/* zlib as the game calls it: its z_stream, without functions for memory. The rest of zlib is in Lib/Zlib.h. */
typedef struct Unpack {
    u8* mFrom;                      /* 0x00 */
    u32 mFromLeft;                  /* 0x04 */
    u32 mFromDone;                  /* 0x08 */
    u8* mTo;                        /* 0x0C */
    u32 mToLeft;                    /* 0x10 */
    u32 mToDone;                    /* 0x14 */
    const char* mMessage;           /* 0x18 */
    void* mState;                   /* 0x1C */
    u32 mCheck;                     /* 0x20  zlib's adler: the checksum so far */
    u8 x24_[4];
    void* mData;                    /* 0x28  its memory; goes on to what is still free of it */
} Unpack;
CHECK_SIZEOF(Unpack, 0x2C);

enum { kUnpackOk = 0, kUnpackDone = 1, kUnpackNoRoom = -5 };
enum { kUnpackFinish = 4 };                                         /* flush: all of it at once */
enum { kUnpackMemory = 0xB258 };

s32 inflateInit_(Unpack* unpack, const char* version, s32 size);    /* 7F2F21E4 */
s32 inflate(Unpack* unpack, s32 flush);                             /* 7F2F2210 */
s32 inflateEnd(Unpack* unpack);                                      /* 7F2F2064 */

#endif
