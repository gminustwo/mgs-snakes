#include "Sdk/UART.h"

#include "Sdk/EXI.h"

enum { kNoError, kNotReady = 2, kSendError = 3 };
enum { kFrequency = 3, kRoom = 16 };
enum { kConsoleDevelopment = 0x10000000 };
#define kReady 0xA5FF005A

static s32 sChannel;
static u32 sDevice;
static u32 sReady;
static u32 sAdapter;            /* kReady too once one was found */

/* Its answer to a command of its own; 0: there is none */
static s32 AskAdapter(s32 channel, u32 device, u32* id) {
    s32 failed;
    u32 command;
    if (channel != 2 && device == 0 && !EXIAttach(channel, NULL)) return 0;
    failed = !EXILock(channel, device, NULL);
    if (!failed) {
        failed = !EXISelect(channel, device, 0);
        if (!failed) {
            command = 0x20011300;
            failed = !EXIImm(channel, &command, 4, kExiWrite, NULL);
            failed |= !EXISync(channel);
            failed |= !EXIImm(channel, id, 4, kExiRead, NULL);
            failed |= !EXISync(channel);
            failed |= !EXIDeselect(channel);
        }
        EXIUnlock(channel);
    }
    if (channel != 2 && device == 0) EXIDetach(channel);
    if (failed) return 0;
    return *id != 0xFFFFFFFF ? 1 : 0;
}

void UARTFindAdapter(s32 channel, u32 device) {
    u32 id;
    if (!EXIGetID(channel, device, &id)) return;
    switch ((s32)id) {
    case 0xFFFFFFFF:            /* what else can be there: memory cards and other devices */
    case 0x00000004:
    case 0x00000008:
    case 0x00000010:
    case 0x00000020:
    case 0x80000004:
    case 0x80000008:
    case 0x80000010:
    case 0x80000020:
    case 0x01010000:
    case 0x01020000:
    case 0x02020000:
    case 0x03010000:
    case 0x04020100:
    case 0x04020200:
    case 0x04020300:
    case 0x04040404:
    case 0x04060000:
    case 0x04120000:
    case 0x04130000:
    case 0x04220000:
        break;
    default:
        if (AskAdapter(channel, device, &id)) {
            sChannel = channel;
            sDevice = device;
            sReady = sAdapter = kReady;
        }
        break;
    }
}

u32 InitializeUART(u32 baud) {
    if (sAdapter == kReady) return kNoError;
    if (!(OSGetConsoleType() & kConsoleDevelopment)) {
        sReady = 0;
        return kNotReady;
    }
    sReady = kReady;
    sChannel = 0;
    sDevice = 1;
    return kNoError;
}

/* How many bytes it takes now, or -1 */
static inline s32 Room(void) {
    u32 word;
    if (!EXISelect(sChannel, sDevice, kFrequency)) return -1;
    word = 0x20010000;
    EXIImm(sChannel, &word, 4, kExiWrite, NULL);
    EXISync(sChannel);
    EXIImm(sChannel, &word, 1, kExiRead, NULL);
    EXISync(sChannel);
    EXIDeselect(sChannel);
    return kRoom - (word >> 24);
}

s32 WriteUARTN(void* text, u32 size) {
    s32 enabled;
    u32 command;
    s32 room;
    s32 part;
    char* p;
    s32 result;
    if (sReady != kReady) return kNotReady;
    enabled = OSDisableInterrupts();
    if (!EXILock(sChannel, sDevice, NULL)) {
        OSRestoreInterrupts(enabled);
        return kNoError;
    }
    for (p = text; p - (char*)text < size; p++) {
        if (*p == '\n') *p = '\r';
    }
    result = kNoError;
    command = 0xA0010000;
    while (size != 0) {
        room = Room();
        if (room < 0) {
            result = kSendError;
            break;
        }
        if (room < 12 && room < size) continue;
        if (!EXISelect(sChannel, sDevice, kFrequency)) {
            result = kSendError;
            break;
        }
        EXIImm(sChannel, &command, 4, kExiWrite, NULL);
        EXISync(sChannel);
        while (room != 0 && size != 0) {
            if (room < 4 && room < size) break;
            part = size < 4 ? (s32)size : 4;
            EXIImm(sChannel, text, part, kExiWrite, NULL);
            text = (u8*)text + part;
            size -= part;
            room -= part;
            EXISync(sChannel);
        }
        EXIDeselect(sChannel);
    }
    EXIUnlock(sChannel);
    OSRestoreInterrupts(enabled);
    return result;
}
