#include "Runtime/Convert.h"
#include "Sdk/GXCommand.h"

/* What becomes of a pixel at last: fog, mixing, depth, and how it is stored. */

/* The fog's floats have 11 bits of the fraction. */
void GXSetFog(s32 kind, f32 start, f32 end, f32 nearest, f32 farthest, GXColor color) {
    f32 scale, offset, middle;
    f32 a, c;
    s32 exponent;
    u32 shift;
    u32 aBits, cBits;
    u32 whole;
    u32 second = 0;
    u32 third = 0;
    u32 fifth = 0;
    u32 first = 0;
    u32 fourth = 0;
    u32 flat = kind >> 3 & 1;           /* without perspective */
    u32 curve = kind & 7;
    if (flat) {
        if (farthest == nearest || end == start) {
            a = 0.0f;
            c = 0.0f;
        } else {
            scale = 1.0f / (end - start);
            a = scale * (farthest - nearest);
            c = scale * (start - nearest);
        }
    } else {
        if (farthest == nearest || end == start) {
            scale = 0.0f;
            middle = 0.5f;
            offset = 0.0f;
        } else {
            scale = farthest * nearest / ((farthest - nearest) * (end - start));
            middle = farthest / (farthest - nearest);
            offset = start / (end - start);
        }
        exponent = 0;
        while (middle > 1.0) {
            middle *= 0.5f;
            exponent++;
        }
        while (middle > 0.0f && middle < 0.5) {
            middle *= 2.0f;
            exponent--;
        }
        shift = exponent + 1;
        a = scale / (f32)(1 << shift);
        whole = TO_U32(8388638.0f * middle);
        c = offset;
        SetBits(second, 24, 0, whole);
        SetNumber(second, 0xEF);
        SetBits(third, 5, 0, shift);
        SetNumber(third, 0xF0);
    }
    aBits = *(u32*)&a;
    cBits = *(u32*)&c;
    SetBits(first, 11, 0, aBits >> 12);
    SetBits(first, 8, 11, aBits >> 23);
    SetBits(first, 1, 19, aBits >> 31);
    SetNumber(first, 0xEE);
    SetBits(fourth, 11, 0, cBits >> 12);
    SetBits(fourth, 8, 11, cBits >> 23);
    SetBits(fourth, 1, 19, cBits >> 31);
    SetBits(fourth, 1, 20, flat);
    SetBits(fourth, 3, 21, curve);
    SetNumber(fourth, 0xF1);
    SetBits(fifth, 8, 0, color.b);
    SetBits(fifth, 8, 8, color.g);
    SetBits(fifth, 8, 16, color.r);
    SetNumber(fifth, 0xF2);
    SendBp(first);
    SendBp(second);
    SendBp(third);
    SendBp(fourth);
    SendBp(fifth);
    gGx->mXfLast = 0;
}

/* The fog's distance is that of the picture's middle column; the table corrects it toward the sides. */
void GXSetFogRangeAdj(u8 on, u16 center, const u16* table) {
    u32 i;
    u32 word;
    if (on) {
        for (i = 0; i < 10; i += 2) {
            word = 0;
            SetBits(word, 12, 0, table[i]);
            SetBits(word, 12, 12, table[i + 1]);
            SetNumber(word, (i >> 1) + 0xE9);
            SendBp(word);
        }
    }
    word = 0;
    SetBits(word, 10, 0, center + 342);
    SetBits(word, 1, 10, on);
    SetNumber(word, 0xE8);
    SendBp(word);
    gGx->mXfLast = 0;
}

void GXSetBlendMode(s32 kind, s32 from, s32 to, s32 op) {
    u32 word = gGx->mBlend;
    SetBits(word, 1, 11, kind == 3);
    SetBits(word, 1, 0, kind);
    SetBits(word, 1, 1, kind == 2);
    SetBits(word, 4, 12, op);
    SetBits(word, 3, 8, from);
    SetBits(word, 3, 5, to);
    SendBp(word);
    gGx->mBlend = word;
    gGx->mXfLast = 0;
}

void GXSetColorUpdate(u8 on) {
    u32 word = gGx->mBlend;
    SetBits(word, 1, 3, on);
    SendBp(word);
    gGx->mBlend = word;
    gGx->mXfLast = 0;
}

void GXSetAlphaUpdate(u8 on) {
    u32 word = gGx->mBlend;
    SetBits(word, 1, 4, on);
    SendBp(word);
    gGx->mBlend = word;
    gGx->mXfLast = 0;
}

void GXSetZMode(u8 compare, s32 function, u8 update) {
    u32 word = gGx->mDepth;
    SetBits(word, 1, 0, compare);
    SetBits(word, 3, 1, function);
    SetBits(word, 1, 4, update);
    SendBp(word);
    gGx->mDepth = word;
    gGx->mXfLast = 0;
}

void GXSetZCompLoc(u8 beforeTexture) {
    SetBits(gGx->mPixel, 1, 6, beforeTexture);
    SendBp(gGx->mPixel);
    gGx->mXfLast = 0;
}

void GXSetPixelFmt(s32 format, s32 zFormat) {
    /* what the chip calls the formats: 4 to 6 are parts of one */
    static u32 sPixelKinds[8] = {0, 1, 2, 3, 4, 4, 4, 5};
    u32 before = gGx->mPixel;
    SetBits(gGx->mPixel, 3, 0, sPixelKinds[format]);
    SetBits(gGx->mPixel, 3, 3, zFormat);
    if (before != gGx->mPixel) {
        SendBp(gGx->mPixel);
        SetBits(gGx->mGenMode, 1, 9, (u8)(format == 2 ? 1 : 0));          /* antialias */
        gGx->mDirty |= 4;
    }
    if (sPixelKinds[format] == 4) {
        SetBits(gGx->mDstAlpha, 2, 9, format - 4);
        SetNumber(gGx->mDstAlpha, 0x42);
        SendBp(gGx->mDstAlpha);
    }
    gGx->mXfLast = 0;
}

void GXSetDither(u8 on) {
    u32 word = gGx->mBlend;
    SetBits(word, 1, 2, on);
    SendBp(word);
    gGx->mBlend = word;
    gGx->mXfLast = 0;
}

void GXSetDstAlpha(u8 on, u8 alpha) {
    u32 word = gGx->mDstAlpha;
    SetBits(word, 8, 0, alpha);
    SetBits(word, 1, 8, on);
    SendBp(word);
    gGx->mDstAlpha = word;
    gGx->mXfLast = 0;
}

void GXSetFieldMask(u8 odd, u8 even) {
    u32 word = 0;
    SetBits(word, 1, 0, even);
    SetBits(word, 1, 1, odd);
    SetNumber(word, 0x44);
    SendBp(word);
    gGx->mXfLast = 0;
}

void GXSetFieldMode(u8 field, u8 halfAspect) {
    SetBits(gGx->mLineSize, 1, 22, halfAspect);
    SendBp(gGx->mLineSize);
    GXFinishBefore();
    SendBp(field | 0x68000000);
    GXFinishBefore();
}
