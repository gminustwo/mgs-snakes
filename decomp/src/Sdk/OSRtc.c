#include "Sdk/EXI.h"
#include "Sdk/OS.h"

/* The console's settings, in the chip with the clock. A copy in memory is changed and then written from the first changed byte on; when the
   bus is taken, that happens as soon as it is free. The chip also leads to the console's own ROM. */

enum { kSramSize = 64, kClockDevice = 1, kClockFrequency = 3 };

typedef struct Sram {
    u8 mBytes[kSramSize];
    u32 mUnwritten;                 /* 0x40  from this byte on; 64 if all is written */
    s32 mEnabled;                   /* 0x44  whether interrupts were on before it was taken */
    s32 mTaken;                     /* 0x48 */
    s32 mWritten;                   /* 0x4C */
    void (*mCallback)(void);        /* 0x50  nothing uses it */
} Sram;
CHECK_OFFSETOF(Sram, mWritten, 0x4C);

static Sram sSram;

static s32 SramWrite(void* from, u32 offset, u32 size);

/* A mode for the Game Boy player that doesn't exist (a guess). */
#define IS_BAD_GBS_MODE(mode) (((mode) & 0x7C00u) == 0x5000 || ((mode) & 0xC0u) == 0xC0)

static void SramWritten(s32 channel, OSContext* context) {
    sSram.mWritten = SramWrite(sSram.mBytes + sSram.mUnwritten, sSram.mUnwritten, kSramSize - sSram.mUnwritten);
    if (sSram.mWritten) sSram.mUnwritten = kSramSize;
}

static inline s32 SramRead(void* to) {
    u32 command;
    s32 failed;

    DCInvalidateRange(to, kSramSize);
    if (!EXILock(0, kClockDevice, NULL)) return 0;
    if (!EXISelect(0, kClockDevice, kClockFrequency)) {
        EXIUnlock(0);
        return 0;
    }
    command = 0x20000100;
    failed = !EXIImm(0, &command, 4, kExiWrite, NULL);
    failed |= !EXISync(0);
    failed |= !EXIDma(0, to, kSramSize, kExiRead, NULL);
    failed |= !EXISync(0);
    failed |= !EXIDeselect(0);
    EXIUnlock(0);
    return !failed;
}

static s32 SramWrite(void* from, u32 offset, u32 size) {
    u32 command;
    s32 failed;

    if (!EXILock(0, kClockDevice, SramWritten)) return 0;
    if (!EXISelect(0, kClockDevice, kClockFrequency)) {
        EXIUnlock(0);
        return 0;
    }
    offset <<= 6;
    command = (offset + 0x100) | 0xA0000000;
    failed = !EXIImm(0, &command, 4, kExiWrite, NULL);
    failed |= !EXISync(0);
    failed |= !EXIImmEx(0, from, size, kExiWrite);
    failed |= !EXIDeselect(0);
    EXIUnlock(0);
    return !failed;
}

void OSInitSram(void) {
    sSram.mTaken = sSram.mEnabled = 0;
    sSram.mWritten = SramRead(sSram.mBytes);
    sSram.mUnwritten = kSramSize;
    OSSetGbsMode(OSGetGbsMode());
}

static inline void* SramLock(u32 offset) {
    s32 enabled = OSDisableInterrupts();

    if (sSram.mTaken) {
        OSRestoreInterrupts(enabled);
        return NULL;
    }
    sSram.mEnabled = enabled;
    sSram.mTaken = 1;
    return sSram.mBytes + offset;
}

OSSram* OSLockSram(void) {
    return (OSSram*)SramLock(0);
}

OSSramEx* OSLockSramEx(void) {
    return (OSSramEx*)SramLock(sizeof(OSSram));
}

