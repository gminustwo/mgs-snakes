#include "Sdk/GXCommand.h"

#include "Runtime/String.h"
#include "Sdk/OS.h"

/* Commands collected in memory, for the chip to run later: a list takes the place of the processor's end of the FIFO. */

typedef struct GXListFifo {         /* the front of a GXFifoObj */
    u8* mBase;
    u8* mTop;                       /* 0x04 */
    u32 mSize;                      /* 0x08 */
    u32 mHigh;
    u32 mLow;
    u8* mRead;                      /* 0x14 */
    u8* mWrite;                     /* 0x18 */
    u32 mDistance;                  /* 0x1C */
    u8 mWrapped;
} GXListFifo;
CHECK_SIZEOF(GXListFifo, 0x24);

static GXListFifo sListFifo;
static GXData sSaved;               /* the library's copy as it was before the list */
static GXFifoObj* sOldFifo;

void GXBeginDisplayList(void* list, u32 size) {
    GXFifoObj* old = GXGetCPUFifo();
    if (gGx->mDirty != 0) GXSendDirty();
    if (gGx->mSaveDisplayList) memcpy(&sSaved, gGx, sizeof(GXData));
    sListFifo.mBase = (u8*)list;
    sListFifo.mTop = (u8*)list + size - 4;
    sListFifo.mSize = size;
    sListFifo.mDistance = 0;
    sListFifo.mRead = (u8*)list;
    sListFifo.mWrite = (u8*)list;
    gGx->mInDisplayList = 1;
    GXSaveCPUFifo(old);
    sOldFifo = old;
    GXSetCPUFifo((GXFifoObj*)&sListFifo);
}

u32 GXEndDisplayList(void) {
    u8 wrapped;
    s32 on;
    u32 cpEnable;
    if (gGx->mDirty != 0) GXSendDirty();
    wrapped = gGxPi[5] >> 26 & 1;
    GXSaveCpuFifo((GXFifoObj*)&sListFifo);
    GXSetCPUFifo(sOldFifo);
    if (gGx->mSaveDisplayList) {
        on = OSDisableInterrupts();
        cpEnable = gGx->mCpEnable;
        memcpy(gGx, &sSaved, sizeof(GXData));
        gGx->mCpEnable = cpEnable;
        OSRestoreInterrupts(on);
    }
    gGx->mInDisplayList = 0;
    if (!wrapped) return sListFifo.mDistance;
    return 0;                       /* it was too long */
}

void GXCallDisplayList(void* list, u32 size) {
    if (gGx->mDirty != 0) GXSendDirty();
    if (*(u32*)gGx == 0) GXSendEmptyVertices();         /* mFlushVertices and mXfLast in one */
    gGxFifo.mU8 = 0x40;
    gGxFifo.mU32 = (u32)list;
    gGxFifo.mU32 = size;
}
