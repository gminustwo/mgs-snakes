#include "Sdk/GXCommand.h"
#include "Sdk/Hardware.h"
#include "Sdk/OS.h"
#include "Sdk/PPCArch.h"
#include "Sdk/VI.h"

/* Starts the graphics library: puts all of the chip's state where a program expects it. */

#ifdef __MWERKS__
#pragma peephole off                    /* the game's code shows that it was, as behind an assembly function */
#endif

static s32 GXShutdown(s32 final);
static void GXInitState(void);

static const char* sVersion = "<< Dolphin SDK - GX\trelease build: Jul 23 2003 11:27:39 (0x2301) >>";

static GXFifoObj sFirstFifo;
static GXData sData;
GXData* const gGx = &sData;

volatile u32* gGxPi;
volatile u16* gGxCp;
volatile u16* gGxPe;
volatile u16* gGxMi;
static u32 sMemoryCount;
static s64 sMemoryTime;
static u32 sShutdownBegun;
static u32 sShutdownKnown;

/* a white texture of 4 by 4 pixels */
static u32 sWhite[8] __attribute__((aligned(32))) = {0xFFFFFFFF, 0xFFFFFFFF, 0xFFFFFFFF, 0xFFFFFFFF, 0xFFFFFFFF, 0xFFFFFFFF, 0xFFFFFFFF, 0xFFFFFFFF};

/* GXSetVtxAttrFmtv: everything in floats, colors with alpha in bytes */
static GXVertexFormat sFormats[13] = {
    {9, 1, 4, 0}, {10, 0, 4, 0}, {11, 1, 5, 0}, {12, 1, 5, 0}, {13, 1, 4, 0}, {14, 1, 4, 0}, {15, 1, 4, 0},
    {16, 1, 4, 0}, {17, 1, 4, 0}, {18, 1, 4, 0}, {19, 1, 4, 0}, {20, 1, 4, 0}, {0xFF, 0, 0, 0},
};

static f32 sProjection[7] = {1.0f, 0.0f, 1.0f, 0.0f, -1.0f, -2.0f, 0.0f};       /* GXSetProjectionv */

/* where in the chip's memory each map's textures go, two caches for each: plain ones, those with smaller levels, and 32-bit ones with
   levels */
static u32 sRegions[6][8] = {
    {0x00000, 0x10000, 0x20000, 0x30000, 0x40000, 0x50000, 0x60000, 0x70000},
    {0x08000, 0x18000, 0x28000, 0x38000, 0x48000, 0x58000, 0x68000, 0x78000},
    {0x00000, 0x90000, 0x20000, 0xB0000, 0x40000, 0x98000, 0x60000, 0xB8000},
    {0x80000, 0x10000, 0xA0000, 0x30000, 0x88000, 0x50000, 0xA8000, 0x70000},
    {0x00000, 0x90000, 0x20000, 0xB0000, 0x40000, 0x90000, 0x60000, 0xB0000},
    {0x80000, 0x10000, 0xA0000, 0x30000, 0x80000, 0x50000, 0xA0000, 0x70000},
};

static OSResetFunction sShutdown = {GXShutdown, 127, NULL, NULL};

/* Every map has a place of its own; textures with smaller levels or 32 bits need two caches. */
static GXTexRegion* GXDefaultTexRegion(GXTexObj* texture, s32 map) {
    s32 format = GXGetTexObjFmt(texture);
    u8 mipmap = GXGetTexObjMipMap(texture);
    map = map % 8;
    switch (format) {
    case 6:
        if (mipmap) return &gGx->mTexRegions32Bit[map];
        return &gGx->mTexRegionsMipmap[map];
    case 8:                                 /* with a palette */
    case 9:
    case 10:
        return &gGx->mTexRegions[map];
    default:
        if (mipmap) return &gGx->mTexRegionsMipmap[map];
        return &gGx->mTexRegions[map];
    }
}

static GXTlutRegion* GXDefaultTlutRegion(u32 palette) {
    if (palette >= 20) return NULL;
    return &gGx->mTlutRegions[palette];
}

/* First waits until the chip leaves the memory alone; the last call stops the chip. */
static s32 GXShutdown(s32 final) {
    if (!final) {
        u32 count;
        s64 now;
        if (!sShutdownBegun) {
            sMemoryCount = GXReadMemoryCount();
            sMemoryTime = OSGetTime();
            sShutdownBegun = 1;
            return 0;
        }
        now = OSGetTime();
        count = GXReadMemoryCount();
        if (now - sMemoryTime < 10) return 0;
        if (count != sMemoryCount) {
            sMemoryTime = now;
            sMemoryCount = count;
            return 0;
        }
    } else {
        GXSetBreakPtCallback(NULL);
        GXSetDrawSyncCallback(NULL);
        GXSetDrawDoneCallback(NULL);
        gGxFifo.mU32 = 0;
        gGxFifo.mU32 = 0;
        gGxFifo.mU32 = 0;
        gGxFifo.mU32 = 0;
        gGxFifo.mU32 = 0;
        gGxFifo.mU32 = 0;
        gGxFifo.mU32 = 0;
        gGxFifo.mU32 = 0;
        PPCSync();
        gGxCp[1] = 0;
        gGxCp[2] = 3;
        gGx->mAbortWaits = 1;
        GXResetChip();
    }
    return 1;
}