static s32 SramUnlock(s32 changed, u32 offset) {
    u16* at;

    if (changed) {
        if (offset == 0) {
            OSSram* sram = (OSSram*)sSram.mBytes;

            if ((sram->mFlags & 3u) > 2) sram->mFlags &= ~3;
            sram->mSum = sram->mSumOfInverse = 0;
            for (at = (u16*)&sram->mCounterBias; at < (u16*)(sSram.mBytes + sizeof(OSSram)); at++) {
                sram->mSum += *at;
                sram->mSumOfInverse += ~*at;
            }
        }
        if (offset < sSram.mUnwritten) sSram.mUnwritten = offset;
        if (sSram.mUnwritten <= sizeof(OSSram)) {
            OSSramEx* more = (OSSramEx*)(sSram.mBytes + sizeof(OSSram));

            if (IS_BAD_GBS_MODE(more->mGbsMode)) more->mGbsMode = 0;
        }
        sSram.mWritten = SramWrite(sSram.mBytes + sSram.mUnwritten, sSram.mUnwritten, kSramSize - sSram.mUnwritten);
        if (sSram.mWritten) sSram.mUnwritten = kSramSize;
    }
    sSram.mTaken = 0;
    OSRestoreInterrupts(sSram.mEnabled);
    return sSram.mWritten;
}

s32 OSUnlockSram(s32 changed) {
    return SramUnlock(changed, 0);
}

s32 OSUnlockSramEx(s32 changed) {
    return SramUnlock(changed, sizeof(OSSram));
}

s32 OSSyncSram(void) {
    return sSram.mWritten;
}

s32 OSReadRom(void* to, u32 size, u32 offset) {
    u32 command;
    s32 failed;

    DCInvalidateRange(to, size);
    if (!EXILock(0, kClockDevice, NULL)) return 0;
    if (!EXISelect(0, kClockDevice, kClockFrequency)) {
        EXIUnlock(0);
        return 0;
    }
    command = offset << 6;
    failed = !EXIImm(0, &command, 4, kExiWrite, NULL);
    failed |= !EXISync(0);
    failed |= !EXIDma(0, to, size, kExiRead, NULL);
    failed |= !EXISync(0);
    failed |= !EXIDeselect(0);
    EXIUnlock(0);
    return !failed;
}

u32 OSGetSoundMode(void) {
    OSSram* sram = OSLockSram();
    u32 mode = (sram->mFlags & kSramStereo) ? 1 : 0;

    OSUnlockSram(0);
    return mode;
}

void OSSetSoundMode(u32 mode) {
    OSSram* sram;
    u32 old;

    mode <<= 2;
    mode &= kSramStereo;
    sram = OSLockSram();
    old = sram->mFlags & kSramStereo;
    if (mode == old) {
        OSUnlockSram(0);
        return;
    }
    sram->mFlags &= ~kSramStereo;
    sram->mFlags |= mode;
    OSUnlockSram(1);
}

u32 OSGetProgressiveMode(void) {
    OSSram* sram = OSLockSram();
    u32 mode = (sram->mFlags & kSramProgressive) >> 7;

    OSUnlockSram(0);
    return mode;
}

void OSSetProgressiveMode(u32 on) {
    OSSram* sram;
    u32 old;

    on <<= 7;
    on &= kSramProgressive;
    sram = OSLockSram();
    old = sram->mFlags & kSramProgressive;
    if (on == old) {
        OSUnlockSram(0);
        return;
    }
    sram->mFlags &= ~kSramProgressive;
    sram->mFlags |= on;
    OSUnlockSram(1);
}

u8 OSGetLanguage(void) {
    OSSram* sram = OSLockSram();
    u8 language = sram->mLanguage;

    OSUnlockSram(0);
    return language;
}

u16 OSGetWirelessId(s32 channel) {
    OSSramEx* sram = OSLockSramEx();
    u16 id = sram->mPadIds[channel];

    OSUnlockSramEx(0);
    return id;
}

void OSSetWirelessId(s32 channel, u16 id) {
    OSSramEx* sram = OSLockSramEx();

    if (sram->mPadIds[channel] != id) {
        sram->mPadIds[channel] = id;
        OSUnlockSramEx(1);
        return;
    }
    OSUnlockSramEx(0);
}

u16 OSGetGbsMode(void) {
    OSSramEx* sram = OSLockSramEx();
    u16 mode = sram->mGbsMode;

    OSUnlockSramEx(0);
    return mode;
}

void OSSetGbsMode(u16 mode) {
    OSSramEx* sram;
    u32 old;

    if (IS_BAD_GBS_MODE(mode)) mode = 0;
    sram = OSLockSramEx();
    old = sram->mGbsMode;
    if (mode == old) {
        OSUnlockSramEx(0);
        return;
    }
    sram->mGbsMode = mode;
    OSUnlockSramEx(1);
}
