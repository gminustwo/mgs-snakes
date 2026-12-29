#include "Runtime/Convert.h"
#include "Sdk/GXCommand.h"
#include "Sdk/VI.h"

/* Copies of the finished picture: for the screen (Disp) and into textures. */

/* 640 by 480 or 528, interlaced; every sample in the middle of its pixel, the lines smoothed */
#define ALL_MIDDLE {{6, 6}, {6, 6}, {6, 6}, {6, 6}, {6, 6}, {6, 6}, {6, 6}, {6, 6}, {6, 6}, {6, 6}, {6, 6}, {6, 6}}
#define SMOOTH {8, 8, 10, 12, 10, 8, 8}

GXRenderModeObj gGxModeNtsc = {0, 640, 480, 480, 40, 0, 640, 480, 1, 0, 0, ALL_MIDDLE, SMOOTH};
GXRenderModeObj gGxModeMpal = {8, 640, 480, 480, 40, 0, 640, 480, 1, 0, 0, ALL_MIDDLE, SMOOTH};
GXRenderModeObj gGxModePal = {4, 640, 528, 528, 40, 23, 640, 528, 1, 0, 0, ALL_MIDDLE, SMOOTH};
GXRenderModeObj gGxModeEurgb60 = {20, 640, 480, 480, 40, 0, 640, 480, 1, 0, 0, ALL_MIDDLE, SMOOTH};

#define SET_RECT(source, size, left, top, width, height)    \
    do {                                                    \
        (source) = 0;                                       \
        SetBits(source, 10, 0, left);                       \
        SetBits(source, 10, 10, top);                       \
        SetNumber(source, 0x49);                            \
        (size) = 0;                                         \
        SetBits(size, 10, 0, (width) - 1);                  \
        SetBits(size, 10, 10, (height) - 1);                \
        SetNumber(size, 0x4A);                              \
    } while (0)

void GXSetDispCopySrc(u16 left, u16 top, u16 width, u16 height) {
    SET_RECT(gGx->mDispSource, gGx->mDispSize, left, top, width, height);
}

void GXSetTexCopySrc(u16 left, u16 top, u16 width, u16 height) {
    SET_RECT(gGx->mCopySource, gGx->mCopySize, left, top, width, height);
}

void GXSetDispCopyDst(u16 width, u16 height) {
    u16 stride = width * 2;
    gGx->mDispStride = 0;
    SetBits(gGx->mDispStride, 10, 0, stride >> 5);
    SetNumber(gGx->mDispStride, 0x4D);
}

void GXSetTexCopyDst(u16 width, u16 height, s32 format, u8 mipmap) {
    u32 across, down, planes;
    u32 kind = format & 0xF;
    gGx->mCopyIsDepth = 0;
    if (format == 0x13) kind = 11;
    switch (format) {
    case 0:                                 /* gray */
    case 1:
    case 2:
    case 3:
    case 0x26:
        SetBits(gGx->mCopyControl, 2, 15, 3);
        break;
    default:
        SetBits(gGx->mCopyControl, 2, 15, 2);
        break;
    }
    gGx->mCopyIsDepth = (format & 0x10) == 0x10;
    MoveBits(gGx->mCopyControl, 1, 3, kind, 3);
    kind = kind & 7;
    GXCountTiles(format, width, height, &across, &down, &planes);
    gGx->mCopyStride = 0;
    SetBits(gGx->mCopyStride, 10, 0, across * planes);
    SetNumber(gGx->mCopyStride, 0x4D);
    SetBits(gGx->mCopyControl, 1, 9, mipmap);
    SetBits(gGx->mCopyControl, 3, 4, kind);
}

void GXSetDispCopyFrame2Field(s32 fields) {
    SetBits(gGx->mDispControl, 2, 12, fields);
    SetBits(gGx->mCopyControl, 2, 12, 0);
}

void GXSetCopyClamp(s32 clamp) {
    u8 top = (clamp & 1) == 1;
    u8 bottom = (clamp & 2) == 2;
    SetBits(gGx->mDispControl, 1, 0, top);
    SetBits(gGx->mDispControl, 1, 1, bottom);
    SetBits(gGx->mCopyControl, 1, 0, top);
    SetBits(gGx->mCopyControl, 1, 1, bottom);
}