GXFifoObj* GXInit(void* fifo, u32 size) {
    u32 i, hid2, rate, xf, bp, one;
    OSRegisterVersion(sVersion);
    gGx->mInDisplayList = 0;
    gGx->mSaveDisplayList = 1;
    gGx->mAbortWaits = 1;
    gGx->mTexCoordsByHand = 0;
    gGx->mStagesWithCoord = 0;
    GXSetMisc(1, 0);
    gGxPi = (volatile u32*)0xCC003000;
    gGxCp = (volatile u16*)0xCC000000;
    gGxPe = (volatile u16*)0xCC001000;
    gGxMi = (volatile u16*)0xCC004000;

    GXFifoInit();
    GXInitFifoBase(&sFirstFifo, fifo, size);
    GXSetCPUFifo(&sFirstFifo);
    GXSetGPFifo(&sFirstFifo);
    if (!sShutdownKnown) {
        OSRegisterResetFunction(&sShutdown);
        sShutdownKnown = 1;
    }
    GXMiscInit();

    /* the processor collects what is written to the chip */
    hid2 = PPCMfhid2();
    PPCMtwpar(0x0C008000);
    PPCMthid2(hid2 | 0x40000000);

    gGx->mGenMode = 0;
    SetNumber(gGx->mGenMode, 0x00);
    gGx->mMask = 0xFF;
    SetNumber(gGx->mMask, 0x0F);
    gGx->mLineSize = 0;
    SetNumber(gGx->mLineSize, 0x22);
    for (i = 0; i < 16; i++) {
        gGx->mTevColor[i] = 0;
        gGx->mTevAlpha[i] = 0;
        gGx->mTevOrder[i / 2] = 0;
        gGx->mTexMaps[i] = 0xFF;
        SetNumber(gGx->mTevColor[i], 0xC0 + i * 2);
        SetNumber(gGx->mTevAlpha[i], 0xC1 + i * 2);
        SetNumber(gGx->mTevKonst[i / 2], 0xF6 + i / 2);
        SetNumber(gGx->mTevOrder[i / 2], 0x28 + i / 2);
    }
    gGx->mIndirectOrder = 0;
    SetNumber(gGx->mIndirectOrder, 0x27);
    for (i = 0; i < 8; i++) {
        gGx->mTexSizeS[i] = 0;
        gGx->mTexSizeT[i] = 0;
        SetNumber(gGx->mTexSizeS[i], 0x30 + i * 2);
        SetNumber(gGx->mTexSizeT[i], 0x31 + i * 2);
    }
    SetNumber(gGx->mScissorLow, 0x20);
    SetNumber(gGx->mScissorHigh, 0x21);
    SetNumber(gGx->mBlend, 0x41);
    SetNumber(gGx->mDstAlpha, 0x42);
    SetNumber(gGx->mDepth, 0x40);
    SetNumber(gGx->mPixel, 0x43);
    SetBits(gGx->mCopyControl, 2, 7, 0);
    gGx->mDepthScale = 16777216.0f;
    gGx->mDepthOffset = 0.0f;
    gGx->mDirty = 0;
    gGx->mVatDirty = 0;

    /* how often the memory and the picture's copy are served, from the clock */
    rate = gBusClock / 500;
    GXFinishBefore();
    {
        u32 word = rate / 2048 | 0x69000400;
        SendBp(word);
    }
    GXFinishBefore();
    {
        u32 word = rate / 4224 | 0x46000200;
        SendBp(word);
    }

    for (i = 0; i < 8; i++) {
        SetBits(gGx->mVatA[i], 1, 30, 1);
        SetBits(gGx->mVatB[i], 1, 31, 1);
        SendCp(i | 0x80, gGx->mVatB[i]);
    }
    xf = 0;
    SetBits(xf, 1, 0, 1);
    SetBits(xf, 1, 1, 1);
    SetBits(xf, 1, 2, 1);
    SetBits(xf, 1, 3, 1);
    SetBits(xf, 1, 4, 1);
    SetBits(xf, 1, 5, 1);
    SendXf(0x1000, xf);
    one = 0;
    SetBits(one, 1, 0, 1);
    SendXf(0x1012, one);
    bp = 0;
    SetBits(bp, 1, 0, 1);
    SetBits(bp, 1, 1, 1);
    SetBits(bp, 1, 2, 1);
    SetBits(bp, 1, 3, 1);
    SetNumber(bp, 0x58);
    SendBp(bp);

    for (i = 0; i < 8; i++) {
        GXInitTexCacheRegion(&gGx->mTexRegions[i], 0, sRegions[0][i], 0, sRegions[1][i], 0);
        GXInitTexCacheRegion(&gGx->mTexRegionsMipmap[i], 0, sRegions[2][i], 0, sRegions[3][i], 0);
        GXInitTexCacheRegion(&gGx->mTexRegions32Bit[i], 1, sRegions[4][i], 0, sRegions[5][i], 0);
    }
    for (i = 0; i < 16; i++) GXInitTlutRegion(&gGx->mTlutRegions[i], 0xC0000 + i * 0x2000, 16);
    for (i = 0; i < 4; i++) GXInitTlutRegion(&gGx->mTlutRegions[16 + i], 0xE0000 + i * 0x8000, 64);

    /* the chip's counters */
    gGxCp[3] = 0;
    SetBits(gGx->mCounterSelect, 4, 4, 0);
    SendCp(0x20, gGx->mCounterSelect);
    {
        u32 word = 0;
        SendXf(0x1006, word);
    }
    SendBp(0x23000000);
    SendBp(0x24000000);
    SendBp(0x67000000);
    GXSendMaskStart(0);
    GXSetTmemConfig(2);
    GXInitState();
    return &sFirstFifo;
}

