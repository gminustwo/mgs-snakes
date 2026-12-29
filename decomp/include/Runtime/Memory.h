#ifndef RUNTIME_MEMORY_H
#define RUNTIME_MEMORY_H

#include "types.h"

/* Where malloc gets its memory (MemoryFromOS.c). */
void* SystemAlloc(u32 size);                /* 8000E434 */
void SystemFree(void* memory);              /* 8000E37C */

#endif
