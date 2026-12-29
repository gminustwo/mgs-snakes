#include "Engine/SystemMemory.h"
#include "Sdk/OS.h"

/* Memory for the libraries and the loader, from the library's heap or from whoever set two functions of his own. */

static MemoryGet sGet;
static MemoryFree sFree;

void* GetFromHeap(u32 size) {
    return OSAllocFromHeap(gOSCurrentHeap, size);
}

void FreeToHeap(void* memory) {
    OSFreeToHeap(gOSCurrentHeap, memory);
}

void* fn_8004DD4C(u32 size, s32 mustWork, const char* file, s32 line) {
    void* memory = NULL;

    if (sGet != NULL) memory = sGet(size, mustWork, file, line);
    if (memory == NULL && mustWork) OSDumpHeap(gOSCurrentHeap);
    return memory;
}

void fn_8004DDC0(void* memory, const char* file, s32 line) {
    sFree(memory, file, line);
}

/* Both return the one before. */
MemoryGet fn_8004DDEC(MemoryGet get) {
    MemoryGet before = sGet;

    sGet = get;
    return before;
}

MemoryFree fn_8004DE00(MemoryFree release) {
    MemoryFree before = sFree;

    sFree = release;
    return before;
}

void* GetFromHeapToo(u32 size, s32 mustWork, const char* file, s32 line) {
    return OSAllocFromHeap(gOSCurrentHeap, size);
}

void FreeToHeapToo(void* memory, const char* file, s32 line) {
    OSFreeToHeap(gOSCurrentHeap, memory);
}
