#include "Sdk/GXCommand.h"

#include "Runtime/Math.h"

/* Lights, and how they and the vertices' colors come together. */

#ifndef __MWERKS__
#define __frsqrte __builtin_ppc_frsqrte
static inline s32 __cntlzw(u32 x) { return x ? __builtin_clz(x) : 32; }
#endif

void GXInitLightAttn(GXLightObj* light, f32 a0, f32 a1, f32 a2, f32 k0, f32 k1, f32 k2) {
    light->mAngle[0] = a0;
    light->mAngle[1] = a1;
    light->mAngle[2] = a2;
    light->mDistance[0] = k0;
    light->mDistance[1] = k1;
    light->mDistance[2] = k2;
}

void GXInitLightAttnA(GXLightObj* light, f32 a0, f32 a1, f32 a2) {
    light->mAngle[0] = a0;
    light->mAngle[1] = a1;
    light->mAngle[2] = a2;
}

void GXInitLightAttnK(GXLightObj* light, f32 k0, f32 k1, f32 k2) {
    light->mDistance[0] = k0;
    light->mDistance[1] = k1;
    light->mDistance[2] = k2;
}

void GXInitLightSpot(GXLightObj* light, f32 cutoff, s32 kind) {
    f32 a0, a1, a2;
    f32 edge, factor;
    if (cutoff <= 0.0f || cutoff > 90.0f) kind = 0;
    edge = CosFloat(3.14159265f * cutoff / 180.0f);
    switch (kind) {
    case 1:                                             /* the same all over */
        a0 = -1000.0f * edge;
        a1 = 1000.0f;
        a2 = 0.0f;
        break;
    case 2:                                             /* cosine */
        factor = 1.0f / (1.0f - edge);
        a0 = -edge * factor;
        a1 = factor;
        a2 = 0.0f;
        break;
    case 3:                                             /* its square */
        factor = 1.0f / (1.0f - edge);
        a0 = 0.0f;
        a1 = -edge * factor;
        a2 = factor;
        break;
    case 4:                                             /* sharp */
        factor = 1.0f / ((1.0f - edge) * (1.0f - edge));
        a0 = factor * (edge * (edge - 2.0f));
        a1 = 2.0f * factor;
        a2 = -factor;
        break;
    case 5:                                             /* rings */
        factor = 1.0f / ((1.0f - edge) * (1.0f - edge));
        a2 = -4.0f * factor;
        a0 = a2 * edge;
        a1 = 4.0f * (1.0f + edge) * factor;
        break;
    case 6:
        factor = 1.0f / ((1.0f - edge) * (1.0f - edge));
        a0 = 1.0f - 2.0f * edge * edge * factor;
        a1 = 4.0f * edge * factor;
        a2 = -2.0f * factor;
        break;
    case 0:
    default:                                            /* no edge */
        a0 = 1.0f;
        a1 = 0.0f;
        a2 = 0.0f;
        break;
    }
    light->mAngle[0] = a0;
    light->mAngle[1] = a1;
    light->mAngle[2] = a2;
}

void GXInitLightDistAttn(GXLightObj* light, f32 distance, f32 brightness, s32 kind) {
    f32 k0, k1, k2;
    if (distance < 0.0f) kind = 0;
    if (brightness <= 0.0f || brightness >= 1.0f) kind = 0;
    switch (kind) {
    case 1:                                             /* gentle */
        k0 = 1.0f;
        k1 = (1.0f - brightness) / (brightness * distance);
        k2 = 0.0f;
        break;
    case 2:                                             /* medium */
        k0 = 1.0f;
        k1 = 0.5f * (1.0f - brightness) / (brightness * distance);
        k2 = 0.5f * (1.0f - brightness) / (brightness * distance * distance);
        break;
    case 3:                                             /* steep */
        k0 = 1.0f;
        k1 = 0.0f;
        k2 = (1.0f - brightness) / (brightness * distance * distance);
        break;
    case 0:
    default:
        k0 = 1.0f;
        k1 = 0.0f;
        k2 = 0.0f;
        break;
    }
    light->mDistance[0] = k0;
    light->mDistance[1] = k1;
    light->mDistance[2] = k2;
}

void GXInitLightPos(GXLightObj* light, f32 x, f32 y, f32 z) {
    light->mPosition[0] = x;
    light->mPosition[1] = y;
    light->mPosition[2] = z;
}

void GXInitLightDir(GXLightObj* light, f32 x, f32 y, f32 z) {
    light->mWay[0] = -x;
    light->mWay[1] = -y;
    light->mWay[2] = -z;
}

/* Three steps of Newton's from the processor's estimate of 1 / root. */
static inline f32 Root(f32 x) {
    volatile f32 y;
    if (x > 0.0f) {
        f64 guess = __frsqrte((f64)x);
        guess = 0.5 * guess * (3.0 - guess * guess * x);
        guess = 0.5 * guess * (3.0 - guess * guess * x);
        guess = 0.5 * guess * (3.0 - guess * guess * x);
        y = (f32)(x * guess);
        return y;
    }
    return x;
}

/* The way is halfway between the light's and the eye's; the light lies far off. */
void GXInitSpecularDir(GXLightObj* light, f32 x, f32 y, f32 z) {
    f32 length, halfX, halfY, halfZ;
    halfX = -x;
    halfY = -y;
    halfZ = -z + 1.0f;
    length = halfX * halfX + halfY * halfY + halfZ * halfZ;
    if (length != 0.0f) length = 1.0f / Root(length);
    light->mWay[0] = halfX * length;
    light->mWay[1] = halfY * length;
    light->mWay[2] = halfZ * length;
    light->mPosition[0] = -1.0e18f * x;
    light->mPosition[1] = -1.0e18f * y;
    light->mPosition[2] = -1.0e18f * z;
}