/* What a program can set, as it is at first. */
static void GXInitState(void) {
    GXRenderModeObj* mode;
    GXTexObj texture;
    Mtx identity;
    GXColor clear = {64, 64, 64, 255};
    GXColor black = {0, 0, 0, 0};
    GXColor white = {255, 255, 255, 255};
    u32 i;
    u8 halfAspect;

    switch (VIGetTvFormat()) {
    case kViNtsc: mode = &gGxModeNtsc; break;
    case kViPal: mode = &gGxModePal; break;
    case kViEurgb60: mode = &gGxModeEurgb60; break;
    case kViMpal: mode = &gGxModeMpal; break;
    default: mode = &gGxModeNtsc; break;
    }

    GXSetCopyClear(clear, 0xFFFFFF);
    GXSetTexCoordGen2(0, 1, 4, 60, 0, 125);
    GXSetTexCoordGen2(1, 1, 5, 60, 0, 125);
    GXSetTexCoordGen2(2, 1, 6, 60, 0, 125);
    GXSetTexCoordGen2(3, 1, 7, 60, 0, 125);
    GXSetTexCoordGen2(4, 1, 8, 60, 0, 125);
    GXSetTexCoordGen2(5, 1, 9, 60, 0, 125);
    GXSetTexCoordGen2(6, 1, 10, 60, 0, 125);
    GXSetTexCoordGen2(7, 1, 11, 60, 0, 125);
    GXSetNumTexGens(1);
    GXClearVtxDesc();
    GXInvalidateVtxCache();
    for (i = 9; i <= 24; i++) GXSetArray(i, gGx, 0);
    for (i = 0; i < 8; i++) GXSetVtxAttrFmtv(i, sFormats);
    GXSetLineWidth(6, 0);
    GXSetPointSize(6, 0);
    GXEnableTexOffsets(0, 0, 0);
    GXEnableTexOffsets(1, 0, 0);
    GXEnableTexOffsets(2, 0, 0);
    GXEnableTexOffsets(3, 0, 0);
    GXEnableTexOffsets(4, 0, 0);
    GXEnableTexOffsets(5, 0, 0);
    GXEnableTexOffsets(6, 0, 0);
    GXEnableTexOffsets(7, 0, 0);

    identity[0][0] = 1.0f;
    identity[0][1] = 0.0f;
    identity[0][2] = 0.0f;
    identity[0][3] = 0.0f;
    identity[1][0] = 0.0f;
    identity[1][1] = 1.0f;
    identity[1][2] = 0.0f;
    identity[1][3] = 0.0f;
    identity[2][0] = 0.0f;
    identity[2][1] = 0.0f;
    identity[2][2] = 1.0f;
    identity[2][3] = 0.0f;
    GXLoadPosMtxImm(identity, 0);
    GXLoadNrmMtxImm(identity, 0);
    GXSetCurrentMtx(0);
    GXLoadTexMtxImm(identity, 60, 0);
    GXLoadTexMtxImm(identity, 125, 0);
    GXSetViewport(0.0f, 0.0f, mode->mWidth, mode->mCopiedHeight, 0.0f, 1.0f);
    GXSetProjectionv(sProjection);

    GXSetCoPlanar(0);
    GXSetCullMode(2);
    GXSetClipMode(0);
    GXSetScissor(0, 0, mode->mWidth, mode->mHeight);
    GXSetScissorBoxOffset(0, 0);
    GXSetNumChans(0);
    GXSetChanCtrl(4, 0, 0, 1, 0, 0, 2);
    GXSetChanAmbColor(4, black);
    GXSetChanMatColor(4, white);
    GXSetChanCtrl(5, 0, 0, 1, 0, 0, 2);
    GXSetChanAmbColor(5, black);
    GXSetChanMatColor(5, white);

    GXInvalidateTexAll();
    GXSetTexRegionCallback(GXDefaultTexRegion);
    GXSetTlutRegionCallback(GXDefaultTlutRegion);
    GXInitTexObj(&texture, sWhite, 4, 4, 3, 0, 0, 0);
    GXLoadTexObj(&texture, 0);
    GXLoadTexObj(&texture, 1);
    GXLoadTexObj(&texture, 2);
    GXLoadTexObj(&texture, 3);
    GXLoadTexObj(&texture, 4);
    GXLoadTexObj(&texture, 5);
    GXLoadTexObj(&texture, 6);
    GXLoadTexObj(&texture, 7);

    GXSetTevOrder(0, 0, 0, 4);
    GXSetTevOrder(1, 1, 1, 4);
    GXSetTevOrder(2, 2, 2, 4);
    GXSetTevOrder(3, 3, 3, 4);
    GXSetTevOrder(4, 4, 4, 4);
    GXSetTevOrder(5, 5, 5, 4);
    GXSetTevOrder(6, 6, 6, 4);
    GXSetTevOrder(7, 7, 7, 4);
    GXSetTevOrder(8, 255, 255, 255);
    GXSetTevOrder(9, 255, 255, 255);
    GXSetTevOrder(10, 255, 255, 255);
    GXSetTevOrder(11, 255, 255, 255);
    GXSetTevOrder(12, 255, 255, 255);
    GXSetTevOrder(13, 255, 255, 255);
    GXSetTevOrder(14, 255, 255, 255);
    GXSetTevOrder(15, 255, 255, 255);
    GXSetNumTevStages(1);
    GXSetTevOp(0, 3);
    GXSetAlphaCompare(7, 0, 0, 7, 0);
    GXSetZTexture(0, 17, 0);
    for (i = 0; i < 16; i++) {
        GXSetTevKColorSel(i, 6);
        GXSetTevKAlphaSel(i, 0);
        GXSetTevSwapMode(i, 0, 0);
    }
    GXSetTevSwapModeTable(0, 0, 1, 2, 3);
    GXSetTevSwapModeTable(1, 0, 0, 0, 3);
    GXSetTevSwapModeTable(2, 1, 1, 1, 3);
    GXSetTevSwapModeTable(3, 2, 2, 2, 3);
    for (i = 0; i < 16; i++) GXSetTevDirect(i);
    GXSetNumIndStages(0);
    GXSetIndTexCoordScale(0, 0, 0);
    GXSetIndTexCoordScale(1, 0, 0);
    GXSetIndTexCoordScale(2, 0, 0);
    GXSetIndTexCoordScale(3, 0, 0);

    GXSetFog(0, 0.0f, 1.0f, 0.1f, 1.0f, black);
    GXSetFogRangeAdj(0, 0, NULL);
    GXSetBlendMode(0, 4, 5, 0);
    GXSetColorUpdate(1);
    GXSetAlphaUpdate(1);
    GXSetZMode(1, 3, 1);
    GXSetZCompLoc(1);
    GXSetDither(1);
    GXSetDstAlpha(0, 0);
    GXSetPixelFmt(0, 0);
    GXSetFieldMask(1, 1);
    if (mode->mShownHeight == 2 * mode->mCopiedHeight) {
        halfAspect = 1;
    } else {
        halfAspect = 0;
    }
    GXSetFieldMode(mode->mFieldRendering, halfAspect);

    GXSetDispCopySrc(0, 0, mode->mWidth, mode->mHeight);
    GXSetDispCopyDst(mode->mWidth, mode->mHeight);
    GXSetDispCopyYScale((f32)mode->mCopiedHeight / (f32)mode->mHeight);
    GXSetCopyClamp(3);
    GXSetCopyFilter(mode->mAntialias, mode->mPattern, 1, mode->mFilter);
    GXSetDispCopyGamma(0);
    GXSetDispCopyFrame2Field(0);
    GXClearBoundingBox();

    GXPokeColorUpdate(1);
    GXPokeAlphaUpdate(1);
    GXPokeDither(0);
    GXPokeBlendMode(0, 0, 1, 15);
    GXPokeAlphaMode(7, 0);
    GXPokeAlphaRead(1);
    GXPokeDstAlpha(0, 0);
    GXPokeZMode(1, 7, 1);
    GXSetGPMetric(35, 22);
    GXClearGPMetric();
}
