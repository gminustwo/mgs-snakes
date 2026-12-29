#include "Sdk/GXCommand.h"

/* Starting to draw, and how lines, points and triangles become pixels. */

void GXSendDirty(void) {
    u32 dirty = gGx->mDirty;
    if (dirty & 1) GXSendTexSizes();
    if (dirty & 2) GXSendIndirectMask();
    if (dirty & 4) GXSendGenMode();
    if (dirty & 8) GXSendVertexParts();
    if (dirty & 0x10) GXSendVertexFormats();
    if (dirty & 0x18) GXUpdateVertexSize();
    gGx->mDirty = 0;
}

void GXBegin(s32 kind, s32 format, u16 count) {
    u32 dirty = gGx->mDirty;
    if (dirty != 0) {
        if (dirty & 1) GXSendTexSizes();
        if (dirty & 2) GXSendIndirectMask();
        if (dirty & 4) GXSendGenMode();
        if (dirty & 8) GXSendVertexParts();
        if (dirty & 0x10) GXSendVertexFormats();
        if (dirty & 0x18) GXUpdateVertexSize();
        gGx->mDirty = 0;
    }
    /* mNoVertices and mXfLast in one */
    if (*(u32*)&gGx->mNoVertices == 0) GXSendEmptyVertices();
    gGxFifo.mU8 = format | kind;
    gGxFifo.mU16 = count;
}

/* Triangles without a size: the chip's way to finish what came before. */
void GXSendEmptyVertices(void) {
    u32 i;
    u32 size = gGx->mFlushVertices * gGx->mVertexSize;
    gGxFifo.mU8 = 0x98;
    gGxFifo.mU16 = gGx->mFlushVertices;
    for (i = 0; i < size; i += 4) gGxFifo.mU32 = 0;
    gGx->mXfLast = 1;
}

void GXSetLineWidth(u8 width, s32 texture) {
    SetBits(gGx->mLineSize, 8, 0, width);
    SetBits(gGx->mLineSize, 3, 16, texture);
    SendBp(gGx->mLineSize);
    gGx->mXfLast = 0;
}

void GXSetPointSize(u8 size, s32 texture) {
    SetBits(gGx->mLineSize, 8, 8, size);
    SetBits(gGx->mLineSize, 3, 19, texture);
    SendBp(gGx->mLineSize);
    gGx->mXfLast = 0;
}

void GXEnableTexOffsets(s32 coord, u8 lines, u8 points) {
    SetBits(gGx->mTexSizeS[coord], 1, 18, lines);
    SetBits(gGx->mTexSizeS[coord], 1, 19, points);
    SendBp(gGx->mTexSizeS[coord]);
    gGx->mXfLast = 0;
}

/* The chip has front and back the other way around. */
void GXSetCullMode(s32 mode) {
    switch (mode) {
    case 1: mode = 2; break;
    case 2: mode = 1; break;
    }
    SetBits(gGx->mGenMode, 2, 14, mode);
    gGx->mDirty |= 4;
}

void GXGetCullMode(s32* mode) {
    s32 is = gGx->mGenMode >> 14 & 3;
    switch (is) {
    case 1: *mode = 2; break;
    case 2: *mode = 1; break;
    default: *mode = is; break;
    }
}

void GXSetCoPlanar(u8 on) {
    SetBits(gGx->mGenMode, 1, 19, on);
    SendBp(0xFE080000);                 /* of the next command only this bit counts */
    SendBp(gGx->mGenMode);
}

void GXSendGenMode(void) {
    SendBp(gGx->mGenMode);
    gGx->mXfLast = 0;
}
