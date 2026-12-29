#ifndef ENGINE_MEMORYMAP_H
#define ENGINE_MEMORYMAP_H

#include "types.h"

/* How the memory is divided. */

extern u8* gMemoryStart;            /* 805ACBE8  NULL: MemoryMapInit wasn't called yet */
extern u8* gStageHeapStart;         /* 805ACBF0 */
extern u8* gResidentFarEnd;         /* 805ACBF4 */
extern u8* gVirtualStart;           /* 805ACBFC */
extern u8* gResidentEnd;            /* 805ACC04 */
extern u8* gMainHeapEnd;            /* 805ACC14 */
extern u8* gMainHeapStart;          /* 805ACC18 */
extern s32 gMemorySize;             /* 805ACC1C */
extern s32 gMainHeapSize;           /* 805ACC20 */

void MemoryMapInit(void);           /* 7F3CC080 */

#endif
