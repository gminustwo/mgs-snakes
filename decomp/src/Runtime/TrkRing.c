#include "Runtime/String.h"
#include "Runtime/Trk.h"

u32 TrkRingUsed(TrkRing* ring) {
    return ring->mUsed;
}

void TrkRingInit(TrkRing* ring, u8* data, u32 size) {
    ring->mStart = data;
    ring->mSize = size;
    ring->mRead = ring->mStart;
    ring->mWrite = ring->mStart;
    ring->mUsed = 0;
    ring->mFree = ring->mSize;
    TrkInitCritical(&ring->mLock);
}

s32 TrkRingWrite(TrkRing* ring, const void* data, u32 size) {
    u32 rest;
    if (size > ring->mFree) return -1;
    TrkEnter(&ring->mLock);
    rest = ring->mSize - (ring->mWrite - ring->mStart);
    if (rest >= size) {
        memcpy(ring->mWrite, data, size);
        ring->mWrite += size;
    } else {
        memcpy(ring->mWrite, data, rest);
        memcpy(ring->mStart, (const u8*)data + rest, size - rest);
        ring->mWrite = ring->mStart + size - rest;
    }
    if (ring->mSize == ring->mWrite - ring->mStart) ring->mWrite = ring->mStart;
    ring->mFree -= size;
    ring->mUsed += size;
    TrkLeave(&ring->mLock);
    return 0;
}

s32 TrkRingRead(TrkRing* ring, void* data, u32 size) {
    u32 rest;
    if (size > ring->mUsed) return -1;
    TrkEnter(&ring->mLock);
    rest = ring->mSize - (ring->mRead - ring->mStart);
    if (size < rest) {
        memcpy(data, ring->mRead, size);
        ring->mRead += size;
    } else {
        memcpy(data, ring->mRead, rest);
        memcpy((u8*)data + rest, ring->mStart, size - rest);
        ring->mRead = ring->mStart + size - rest;
    }
    if (ring->mSize == ring->mRead - ring->mStart) ring->mRead = ring->mStart;
    ring->mFree += size;
    ring->mUsed -= size;
    TrkLeave(&ring->mLock);
    return 0;
}
