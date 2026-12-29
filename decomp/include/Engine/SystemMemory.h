#ifndef ENGINE_SYSTEMMEMORY_H
#define ENGINE_SYSTEMMEMORY_H

#include "types.h"

typedef void* (*MemoryGet)(u32 size, s32 mustWork, const char* file, s32 line);
typedef void (*MemoryFree)(void* memory, const char* file, s32 line);

/* From the library's heap: what the game's memory at the start of a frame is made with, and what others get until somebody sets better. */
void* GetFromHeap(u32 size);                                                    /* 8004DCEC */
void FreeToHeap(void* memory);                                                  /* 8004DD1C */
void* GetFromHeapToo(u32 size, s32 mustWork, const char* file, s32 line);       /* 8004DE14 */
void FreeToHeapToo(void* memory, const char* file, s32 line);                   /* 8004DE44 */

/* Both return the one before. */
MemoryGet fn_8004DDEC(MemoryGet get);
MemoryFree fn_8004DE00(MemoryFree release);

#endif
