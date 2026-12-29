#ifndef ENGINE_THREAD_H
#define ENGINE_THREAD_H

#include "types.h"

/* The PlayStation 2's threads and semaphores, made with the console's. */

typedef struct SemaphoreSetup {
    s32 mCount;                     /* 0x00  not used here */
    s32 mMost;                      /* 0x04 */
    s32 mFirst;                     /* 0x08  the count it begins with */
    s32 mWaiting, mAttributes, mOption;         /* 0x0C  names as the PlayStation 2 has them: a guess */
} SemaphoreSetup;
CHECK_SIZEOF(SemaphoreSetup, 0x18);

s32 fn_8000D660(SemaphoreSetup* setup);         /* a new semaphore's number */
void fn_8000D6C0(s32 semaphore);                /* its end */
void fn_8000D704(s32 semaphore);                /* signals */
void fn_8000D754(s32 semaphore);                /* waits */
s32 fn_8000D96C(const char* name, void (*run)(s32 r3, void* data), s32 priority, void* stack, s32 stackSize, void* data);   /* starts a thread */
s32 fn_8000D778(s32 thread, s32 r4);            /* whether it is there still; r4 isn't used */
s32 fn_8000D7A4(void);                          /* this thread's number */
void fn_8000D478(void);                         /* sleeps */
void fn_8000D4C0(s32 thread);                   /* wakes it up */

s32 fn_80006644(void* from, void* to);          /* the cache forgets this memory: the disk is going to write to it (a guess); 0 */

void fn_8000DA28(const char* name, void (*run)(s32 r3, void* data), s32 priority, void* stack, s32 stackSize, void* data);  /* the same without its number */

#endif