void GXInitLightColor(GXLightObj* light, GXColor color) {
    light->mColor = *(u32*)&color;
}

/* The three words in front go as zeros. */
#ifdef __MWERKS__
static inline void SendLight(register const GXLightObj* light, register volatile void* to) {
    register u32 none, color;
    register f32 at0, at1, at2, at3, at4, at5;
    asm {
        lwz color, 12(light)
        xor none, none, none
        psq_l at0, 16(light), 0, 0
        psq_l at1, 24(light), 0, 0
        psq_l at2, 32(light), 0, 0
        psq_l at3, 40(light), 0, 0
        psq_l at4, 48(light), 0, 0
        psq_l at5, 56(light), 0, 0
        stw none, 0(to)
        stw none, 0(to)
        stw none, 0(to)
        stw color, 0(to)
        psq_st at0, 0(to), 0, 0
        psq_st at1, 0(to), 0, 0
        psq_st at2, 0(to), 0, 0
        psq_st at3, 0(to), 0, 0
        psq_st at4, 0(to), 0, 0
        psq_st at5, 0(to), 0, 0
    }
}
#else
static inline void SendLight(const GXLightObj* light, volatile void* to) {
    const f32* from = light->mAngle;
    s32 i;
    for (i = 0; i < 3; i++) *(volatile u32*)to = 0;
    *(volatile u32*)to = light->mColor;
    for (i = 0; i < 12; i++) *(volatile f32*)to = from[i];
}
#endif

/* which: a bit for each of the eight. */
void GXLoadLightObjImm(GXLightObj* light, s32 which) {
    u32 at = (31 - __cntlzw(which) & 7) * 16 + 0x600;
    gGxFifo.mU8 = kLoadXf;
    gGxFifo.mU32 = at | 0xF0000;
    SendLight(light, &gGxFifo);
    gGx->mXfLast = 1;
}

/* The two channels' colors: 0 and 1 the color alone, 2 and 3 alpha alone, 4 and 5 both. */
void GXSetChanAmbColor(s32 channel, GXColor color) {
    u32 word, old;
    u32 number;
    switch (channel) {
    case 0:
        number = 0;
        old = gGx->mAmbient[0];
        word = __rlwimi(*(u32*)&color & ~0xFF, old, 0, 24, 31);
        break;
    case 1:
        number = 1;
        old = gGx->mAmbient[1];
        word = __rlwimi(*(u32*)&color & ~0xFF, old, 0, 24, 31);
        break;
    case 2:
        number = 0;
        word = gGx->mAmbient[0];
        SetBits(word, 8, 0, color.a);
        break;
    case 3:
        number = 1;
        word = gGx->mAmbient[1];
        SetBits(word, 8, 0, color.a);
        break;
    case 4:
        number = 0;
        word = *(u32*)&color;
        break;
    case 5:
        number = 1;
        word = *(u32*)&color;
        break;
    default:
        return;
    }
    SendXf(number + 0x100A, word);
    gGx->mXfLast = 1;
    gGx->mAmbient[number] = word;
}

void GXSetChanMatColor(s32 channel, GXColor color) {
    u32 word, old;
    u32 number;
    switch (channel) {
    case 0:
        number = 0;
        old = gGx->mMaterial[0];
        word = __rlwimi(*(u32*)&color & ~0xFF, old, 0, 24, 31);
        break;
    case 1:
        number = 1;
        old = gGx->mMaterial[1];
        word = __rlwimi(*(u32*)&color & ~0xFF, old, 0, 24, 31);
        break;
    case 2:
        number = 0;
        word = gGx->mMaterial[0];
        SetBits(word, 8, 0, color.a);
        break;
    case 3:
        number = 1;
        word = gGx->mMaterial[1];
        SetBits(word, 8, 0, color.a);
        break;
    case 4:
        number = 0;
        word = *(u32*)&color;
        break;
    case 5:
        number = 1;
        word = *(u32*)&color;
        break;
    default:
        return;
    }
    SendXf(number + 0x100C, word);
    gGx->mXfLast = 1;
    gGx->mMaterial[number] = word;
}

void GXSetNumChans(u8 count) {
    SetBits(gGx->mGenMode, 3, 4, count);
    SendXf(0x1009, count);
    gGx->mDirty |= 4;
}

void GXSetChanCtrl(s32 channel, u8 enable, s32 ambient, s32 material, u32 lights, s32 diffuse, s32 attenuation) {
    u32 number = channel & 3;
    u32 word = 0;
    SetBits(word, 1, 1, enable);
    SetBits(word, 1, 0, material);
    SetBits(word, 1, 6, ambient);
    if (attenuation == 0) diffuse = 0;
    SetBits(word, 2, 7, diffuse);
    SetBits(word, 1, 9, attenuation != 2);
    SetBits(word, 1, 10, attenuation != 0);
    word = (word & ~0x3C) | (lights & 0xF) << 2;
    word = (word & ~0x7800) | (lights >> 4 & 0xF) << 11;
    SendXf(number + 0x100E, word);
    if (channel == 4) {                                 /* its alpha too */
        SendXf(0x1010, word);
    } else if (channel == 5) {
        SendXf(0x1011, word);
    }
    gGx->mXfLast = 1;
}