/* The chip skips through the lines in steps of step / 256. */
static inline u32 CountLines(u32 height, u32 step) {
    u32 lines = (height - 1) * 256 / step + 1;
    u32 odd = step;
    if (step > 0x80 && step < 0x100) {
        while (!(odd & 1)) odd >>= 1;
        if (height % odd == 0) lines++;
    }
    if (lines > 1024) lines = 1024;
    return lines;
}

u32 GXSetDispCopyYScale(f32 scale) {
    u32 step = TO_U32(256.0f / scale) & 0x1FF;
    u8 scaled = step != 256;
    u32 word = 0;
    u32 height;
    SetBits(word, 9, 0, step);
    SetNumber(word, 0x4E);
    SendBp(word);
    gGx->mXfLast = 0;
    SetBits(gGx->mDispControl, 1, 10, scaled);
    height = (gGx->mDispSize >> 10 & 0x3FF) + 1;
    return CountLines(height, step);
}

void GXSetCopyClear(GXColor color, u32 depth) {
    u32 word = 0;
    SetBits(word, 8, 0, color.r);
    SetBits(word, 8, 8, color.a);
    SetNumber(word, 0x4F);
    SendBp(word);
    word = 0;
    SetBits(word, 8, 0, color.b);
    SetBits(word, 8, 8, color.g);
    SetNumber(word, 0x50);
    SendBp(word);
    word = 0;
    SetBits(word, 24, 0, depth);
    SetNumber(word, 0x51);
    SendBp(word);
    gGx->mXfLast = 0;
}

void GXSetCopyFilter(u8 antialias, u8 samples[12][2], u8 filter, u8 rows[7]) {
    u32 words[4];
    u32 low, high;
    if (antialias) {
        words[0] = 0;
        SetBits(words[0], 4, 0, samples[0][0]);
        SetBits(words[0], 4, 4, samples[0][1]);
        SetBits(words[0], 4, 8, samples[1][0]);
        SetBits(words[0], 4, 12, samples[1][1]);
        SetBits(words[0], 4, 16, samples[2][0]);
        SetBits(words[0], 4, 20, samples[2][1]);
        SetNumber(words[0], 1);
        words[1] = 0;
        SetBits(words[1], 4, 0, samples[3][0]);
        SetBits(words[1], 4, 4, samples[3][1]);
        SetBits(words[1], 4, 8, samples[4][0]);
        SetBits(words[1], 4, 12, samples[4][1]);
        SetBits(words[1], 4, 16, samples[5][0]);
        SetBits(words[1], 4, 20, samples[5][1]);
        SetNumber(words[1], 2);
        words[2] = 0;
        SetBits(words[2], 4, 0, samples[6][0]);
        SetBits(words[2], 4, 4, samples[6][1]);
        SetBits(words[2], 4, 8, samples[7][0]);
        SetBits(words[2], 4, 12, samples[7][1]);
        SetBits(words[2], 4, 16, samples[8][0]);
        SetBits(words[2], 4, 20, samples[8][1]);
        SetNumber(words[2], 3);
        words[3] = 0;
        SetBits(words[3], 4, 0, samples[9][0]);
        SetBits(words[3], 4, 4, samples[9][1]);
        SetBits(words[3], 4, 8, samples[10][0]);
        SetBits(words[3], 4, 12, samples[10][1]);
        SetBits(words[3], 4, 16, samples[11][0]);
        SetBits(words[3], 4, 20, samples[11][1]);
        SetNumber(words[3], 4);
    } else {                                /* all in the middle */
        words[0] = 0x01666666;
        words[1] = 0x02666666;
        words[2] = 0x03666666;
        words[3] = 0x04666666;
    }
    SendBp(words[0]);
    SendBp(words[1]);
    SendBp(words[2]);
    SendBp(words[3]);
    low = 0;
    SetNumber(low, 0x53);
    high = 0;
    SetNumber(high, 0x54);
    if (filter) {
        SetBits(low, 6, 0, rows[0]);
        SetBits(low, 6, 6, rows[1]);
        SetBits(low, 6, 12, rows[2]);
        SetBits(low, 6, 18, rows[3]);
        SetBits(high, 6, 0, rows[4]);
        SetBits(high, 6, 6, rows[5]);
        SetBits(high, 6, 12, rows[6]);
    } else {                                /* the line itself only */
        SetBits(low, 6, 0, 0);
        SetBits(low, 6, 6, 0);
        SetBits(low, 6, 12, 21);
        SetBits(low, 6, 18, 22);
        SetBits(high, 6, 0, 21);
        SetBits(high, 6, 6, 0);
        SetBits(high, 6, 12, 0);
    }
    SendBp(low);
    SendBp(high);
    gGx->mXfLast = 0;
}

