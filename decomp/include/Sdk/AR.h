#ifndef SDK_AR_H
#define SDK_AR_H

#include "types.h"

/* The console's 16 MB of sound memory (ARAM), reached only by copying. */

enum { kArToSoundMemory, kArToMainMemory };

typedef void (*ARCallback)(void);

ARCallback ARRegisterDMACallback(ARCallback callback);      /* returns the one before */
u32 ARGetDMAStatus(void);                       /* not 0 while a copy runs */
u32 ARInit(u32* blockLengths, u32 blocks);      /* blockLengths: room to note the length of so many blocks; returns the first free byte */
u32 ARAlloc(u32 length);                        /* of the sound memory, in 32 bytes; never given back */
u32 ARGetBaseAddress(void);                     /* the first byte the sound processor's own programs leave free */
void ARClearInterrupt(void);
u16 ARGetInterruptStatus(void);
void ARStartDMA(u32 type, u32 mainMemory, u32 soundMemory, u32 length);

/* The queue in front of it: requests of high priority first, those of low priority in pieces between them. */
enum { kArqLow, kArqHigh };

struct ARQRequest;
typedef void (*ARQCallback)(struct ARQRequest* request);

typedef struct ARQRequest {
    struct ARQRequest* mNext;
    u32 mOwner;
    u32 mType;
    u32 mPriority;          /* never written */
    u32 mSource;
    u32 mDest;
    u32 mLength;
    ARQCallback mCallback;
} ARQRequest;
CHECK_SIZEOF(ARQRequest, 0x20);

void ARQInit(void);
void ARQPostRequest(ARQRequest* request, u32 owner, u32 type, u32 priority, u32 source, u32 dest, u32 length, ARQCallback callback);

#endif
