#include "Sdk/GXCommand.h"

/* Matrices, projection and viewport: the first stage of the chip. */

/* where the transform unit keeps them, in words */
enum { kNormalMatrices = 0x400, kTexMatrices = 0x500, kFirstTexMatrix = 64 };

/* A point through the matrix, the projection and the viewport, all on the processor. */
void GXProject(f32 x, f32 y, f32 z, Mtx matrix, const f32* projection, const f32* viewport, f32* toX, f32* toY, f32* toZ) {
    f32 atX, atY, atZ, clipX, clipY, clipZ, scale;
    atX = matrix[0][3] + (matrix[0][2] * z + (matrix[0][0] * x + matrix[0][1] * y));
    atY = matrix[1][3] + (matrix[1][2] * z + (matrix[1][0] * x + matrix[1][1] * y));
    atZ = matrix[2][3] + (matrix[2][2] * z + (matrix[2][0] * x + matrix[2][1] * y));
    if (projection[0] == 0.0f) {
        clipX = atX * projection[1] + atZ * projection[2];
        clipY = atY * projection[3] + atZ * projection[4];
        clipZ = projection[6] + atZ * projection[5];
        scale = 1.0f / -atZ;
    } else {
        clipX = projection[2] + atX * projection[1];
        clipY = projection[4] + atY * projection[3];
        clipZ = projection[6] + atZ * projection[5];
        scale = 1.0f;
    }
    *toX = viewport[2] / 2.0f + (viewport[0] + scale * (clipX * viewport[2] / 2.0f));
    *toY = viewport[3] / 2.0f + (viewport[1] + scale * (-clipY * viewport[3] / 2.0f));
    *toZ = viewport[5] + scale * (clipZ * (viewport[5] - viewport[4]));
}

/* Two numbers at a time: into the commands, or from one place to another. */
#ifdef __MWERKS__
static inline void SendSix(register const f32* from, register volatile void* to) {
    register f32 a, b, c;
    asm {
        psq_l a, 0(from), 0, 0
        psq_l b, 8(from), 0, 0
        psq_l c, 16(from), 0, 0
        psq_st a, 0(to), 0, 0
        psq_st b, 0(to), 0, 0
        psq_st c, 0(to), 0, 0
    }
}
static inline void CopySix(register const f32* from, register f32* to) {
    register f32 a, b, c;
    asm {
        psq_l a, 0(from), 0, 0
        psq_l b, 8(from), 0, 0
        psq_l c, 16(from), 0, 0
        psq_st a, 0(to), 0, 0
        psq_st b, 8(to), 0, 0
        psq_st c, 16(to), 0, 0
    }
}
static inline void SendMatrix4x3(register f32 (*matrix)[4], register volatile void* to) {
    register f32 a, b, c, d, e, f;
    asm {
        psq_l a, 0(matrix), 0, 0
        psq_l b, 8(matrix), 0, 0
        psq_l c, 16(matrix), 0, 0
        psq_l d, 24(matrix), 0, 0
        psq_l e, 32(matrix), 0, 0
        psq_l f, 40(matrix), 0, 0
        psq_st a, 0(to), 0, 0
        psq_st b, 0(to), 0, 0
        psq_st c, 0(to), 0, 0
        psq_st d, 0(to), 0, 0
        psq_st e, 0(to), 0, 0
        psq_st f, 0(to), 0, 0
    }
}
static inline void SendMatrix3x3(register f32 (*matrix)[4], register volatile void* to) {
    register f32 a, b, c, d, e, f;
    asm {
        psq_l a, 0(matrix), 0, 0
        lfs b, 8(matrix)
        psq_l c, 16(matrix), 0, 0
        lfs d, 24(matrix)
        psq_l e, 32(matrix), 0, 0
        lfs f, 40(matrix)
        psq_st a, 0(to), 0, 0
        stfs b, 0(to)
        psq_st c, 0(to), 0, 0
        stfs d, 0(to)
        psq_st e, 0(to), 0, 0
        stfs f, 0(to)
    }
}
static inline void SendMatrix4x2(register f32 (*matrix)[4], register volatile void* to) {
    register f32 a, b, c, d;
    asm {
        psq_l a, 0(matrix), 0, 0
        psq_l b, 8(matrix), 0, 0
        psq_l c, 16(matrix), 0, 0
        psq_l d, 24(matrix), 0, 0
        psq_st a, 0(to), 0, 0
        psq_st b, 0(to), 0, 0
        psq_st c, 0(to), 0, 0
        psq_st d, 0(to), 0, 0
    }
}
#else
static inline void SendRows(f32 (*matrix)[4], s32 rows, s32 columns, volatile void* to) {
    s32 row, column;
    for (row = 0; row < rows; row++) {
        for (column = 0; column < columns; column++) *(volatile f32*)to = matrix[row][column];
    }
}
static inline void SendSix(const f32* from, volatile void* to) {
    s32 i;
    for (i = 0; i < 6; i++) *(volatile f32*)to = from[i];
}
static inline void CopySix(const f32* from, f32* to) {
    s32 i;
    for (i = 0; i < 6; i++) to[i] = from[i];
}
static inline void SendMatrix4x3(f32 (*matrix)[4], volatile void* to) { SendRows(matrix, 3, 4, to); }
static inline void SendMatrix3x3(f32 (*matrix)[4], volatile void* to) { SendRows(matrix, 3, 3, to); }
static inline void SendMatrix4x2(f32 (*matrix)[4], volatile void* to) { SendRows(matrix, 2, 4, to); }
#endif