void GXSetDispCopyGamma(s32 gamma) {
    SetBits(gGx->mDispControl, 2, 7, gamma);
}

/* The chip clears what it copied, but only what it may write to. */
#define ALLOW_CLEAR()                       \
    do {                                    \
        u32 word = gGx->mDepth;             \
        SetBits(word, 1, 0, 1);             \
        SetBits(word, 3, 1, 7);             \
        SendBp(word);                       \
        word = gGx->mBlend;                 \
        SetBits(word, 1, 0, 0);             \
        SetBits(word, 1, 1, 0);             \
        SendBp(word);                       \
    } while (0)

void GXCopyDisp(void* to, u8 clear) {
    u32 word;
    u8 changed;
    if (clear) ALLOW_CLEAR();
    changed = 0;
    if ((clear || (gGx->mPixel & 7) == 3) && (gGx->mPixel >> 6 & 1) == 1) {
        changed = 1;
        word = gGx->mPixel;
        SetBits(word, 1, 6, 0);
        SendBp(word);
    }
    SendBp(gGx->mDispSource);
    SendBp(gGx->mDispSize);
    SendBp(gGx->mDispStride);
    word = 0;
    MoveBits(word, 21, 0, (u32)to, 5);
    SetNumber(word, 0x4B);
    SendBp(word);
    SetBits(gGx->mDispControl, 1, 11, clear);
    SetBits(gGx->mDispControl, 1, 14, 1);
    SetNumber(gGx->mDispControl, 0x52);
    SendBp(gGx->mDispControl);
    if (clear) {
        SendBp(gGx->mDepth);
        SendBp(gGx->mBlend);
    }
    if (changed) SendBp(gGx->mPixel);
    gGx->mXfLast = 0;
}

void GXCopyTex(void* to, u8 clear) {
    u32 mode, address;
    u8 changed;
    if (clear) ALLOW_CLEAR();
    changed = 0;
    mode = gGx->mPixel;
    if (gGx->mCopyIsDepth && (mode & 7) != 3) {
        changed = 1;
        SetBits(mode, 3, 0, 3);
    }
    if ((clear || (mode & 7) == 3) && (mode >> 6 & 1) == 1) {
        changed = 1;
        SetBits(mode, 1, 6, 0);
    }
    if (changed) SendBp(mode);
    SendBp(gGx->mCopySource);
    SendBp(gGx->mCopySize);
    SendBp(gGx->mCopyStride);
    address = 0;
    MoveBits(address, 21, 0, (u32)to, 5);
    SetNumber(address, 0x4B);
    SendBp(address);
    SetBits(gGx->mCopyControl, 1, 11, clear);
    SetBits(gGx->mCopyControl, 1, 14, 0);
    SetNumber(gGx->mCopyControl, 0x52);
    SendBp(gGx->mCopyControl);
    if (clear) {
        SendBp(gGx->mDepth);
        SendBp(gGx->mBlend);
    }
    if (changed) SendBp(gGx->mPixel);
    gGx->mXfLast = 0;
}

void GXClearBoundingBox(void) {
    SendBp(0x550003FF);
    SendBp(0x560003FF);
    gGx->mXfLast = 0;
}
