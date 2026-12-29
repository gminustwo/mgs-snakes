#include "Engine/CRSystem.h"
#include "Engine/Display.h"
#include "Engine/ObjectDraw.h"
#include "Engine/gcn_dgd.h"
#include "Runtime/Convert.h"

/* The rest of CR_System.c (Engine/CR_System.c has what comes before it): the part of the picture that is drawn to, and what others ask. */

/* Shows a packed message of at most 512 x 64 dots on the television in place of the picture. */
void fn_8004D6B4(void* packed, s32 width, s32 height, u32 size) {
    CRSystem* system;

    if (width > 512) width = 512;
    if (height > 64) height = 64;
    fn_8004CE60(packed, size, gSystem.mMessage);
    system = &gSystem;
    while (fn_8004C5F4() > 0 && system->mStuck < system->mPictures) {     /* until those that wait are shown */
    }
    if (gSystem.mShowState != kCRNothing) VIWaitForRetrace();
    fn_8004D098();
    fn_8004D21C(width, height);
    gSystem.mMessageShown = 1;
}

void fn_8004D778(s32 width, s32 height, s32 x, s32 y) {
    fn_8004DAA4(x, y, width, height, 0.0f, 1.0f);
    GXSetScissor(x, y, width, height);
    GXSetScissorBoxOffset(-(gSystem.mOffsetX & ~1), -(gSystem.mOffsetY & ~1));
}

#define NOT_BELOW_0(value) ((s32)(value) < 0 ? 0 : (value))

void fn_8004D870(void) {
    s32 x = gSystem.mOffsetX & ~1;
    s32 y = gSystem.mOffsetY & ~1;
    s32 right, bottom;

    GXSetViewport(0.0f, 0.0f, gSystem.mMode->mWidth, gSystem.mMode->mHeight, 0.0f, 1.0f);
    bottom = gSystem.mViewHeight + y;
    if (gSystem.mMode->mCopiedHeight < bottom) bottom = gSystem.mMode->mCopiedHeight;
    right = gSystem.mViewWidth + x;
    if (gSystem.mMode->mWidth < right) right = gSystem.mMode->mWidth;
    GXSetScissor(NOT_BELOW_0(gSystem.mViewX + x), NOT_BELOW_0(gSystem.mViewY + y), right, bottom);
    GXSetScissorBoxOffset(0, 0);
}

void fn_8004D990(void) {
    GXSetViewport(gSystem.mViewX, gSystem.mViewY, gSystem.mViewWidth, gSystem.mViewHeight, 0.0f, 1.0f);
    GXSetScissor(gSystem.mViewX, gSystem.mViewY, gSystem.mViewWidth, gSystem.mViewHeight);
    GXSetScissorBoxOffset(-(gSystem.mOffsetX & ~1), -(gSystem.mOffsetY & ~1));
}

void fn_8004DA68(s32 x, s32 y) {
    gSystem.mOffsetX = x;
    gSystem.mOffsetY = y;
    gSystem.mFlags |= kCROffsetChanged;
}

void fn_8004DA88(s32* x, s32* y) {
    *x = gSystem.mOffsetX;
    *y = gSystem.mOffsetY;
}

void fn_8004DAA4(f32 x, f32 y, f32 width, f32 height, f32 zNear, f32 zFar) {
    gSystem.mViewX = TO_U32(x);
    gSystem.mViewY = TO_U32(y);
    gSystem.mViewWidth = TO_U32(width);
    gSystem.mViewHeight = TO_U32(height);
    GXSetViewport(x, y, width, height, zNear, zFar);
}

void fn_8004DB50(void) {
    GXRenderModeObj* mode = gSystem.mMode;

    GXSetCopyFilter(mode->mAntialias, mode->mPattern, 1, mode->mFilter);
}

DVDDiskID* fn_8004DB8C(void) {
    return &gSystem.mDisk;
}

s32 fn_8004DB9C(void) {
    return gSystem.mPictures;
}

s32 fn_8004DBAC(void) {
    return gSystem.mDriveError;
}

void fn_8004DBBC(s32 error) {
    gSystem.mDriveError = error;
}

/* Gives the graphics chip's queue another size, in the same memory. Returns what is free behind it. */
void* fn_8004DBCC(u32 size) {
    void* read;
    void* write;
    s32 enabled;

    size = (size + 31) & ~31;
    fn_8004C788();
    while (1) {
        GXGetFifoPtrs(GXGetGPFifo(), &read, &write);
        if (read == write) break;
        GXEnableBreakPt(write);
    }
    gSystem.mFifoBytes = size;
    gSystem.mFifo ^= 1;
    GXInitFifoBase(gSystem.mFifos[gSystem.mFifo], gSystem.mFifoMemory, size);
    DCInvalidateRange(gSystem.mFifoMemory, size);
    enabled = OSDisableInterrupts();
    GXSetCPUFifo(gSystem.mFifos[gSystem.mFifo]);
    GXSetGPFifo(gSystem.mFifos[gSystem.mFifo]);
    gSystem.mChip = kCRChipWaits;
    GXEnableBreakPt(gSystem.mFifoMemory);
    gSystem.mFifoEnd = gSystem.mBreak = gSystem.mFifoMemory;
    OSRestoreInterrupts(enabled);
    return (u8*)gSystem.mFifoMemory + size;
}

static u32 sFrameAgain;             /* no other function of the game refers to it */

s32 fn_8004DCDC(void) {
    return sFrameAgain;
}