/* 1: without perspective */
void GXSetProjection(f32 matrix[4][4], s32 kind) {
    gGx->mProjectionType = kind;
    gGx->mProjection[0] = matrix[0][0];
    gGx->mProjection[2] = matrix[1][1];
    gGx->mProjection[4] = matrix[2][2];
    gGx->mProjection[5] = matrix[2][3];
    if (kind == 1) {
        gGx->mProjection[1] = matrix[0][3];
        gGx->mProjection[3] = matrix[1][3];
    } else {
        gGx->mProjection[1] = matrix[0][2];
        gGx->mProjection[3] = matrix[1][2];
    }
    gGxFifo.mU8 = kLoadXf;
    gGxFifo.mU32 = 0x61020;
    SendSix(gGx->mProjection, &gGxFifo);
    gGxFifo.mU32 = gGx->mProjectionType;
    gGx->mXfLast = 1;
}

/* As GXGetProjectionv gives it: 0 with perspective, and the six numbers. */
void GXSetProjectionv(const f32* from) {
    gGx->mProjectionType = from[0] == 0.0f ? 0 : 1;
    CopySix(from + 1, gGx->mProjection);
    gGxFifo.mU8 = kLoadXf;
    gGxFifo.mU32 = 0x61020;
    SendSix(gGx->mProjection, &gGxFifo);
    gGxFifo.mU32 = gGx->mProjectionType;
    gGx->mXfLast = 1;
}

void GXGetProjectionv(f32* to) {
    to[0] = gGx->mProjectionType != 0 ? 1.0f : 0.0f;
    CopySix(gGx->mProjection, to + 1);
}

void GXLoadPosMtxImm(Mtx matrix, u32 which) {
    u32 place = which * 4;
    gGxFifo.mU8 = kLoadXf;
    gGxFifo.mU32 = place | 11 << 16;
    SendMatrix4x3(matrix, &gGxFifo);
}

#define SendIndexed(command, index, place, words)                                                                         \
    do {                                                                                                                  \
        u32 word = 0;                                                                                                     \
        SetBits(word, 12, 0, place);                                                                                      \
        SetBits(word, 4, 12, (words) - 1);                                                                                \
        SetBits(word, 16, 16, index);                                                                                     \
        gGxFifo.mU8 = command;                                                                                            \
        gGxFifo.mU32 = word;                                                                                              \
    } while (0)

void GXLoadPosMtxIndx(u16 index, u32 which) {
    SendIndexed(kLoadPositionIndexed, index, which * 4, 12);
}

void GXLoadNrmMtxImm(Mtx matrix, u32 which) {
    u32 place = which * 3 + kNormalMatrices;
    gGxFifo.mU8 = kLoadXf;
    gGxFifo.mU32 = place | 8 << 16;
    SendMatrix3x3(matrix, &gGxFifo);
}

void GXLoadNrmMtxIndx3x3(u16 index, u32 which) {
    SendIndexed(kLoadNormalIndexed, index, which * 3 + kNormalMatrices, 9);
}

void GXSetCurrentMtx(u32 which) {
    SetBits(gGx->mMatrixLow, 6, 0, which);
    GXSendMatrixNumbers(0);
}

