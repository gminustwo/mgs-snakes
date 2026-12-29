#ifndef SOUND_STREAMMEMORY_H
#define SOUND_STREAMMEMORY_H

#include "types.h"

/* The heap of the streams and of the Vorbis decoder (sd_mem.c, the name from its messages): blocks in one list by address. `file` and
   `line` say who asks; nothing keeps them. `owner` is a number that whole groups of blocks are freed by: 1 the streams, 2 the decoder. */
void SoundHeapInit(void* memory, u32 size, const char* file, s32 line);
void* SoundAlloc(u32 size, const char* file, s32 line, u8 owner);
void* SoundAllocClear(u32 count, u32 size, const char* file, s32 line, u8 owner);
void* SoundRealloc(void* old, u32 size, const char* file, s32 line, u8 owner);
void SoundFree(void* block, const char* file, s32 line);
void SoundFreeOwned(u8 owner);

/* Short-lived memory in place of alloca: one block, taken from the start on; ScratchRelease goes back to an address it gave. */
void ScratchInit(u32 size);
void ScratchEnd(void);
s32 ScratchIsOpen(void);
void* ScratchAlloc(u32 size);
void ScratchRelease(void* to);

#endif
