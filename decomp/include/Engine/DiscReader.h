#ifndef ENGINE_DISCREADER_H
#define ENGINE_DISCREADER_H

#include "types.h"

/* Reads files of the disc in a thread of its own, one at a time. A place on the disc is a file's handle (its number << 24) plus the
 * sector within it. */

enum { kDiscSector = 2048 };

/* The read under way. */
typedef struct DiscRequest {
    s32 mWhere;                     /* 0x00 */
    u8* mTo;                        /* 0x04 */
    s32 mDone;                      /* 0x08  bytes */
    s32 mPiece;                     /* 0x0C  > 0: this much first, with a call of its own when it is there */
    s32 mSize;                      /* 0x10 */
} DiscRequest;

typedef void (*DiscCallback)(DiscRequest* request);

enum {
    kDiscIdle = 0,
    kDiscStuck = 0x10000,           /* a read could not be started */
    kDiscReading = 0x40000,
    kDiscAsked = 0x80000
};

/* The files to open, up to one without a name. */
typedef struct DiscName {
    const char* mName;              /* 0x0 */
    s32 mHandle;                    /* 0x4 */
    s32 mKind;                      /* 0x8 */
} DiscName;

void DiscReaderStart(void);
void DiscOpenAll(DiscName* names);
s32 DiscOpen(const char* path);                                             /* a handle, -1: not found */
s32 DiscClose(s32 handle);
s32 DiscStatus(void);                                                       /* kDiscIdle.. */
void DiscRead(void* to, s32 where, s32 size);
void DiscReadPieces(void* to, s32 where, s32 size, DiscCallback callback, s32 piece);
void fn_7F00A88C(void);

#endif
