#include "Runtime/Memory.h"
#include "Sdk/OS.h"

/* Where malloc gets its blocks: the console's heaps. */

static inline void MakeDefaultHeap(void) {
    void* low;
    void* high;
    OSReport("GCN_Mem_Alloc.c : InitDefaultHeap. No Heap Available\n");
    OSReport("Metrowerks CW runtime library initializing default heap\n");
    low = OSGetArenaLo();
    high = OSGetArenaHi();
    low = OSInitAlloc(low, high, 1);
    OSSetArenaLo(low);
    low = (void*)(((u32)low + 31) & ~31);
    high = (void*)((u32)high & ~31);
    OSSetCurrentHeap(OSCreateHeap(low, high));
    OSSetArenaLo(low = high);
}

void* SystemAlloc(u32 size) {
    if (gOSCurrentHeap == -1) MakeDefaultHeap();
    return OSAllocFromHeap(gOSCurrentHeap, size);
}

void SystemFree(void* memory) {
    if (gOSCurrentHeap == -1) MakeDefaultHeap();
    OSFreeToHeap(gOSCurrentHeap, memory);
}