/* kind 1: two rows */
void GXLoadTexMtxImm(Mtx matrix, u32 which, s32 kind) {
    u32 place, words, word;
    if (which >= kFirstTexMatrix) {
        place = (which - kFirstTexMatrix) * 4 + kTexMatrices;
    } else {
        place = which * 4;
    }
    words = kind == 1 ? 8 : 12;
    word = place | (words - 1) << 16;
    gGxFifo.mU8 = kLoadXf;
    gGxFifo.mU32 = word;
    if (kind == 0) {
        SendMatrix4x3(matrix, &gGxFifo);
    } else {
        SendMatrix4x2(matrix, &gGxFifo);
    }
}

void GXLoadTexMtxIndx(u16 index, u32 which, s32 kind) {
    u32 place, words;
    if (which >= kFirstTexMatrix) {
        place = (which - kFirstTexMatrix) * 4 + kTexMatrices;
    } else {
        place = which * 4;
    }
    words = kind == 1 ? 8 : 12;
    SendIndexed(kLoadTexIndexed, index, place, words);
}

/* The rasterizer's numbers can't be negative: the picture starts at 342. */
void GXSendViewport(void) {
    f32 scaleX, scaleY, scaleZ, atX, atY, atZ, front, back;
    scaleX = gGx->mViewport[2] / 2.0f;
    scaleY = -gGx->mViewport[3] / 2.0f;
    atX = 342.0f + (gGx->mViewport[0] + gGx->mViewport[2] / 2.0f);
    atY = 342.0f + (gGx->mViewport[1] + gGx->mViewport[3] / 2.0f);
    front = gGx->mViewport[4] * gGx->mDepthScale;
    back = gGx->mViewport[5] * gGx->mDepthScale;
    scaleZ = back - front;
    atZ = back + gGx->mDepthOffset;
    gGxFifo.mU8 = kLoadXf;
    gGxFifo.mU32 = 0x5101A;
    gGxFifo.mF32 = scaleX;
    gGxFifo.mF32 = scaleY;
    gGxFifo.mF32 = scaleZ;
    gGxFifo.mF32 = atX;
    gGxFifo.mF32 = atY;
    gGxFifo.mF32 = atZ;
}

void GXSetViewport(f32 x, f32 y, f32 width, f32 height, f32 zNear, f32 zFar) {
    gGx->mViewport[0] = x;
    gGx->mViewport[1] = y;
    gGx->mViewport[2] = width;
    gGx->mViewport[3] = height;
    gGx->mViewport[4] = zNear;
    gGx->mViewport[5] = zFar;
    GXSendViewport();
    gGx->mXfLast = 1;
}

void GXGetViewportv(f32* to) {
    CopySix(gGx->mViewport, to);
}

void GXSetScissor(u32 x, u32 y, u32 width, u32 height) {
    u32 top, left, bottom, right;
    left = x + 342;
    top = y + 342;
    right = left + width - 1;
    bottom = top + height - 1;
    SetBits(gGx->mScissorLow, 11, 0, top);
    SetBits(gGx->mScissorLow, 11, 12, left);
    SetBits(gGx->mScissorHigh, 11, 0, bottom);
    SetBits(gGx->mScissorHigh, 11, 12, right);
    SendBp(gGx->mScissorLow);
    SendBp(gGx->mScissorHigh);
    gGx->mXfLast = 0;
}

void GXGetScissor(u32* x, u32* y, u32* width, u32* height) {
    u32 top = gGx->mScissorLow & 0x7FF;
    u32 left = (gGx->mScissorLow & 0x7FF000) >> 12;
    u32 bottom = gGx->mScissorHigh & 0x7FF;
    u32 right = (gGx->mScissorHigh & 0x7FF000) >> 12;
    *x = left - 342;
    *y = top - 342;
    *width = right - left + 1;
    *height = bottom - top + 1;
}

void GXSetScissorBoxOffset(s32 x, s32 y) {
    u32 bits = 0;
    u32 left, top;
    left = (u32)(x + 342) >> 1;
    top = (u32)(y + 342) >> 1;
    SetBits(bits, 10, 0, left);
    SetBits(bits, 10, 10, top);
    SetNumber(bits, 0x59);
    SendBp(bits);
    gGx->mXfLast = 0;
}

/* 0: triangles are cut at the edges, 1: not (as in Red Two) */
void GXSetClipMode(s32 mode) {
    SendXf(0x1005, mode);
    gGx->mXfLast = 1;
}

void GXSendMatrixNumbers(s32 attribute) {
    if (attribute < 5) {
        SendCp(0x30, gGx->mMatrixLow);
        SendXf(0x1018, gGx->mMatrixLow);
    } else {
        SendCp(0x40, gGx->mMatrixHigh);
        SendXf(0x1019, gGx->mMatrixHigh);
    }
    gGx->mXfLast = 1;
}
