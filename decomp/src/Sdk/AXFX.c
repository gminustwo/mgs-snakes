#include "Sdk/AXFX.h"
#include "Sdk/OS.h"

/* Where the effects get their memory. */

static void* AllocFromHeap(u32 size) { return OSAllocFromHeap(gOSCurrentHeap, size); }

static void FreeToHeap(void* memory) { OSFreeToHeap(gOSCurrentHeap, memory); }

void* (*gAXFXAlloc)(u32 size) = AllocFromHeap;
void (*gAXFXFree)(void* memory) = FreeToHeap;
