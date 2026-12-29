#include "Sdk/DebuggerPort.h"

#include "Sdk/Hardware.h"
#include "Sdk/OS.h"

/* gExiRegs of the third channel */
enum { kSelect = 10, kControl = 13, kData = 14 };
enum { kSelected = 0xC0, kSelectKept = 0x405 };                     /* device 1 at 16 MHz; the bits that stay */
enum { kDebugger = 25, kDebuggerMask = 0x40, kChannelMask = 0x18000 };
/* The numbers passed to and from the chip */
enum { kMail = 0x1F000000, kMailMask = 0x1FFFFFFF, kMailSecondBuffer = 0x10000, kMailSize = 0x7FFF };
enum { kMailWaits = 1, kMailNotTaken = 2 };                         /* the chip's status */
enum { kBufferOut = 0x1C000, kBufferIn = 0x1E000, kBufferSize = 0x1000 };

static DbgInterruptFn sOnMessage;           /* the debugger's */
static DbgInterruptFn sOnInterrupt;         /* what the interrupt calls: DbgPortReceived */
static u32 sMail;                           /* the last number from the chip */
static s32 sWaiting;                        /* how many bytes wait */
static volatile u8* sPending;
static volatile u8 sHasMail;                /* whether something waits */
static u8 sMessages = 0x80;                 /* counts the messages, so that the buffers take turns */

static inline void Select(void) {
    u32 value = gExiRegs[kSelect];
    value &= kSelectKept;
    value |= kSelected;
    gExiRegs[kSelect] = value;
}

static inline s32 Deselect(void) {
    gExiRegs[kSelect] &= kSelectKept;
    return 1;
}

static inline s32 Wait(void) {
    while (gExiRegs[kControl] & 1) {}
    return 1;
}

static s32 DbgPortTransfer(void* data, s32 size, u32 write) {
    u32 value;
    int i;
    u8* to;
    if (write) {
        value = 0;
        for (i = 0; i < size; i++) value |= ((u8*)data)[i] << ((3 - i) * 8);
        gExiRegs[kData] = value;
    }
    gExiRegs[kControl] = 1 | write << 2 | (size - 1) << 4;
    Wait();
    if (!write) {
        value = gExiRegs[kData];
        to = (u8*)data;
        for (i = 0; i < size; i++) *to++ = value >> ((3 - i) * 8);
    }
    return 1;
}

static s32 DbgPortReadMail(u32* mail) {
    s32 failed;
    u32 command;
    Select();
    command = 0x60000000;
    failed = !DbgPortTransfer(&command, 2, 1);
    failed |= !Wait();
    failed |= !DbgPortTransfer(mail, 4, 0);
    failed |= !Wait();
    failed |= !Deselect();
    return !failed;
}

static s32 DbgPortReadBuffer(u32 address, void* data, s32 size) {
    s32 failed;
    u32 command, value;
    u32* to = (u32*)data;
    Select();
    command = (address << 8 & 0x1FFFC00) | 0x20000000;
    failed = !DbgPortTransfer(&command, 4, 1);
    failed |= !Wait();
    while (size) {
        failed |= !DbgPortTransfer(&value, 4, 0);
        failed |= !Wait();
        *to++ = value;
        size -= 4;
        if (size < 0) size = 0;
    }
    failed |= !Deselect();
    return !failed;
}

static s32 DbgPortWriteBuffer(u32 address, const void* data, s32 size) {
    s32 failed;
    u32 command, value;
    const u32* from = (const u32*)data;
    Select();
    command = (address << 8 & 0x1FFFC00) | 0xA0000000;
    failed = !DbgPortTransfer(&command, 4, 1);
    failed |= !Wait();
    while (size) {
        value = *from++;
        failed |= !DbgPortTransfer(&value, 4, 1);
        failed |= !Wait();
        size -= 4;
        if (size < 0) size = 0;
    }
    failed |= !Deselect();
    return !failed;
}

static inline s32 ReadStatus(u32* status) {
    s32 failed;
    u32 command;
    Select();
    command = 0x40000000;
    failed = !DbgPortTransfer(&command, 2, 1);
    failed |= !Wait();
    failed |= !DbgPortTransfer(status, 4, 0);
    failed |= !Wait();
    failed |= !Deselect();
    return !failed;
}

static s32 DbgPortReadStatus(u32* status) {
    return ReadStatus(status);
}

static inline s32 WriteMail(u32 mail) {
    s32 failed;
    u32 command, number;
    Select();
    number = mail & kMailMask;
    mail = number | 0xC0000000;
    command = mail;
    failed = !DbgPortTransfer(&command, 4, 1);
    failed |= !Wait();
    failed |= !Deselect();
    return !failed;
}

static void DbgPortReceived(s32 interrupt, void* context) {
    sHasMail = 1;
    if (sOnMessage) sOnMessage(0, context);
}

static void DbgPortInterrupt(s16 interrupt, OSContext* context) {
    gPiRegs[0] = 0x1000;
    if (sOnInterrupt) sOnInterrupt(interrupt, context);
}

void DbgPortInit(volatile u8** pending, DbgInterruptFn interrupt) {
    s32 enabled = OSDisableInterrupts();
    sPending = &sHasMail;
    *pending = sPending;
    sOnMessage = interrupt;
    OSMaskInterrupts(kChannelMask);
    gExiRegs[kSelect] = 0;
    OSRestoreInterrupts(enabled);
}

void DbgPortEnableInterrupts(void) {
    OSMaskInterrupts(kChannelMask);
    OSMaskInterrupts(kDebuggerMask);
    sOnInterrupt = DbgPortReceived;
    OSSetInterruptHandler(kDebugger, DbgPortInterrupt);
    OSUnmaskInterrupts(kDebuggerMask);
}

s32 DbgPortPoll(void) {
    s32 enabled;
    u32 mail;
    sHasMail = 0;
    if (sWaiting == 0) {
        enabled = OSDisableInterrupts();
        DbgPortReadStatus(&mail);
        if (mail & kMailWaits) {
            DbgPortReadMail(&mail);
            mail &= kMailMask;
            if ((mail & kMail) == kMail) {
                sMail = mail;
                sWaiting = mail & kMailSize;
                sHasMail = 1;
            }
        }
        OSRestoreInterrupts(enabled);
    }
    return sWaiting;
}

s32 DbgPortRead(void* data, u32 size) {
    s32 enabled = OSDisableInterrupts();
    u32 buffer = sMail & kMailSecondBuffer ? kBufferSize : 0;
    DbgPortReadBuffer(buffer + kBufferIn, data, (size + 3) & ~3);
    sWaiting = 0;
    sHasMail = 0;
    OSRestoreInterrupts(enabled);
    return 0;
}

s32 DbgPortWrite(const void* data, u32 size) {
    u32 status, buffer, mail;
    s32 enabled = OSDisableInterrupts();
    do {
        ReadStatus(&status);
    } while (status & kMailNotTaken);

    sMessages++;
    buffer = sMessages & 1 ? kBufferSize : 0;
    while (!DbgPortWriteBuffer(buffer | kBufferOut, data, (size + 3) & ~3)) {}
    do {
        ReadStatus(&status);
    } while (status & kMailNotTaken);

    mail = sMessages << 16 | kMail | size;
    while (!WriteMail(mail)) {}
    do {
        while (!ReadStatus(&status)) {}
    } while (status & kMailNotTaken);
    OSRestoreInterrupts(enabled);
    return 0;
}

void DbgPortReserve(void) {}

void DbgPortUnreserve(void) {}

s32 DbgPortIsStub(void) {
    return 0;
}
