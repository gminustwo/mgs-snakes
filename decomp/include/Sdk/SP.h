#ifndef SDK_SP_H
#define SDK_SP_H

#include "Sdk/AM.h"
#include "Sdk/AX.h"

/* Banks of sounds: a table (.spt) in main memory with an entry for each sound, and their samples (.spd) in the sound memory. */

typedef struct SPAdpcm {
    u16 mWords[23];                 /* what the voice needs to decode it: AXAdpcm and AXAdpcmLoop */
} SPAdpcm;
CHECK_SIZEOF(SPAdpcm, 0x2E);

/* the format, and whether it repeats */
enum { kSpAdpcm, kSpAdpcmLoop, kSpPcm16, kSpPcm16Loop, kSpPcm8, kSpPcm8Loop };

typedef struct SPEntry {
    s32 mKind;                      /* 0x00  kSpAdpcm and so on */
    u32 mRate;                      /* 0x04  samples a second */
    u32 mLoopStart;                 /* 0x08 */
    u32 mLoopEnd;                   /* 0x0C  0: it does not repeat */
    u32 mEnd;                       /* 0x10 */
    u32 mStart;                     /* 0x14 */
    SPAdpcm* mAdpcm;                /* 0x18  NULL: it isn't ADPCM */
} SPEntry;
CHECK_SIZEOF(SPEntry, 0x1C);

typedef struct SPTable {
    u32 mCount;
    SPEntry mEntries[1];            /* and then the SPAdpcm of those that have one */
} SPTable;

void SPInitSoundTable(SPTable* table, u32 memory, u32 zeros);       /* 8002D41C  makes addresses of the offsets in it */
SPEntry* SPGetSoundEntry(SPTable* table, u32 index);                /* 8002D5BC  or NULL */
void SPPrepareSound(SPEntry* entry, AXVoice* voice, u32 rate);      /* 8002D5E4  tells the voice where it is */
void SPPrepareEnd(SPEntry* entry, AXVoice* voice);                  /* 8002DC28  it does not repeat any more */

#endif
