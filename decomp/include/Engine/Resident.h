#ifndef ENGINE_RESIDENT_H
#define ENGINE_RESIDENT_H

#include "types.h"

/* Files that stay in memory from stage to stage. They are put before one another, from the end of their place downward. The second
   place is in the console's sound memory, seen through the virtual memory (Engine/MemoryMap.h). */

void ResidentClear(void);                               /* 7F3CA528 */
void ResidentMark(void);                                /* 7F3CA574  what is there now stays for good */
void ResidentBack(void);                                /* 7F3CA588  the others go */
void* ResidentAlloc(s32 size, s32 id);                  /* 7F3CA5D4 */
void* ResidentAllocAligned(s32 size, s32 id, u32 align);    /* 7F3CA604 */
void ResidentLoad(void);                                /* 7F3CA640  LoadFile for all of them */
void* ResidentShare(s32 which, s32 size, s32 user);     /* 7F3CA6A4  a piece used by several, made for the first; which: 0 or not */

void ResidentFarClear(void);                            /* 7F3CC1B0 */
void ResidentFarMark(void);                             /* 7F3CC1C4 */
void ResidentFarBack(void);                             /* 7F3CC1D8 */
void* ResidentFarAllocAligned(s32 size, s32 id, u32 align); /* 7F3CC1EC */
void ResidentFarLoad(void);                             /* 7F3CC228 */

typedef struct ResidentFile {
    s32 mSize;                                          /* 0x0  up to the next one */
    s32 mId;                                            /* 0x4  0: no file */
    u8 x8_[8];
} ResidentFile;
CHECK_SIZEOF(ResidentFile, 0x10);

#endif
