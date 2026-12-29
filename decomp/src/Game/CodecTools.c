#include "Engine/Actor.h"
#include "Engine/Memory.h"
#include "Game/CodecTools.h"

/* The codec's memory. What it takes is counted. */

static s32 sUsed;                   /* 805730F0 */

s32 CodecMemoryStart(void) {
    sUsed = 0;
    return 0;
}

void fn_7F1935B8(void) {
}

s32 fn_7F1935BC(void) {
    return 0;
}

s32 CodecMemoryTake(void) {
    s32 used = sUsed;

    sUsed = 0;
    return used;
}

s32 CodecMemoryUsed(void) {
    return sUsed;
}

void* CodecActorNew(s32 list, s32 size, s32 order) {
    return ActorNew(list, 0x2000, size, order);
}

void* CodecAlloc(s32 size) {
    sUsed += size;
    return GV_AllocMemory(size);
}

void CodecFree(void* p) {
    GV_FreeMemory(p);
}

void CodecFreeLater(void* p) {
    MemoryFreeLater(p);
}
