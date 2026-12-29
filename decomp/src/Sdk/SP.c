#include "Sdk/SP.h"

#include "Runtime/Convert.h"
#include "Sdk/OS.h"

/* Offsets count samples: two in a byte of ADPCM, half a one of 16 bits. A sound that does not repeat goes on in the silence. */
void SPInitSoundTable(SPTable* table, u32 memory, u32 zeros) {
    u32 i;
    SPEntry* entry;
    SPAdpcm* adpcm;
    u32 memoryAdpcm;
    u32 memory16;
    u32 zerosAdpcm;
    u32 zeros16;
    memoryAdpcm = memory * 2;
    zerosAdpcm = zeros * 2 + 2;
    memory16 = memory / 2;
    zeros16 = zeros / 2;
    entry = table->mEntries;
    adpcm = (SPAdpcm*)&table->mEntries[table->mCount];
    for (i = 0; i < table->mCount; entry++, i++) {
        switch (entry->mKind) {
        case kSpAdpcm:
            entry->mLoopStart = zerosAdpcm;
            entry->mLoopEnd = 0;
            entry->mEnd = memoryAdpcm + entry->mEnd;
            entry->mStart = memoryAdpcm + entry->mStart;
            entry->mAdpcm = adpcm++;
            break;
        case kSpAdpcmLoop:
            entry->mLoopStart = memoryAdpcm + entry->mLoopStart;
            entry->mLoopEnd = memoryAdpcm + entry->mLoopEnd;
            entry->mEnd = memoryAdpcm + entry->mEnd;
            entry->mStart = memoryAdpcm + entry->mStart;
            entry->mAdpcm = adpcm++;
            break;
        case kSpPcm16:
            entry->mLoopStart = zeros16;
            entry->mLoopEnd = 0;
            entry->mEnd = memory16 + entry->mEnd;
            entry->mStart = memory16 + entry->mStart;
            break;
        case kSpPcm16Loop:
            entry->mLoopStart = memory16 + entry->mLoopStart;
            entry->mLoopEnd = memory16 + entry->mLoopEnd;
            entry->mEnd = memory16 + entry->mEnd;
            entry->mStart = memory16 + entry->mStart;
            break;
        case kSpPcm8:
            entry->mLoopStart = zeros;
            entry->mLoopEnd = 0;
            entry->mEnd = memory + entry->mEnd;
            entry->mStart = memory + entry->mStart;
            break;
        case kSpPcm8Loop:
            entry->mLoopStart = memory + entry->mLoopStart;
            entry->mLoopEnd = memory + entry->mLoopEnd;
            entry->mEnd = memory + entry->mEnd;
            entry->mStart = memory + entry->mStart;
            break;
        }
    }
}

SPEntry* SPGetSoundEntry(SPTable* table, u32 index) {
    if (table->mCount > index) return &table->mEntries[index];
    return NULL;
}

#define HIGH(x) (u16)((x) >> 16)
#define LOW(x) (u16)((x) & 0xFFFF)

/* The parts of the voice's block from the address on, word by word. */
#define PUT_ADDRESS(loops, format)                                                             \
    *to++ = (loops);                                                                           \
    *to++ = (format);                                                                          \
    *to++ = HIGH(loop);                                                                        \
    *to++ = LOW(loop);                                                                         \
    *to++ = HIGH(end);                                                                         \
    *to++ = LOW(end);                                                                          \
    *to++ = HIGH(start);                                                                       \
    *to++ = LOW(start)
#define COPY4() *to++ = *from++; *to++ = *from++; *to++ = *from++; *to++ = *from++
#define ZERO4() *to++ = 0; *to++ = 0; *to++ = 0; *to++ = 0
#define COPY_ADPCM() COPY4(); COPY4(); COPY4(); COPY4(); COPY4()
#define NO_ADPCM(gain) ZERO4(); ZERO4(); ZERO4(); ZERO4(); *to++ = (gain); *to++ = 0; *to++ = 0; *to++ = 0
#define PUT_RATIO()                                                                            \
    *to++ = HIGH(ratio);                                                                       \
    *to++ = LOW(ratio);                                                                        \
    *to++ = 0;                                                                                 \
    ZERO4()

void SPPrepareSound(SPEntry* entry, AXVoice* voice, u32 rate) {
    s32 enabled;
    u32 ratio;
    ratio = TO_U32(65536.0f * ((f32)rate / 32000.0f));
    switch (entry->mKind) {
    case kSpAdpcm: {
        u16* from;
        u16* to;
        u32 start;
        u32 end;
        u32 loop;
        loop = entry->mLoopStart;
        end = entry->mEnd;
        start = entry->mStart;
        from = entry->mAdpcm->mWords;
        to = (u16*)&voice->mParams.mAddress;
        enabled = OSDisableInterrupts();
        PUT_ADDRESS(0, kAxAdpcm);
        COPY_ADPCM();
        PUT_RATIO();
        voice->mSync |= kAxSyncAddress | kAxSyncAdpcm | kAxSyncSrc;
        OSRestoreInterrupts(enabled);
        break;
    }
    case kSpAdpcmLoop: {
        u16* from;
        u16* to;
        u32 start;
        u32 end;
        u32 loop;
        loop = entry->mLoopStart;
        end = entry->mLoopEnd;
        start = entry->mStart;
        from = entry->mAdpcm->mWords;
        to = (u16*)&voice->mParams.mAddress;
        enabled = OSDisableInterrupts();
        PUT_ADDRESS(1, kAxAdpcm);
        COPY_ADPCM();
        PUT_RATIO();
        *to++ = *from++;
        *to++ = *from++;
        *to++ = *from++;
        voice->mSync |= kAxSyncAddress | kAxSyncAdpcm | kAxSyncSrc | kAxSyncAdpcmLoop;
        OSRestoreInterrupts(enabled);
        break;
    }
    case kSpPcm16: {
        u16* to;
        u32 start;
        u32 end;
        u32 loop;
        loop = entry->mLoopStart;
        end = entry->mEnd;
        start = entry->mStart;
        to = (u16*)&voice->mParams.mAddress;
        enabled = OSDisableInterrupts();
        PUT_ADDRESS(0, kAxPcm16);
        NO_ADPCM(0x800);
        PUT_RATIO();
        voice->mSync |= kAxSyncAddress | kAxSyncAdpcm | kAxSyncSrc;
        OSRestoreInterrupts(enabled);
        break;
    }
    case kSpPcm16Loop: {
        u16* to;
        u32 start;
        u32 end;
        u32 loop;
        loop = entry->mLoopStart;
        end = entry->mLoopEnd;
        start = entry->mStart;
        to = (u16*)&voice->mParams.mAddress;
        enabled = OSDisableInterrupts();
        PUT_ADDRESS(1, kAxPcm16);
        NO_ADPCM(0x800);
        PUT_RATIO();
        voice->mSync |= kAxSyncAddress | kAxSyncAdpcm | kAxSyncSrc;
        OSRestoreInterrupts(enabled);
        break;
    }
    case kSpPcm8: {
        u16* to;
        u32 start;
        u32 end;
        u32 loop;
        loop = entry->mLoopStart;
        end = entry->mEnd;
        start = entry->mStart;
        to = (u16*)&voice->mParams.mAddress;
        enabled = OSDisableInterrupts();
        PUT_ADDRESS(0, kAxPcm8);
        NO_ADPCM(0x100);
        PUT_RATIO();
        voice->mSync |= kAxSyncAddress | kAxSyncAdpcm | kAxSyncSrc;
        OSRestoreInterrupts(enabled);
        break;
    }
    case kSpPcm8Loop: {
        u16* to;
        u32 start;
        u32 end;
        u32 loop;
        loop = entry->mLoopStart;
        end = entry->mLoopEnd;
        start = entry->mStart;
        to = (u16*)&voice->mParams.mAddress;
        enabled = OSDisableInterrupts();
        PUT_ADDRESS(1, kAxPcm8);
        NO_ADPCM(0x100);
        PUT_RATIO();
        voice->mSync |= kAxSyncAddress | kAxSyncAdpcm | kAxSyncSrc;
        OSRestoreInterrupts(enabled);
        break;
    }
    }
}

void SPPrepareEnd(SPEntry* entry, AXVoice* voice) {
    s32 enabled = OSDisableInterrupts();
    voice->mParams.mAddress.mLoops = 0;
    voice->mParams.mAddress.mEndHigh = HIGH(entry->mEnd);
    voice->mParams.mAddress.mEndLow = LOW(entry->mEnd);
    voice->mSync |= kAxSyncLoops | kAxSyncEndAddress;
    OSRestoreInterrupts(enabled);
}
