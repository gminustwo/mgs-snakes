#include "Sdk/GXCommand.h"

#include "Runtime/String.h"

/* Textures, their palettes, and the chip's memory that both are loaded into. */

/* The numbers of the registers for each of the eight textures at a time. */
static u8 sTexMode0Ids[8] = {0x80, 0x81, 0x82, 0x83, 0xA0, 0xA1, 0xA2, 0xA3};
static u8 sTexMode1Ids[8] = {0x84, 0x85, 0x86, 0x87, 0xA4, 0xA5, 0xA6, 0xA7};
static u8 sTexImage0Ids[8] = {0x88, 0x89, 0x8A, 0x8B, 0xA8, 0xA9, 0xAA, 0xAB};
static u8 sTexImage1Ids[8] = {0x8C, 0x8D, 0x8E, 0x8F, 0xAC, 0xAD, 0xAE, 0xAF};
static u8 sTexImage2Ids[8] = {0x90, 0x91, 0x92, 0x93, 0xB0, 0xB1, 0xB2, 0xB3};
static u8 sTexImage3Ids[8] = {0x94, 0x95, 0x96, 0x97, 0xB4, 0xB5, 0xB6, 0xB7};
static u8 sTexTlutIds[8] = {0x98, 0x99, 0x9A, 0x9B, 0xB8, 0xB9, 0xBA, 0xBB};
static u8 sMinFilterBits[6] = {0, 4, 1, 5, 2, 6};

/* The formats by the size of their tiles. Those above 15 are only for copies and depths. */
#define TILES_8_BY_8 0x00: case 0x08: case 0x0E: case 0x20: case 0x30
#define TILES_8_BY_4                                                                                                      \
    0x01: case 0x02: case 0x09: case 0x11: case 0x22: case 0x27: case 0x28: case 0x29: case 0x2A: case 0x39: case 0x3A
#define TILES_4_BY_4                                                                                                      \
    0x03: case 0x04: case 0x05: case 0x06: case 0x0A: case 0x13: case 0x16: case 0x23: case 0x2B: case 0x2C: case 0x3C

#define TilesOf(size, shift) (((size) + (1 << (shift)) - 1) >> (shift))
#define Log2(x) (31 - __cntlzw(x))

#ifndef __MWERKS__
static inline s32 __cntlzw(u32 x) { return x ? __builtin_clz(x) : 32; }
#endif

u32 GXGetTexBufferSize(u16 width, u16 height, u32 format, u8 mipmap, u8 maxLod) {
    u32 across, down, bytes, size, columns, rows, level;
    switch (format) {
    case TILES_8_BY_8:
        across = 3;
        down = 3;
        break;
    case TILES_8_BY_4:
        across = 3;
        down = 2;
        break;
    case TILES_4_BY_4:
        across = 2;
        down = 2;
        break;
    default:
        across = down = 0;
        break;
    }
    if (format == 6 || format == 0x16) {
        bytes = 64;
    } else {
        bytes = 32;
    }
    if (mipmap == 1) {
        size = 0;
        for (level = 0; level < maxLod; level++) {
            columns = TilesOf(width, across);
            rows = TilesOf(height, down);
            size += bytes * (columns * rows);
            if (width == 1 && height == 1) break;
            width = width > 1 ? width >> 1 : 1;
            height = height > 1 ? height >> 1 : 1;
        }
    } else {
        columns = TilesOf(width, across);
        rows = TilesOf(height, down);
        size = bytes * (columns * rows);
    }
    return size;
}

void GXCountTiles(s32 format, u16 width, u16 height, u32* across, u32* down, u32* planes) {
    u32 shiftX, shiftY;
    switch (format) {
    case TILES_8_BY_8:
        shiftX = 3;
        shiftY = 3;
        break;
    case TILES_8_BY_4:
        shiftX = 3;
        shiftY = 2;
        break;
    case TILES_4_BY_4:
        shiftX = 2;
        shiftY = 2;
        break;
    default:
        shiftX = shiftY = 0;
        break;
    }
    if (width == 0) width = 1;
    if (height == 0) height = 1;
    *across = TilesOf(width, shiftX);
    *down = TilesOf(height, shiftY);
    *planes = format == 6 || format == 0x16 ? 2 : 1;
}

void GXInitTexObj(GXTexObj* object, void* image, u16 width, u16 height, s32 format, s32 wrapS, s32 wrapT, u8 mipmap) {
    u32 kind, at, levels, columns, rows;
    u16 across, down;
    GXTexObj* texture;
    texture = object;
    memset(texture, 0, sizeof(GXTexObj));
    SetBits(texture->mMode0, 2, 0, wrapS);
    SetBits(texture->mMode0, 2, 2, wrapT);
    SetBits(texture->mMode0, 1, 4, 1);
    if (mipmap) {
        texture->mFlags |= 1;
        if (format == 8 || format == 9 || format == 10) {
            SetBits(texture->mMode0, 3, 5, 5);
        } else {
            SetBits(texture->mMode0, 3, 5, 6);
        }
        if (width > height) {
            levels = Log2(width);
        } else {
            levels = Log2(height);
        }
        SetBits(texture->mMode1, 8, 8, (u8)(16.0f * levels));
    } else {
        SetBits(texture->mMode0, 3, 5, 4);
    }
    texture->mFormat = format;
    kind = format & 0xF;
    SetBits(texture->mImage0, 10, 0, width - 1);
    SetBits(texture->mImage0, 10, 10, height - 1);
    SetBits(texture->mImage0, 4, 20, kind);
    at = (u32)image >> 5 & 0x1FFFFFF;
    SetBits(texture->mImage3, 21, 0, at);
    switch (kind) {
    case 0:
    case 8:
        texture->mTileKind = 1;
        across = 3;
        down = 3;
        break;
    case 1:
    case 2:
    case 9:
        texture->mTileKind = 2;
        across = 3;
        down = 2;
        break;
    case 3:
    case 4:
    case 5:
    case 10:
        texture->mTileKind = 2;
        across = 2;
        down = 2;
        break;
    case 6:
        texture->mTileKind = 3;
        across = 2;
        down = 2;
        break;
    case 14:
        texture->mTileKind = 0;
        across = 3;
        down = 3;
        break;
    default:
        texture->mTileKind = 2;
        across = 2;
        down = 2;
        break;
    }
    columns = TilesOf(width, across);
    rows = TilesOf(height, down);
    texture->mTiles = columns * rows & 0x7FFF;
    texture->mFlags |= 2;
}

void GXInitTexObjCI(GXTexObj* texture, void* image, u16 width, u16 height, s32 format, s32 wrapS, s32 wrapT, u8 mipmap, u32 palette) {
    GXInitTexObj(texture, image, width, height, format, wrapS, wrapT, mipmap);
    texture->mFlags &= ~2;
    texture->mPalette = palette;
}

void GXInitTexObjLOD(GXTexObj* texture, s32 minFilter, s32 magFilter, f32 minLod, f32 maxLod, f32 bias, u8 biasClamp, u8 edge,
                     s32 anisotropy) {
    u8 nearest, farthest;
    if (bias < -4.0f) {
        bias = -4.0f;
    } else if (bias >= 4.0f) {
        bias = 3.99f;
    }
    SetBits(texture->mMode0, 8, 9, (u8)(s32)(32.0f * bias));
    SetBits(texture->mMode0, 1, 4, magFilter == 1 ? 1 : 0);
    SetBits(texture->mMode0, 3, 5, sMinFilterBits[minFilter]);
    SetBits(texture->mMode0, 1, 8, edge ? 0 : 1);
    SetBits(texture->mMode0, 1, 17, 0);
    SetBits(texture->mMode0, 1, 18, 0);
    SetBits(texture->mMode0, 2, 19, anisotropy);
    SetBits(texture->mMode0, 1, 21, biasClamp);
    if (minLod < 0.0f) {
        minLod = 0.0f;
    } else if (minLod > 10.0f) {
        minLod = 10.0f;
    }
    nearest = (u8)(16.0f * minLod);
    if (maxLod < 0.0f) {
        maxLod = 0.0f;
    } else if (maxLod > 10.0f) {
        maxLod = 10.0f;
    }
    farthest = (u8)(16.0f * maxLod);
    SetBits(texture->mMode1, 8, 0, nearest);
    SetBits(texture->mMode1, 8, 8, farthest);
}

void GXInitTexObjWrapMode(GXTexObj* texture, s32 wrapS, s32 wrapT) {
    SetBits(texture->mMode0, 2, 0, wrapS);
    SetBits(texture->mMode0, 2, 2, wrapT);
}

void* GXGetTexObjData(GXTexObj* texture) {
    return (void*)((texture->mImage3 & 0x1FFFFF) << 5);
}

u16 GXGetTexObjWidth(GXTexObj* texture) {
    return (texture->mImage0 & 0x3FF) + 1;
}

u16 GXGetTexObjHeight(GXTexObj* texture) {
    return (texture->mImage0 >> 10 & 0x3FF) + 1;
}

s32 GXGetTexObjFmt(GXTexObj* texture) {
    return texture->mFormat;
}

u8 GXGetTexObjMipMap(GXTexObj* texture) {
    return (texture->mFlags & 1) == 1;
}

/* (The game's has 24 bytes more on the stack, which nothing here uses.) */
void GXLoadTexObjPreLoaded(GXTexObj* texture, GXTexRegion* region, s32 map) {
    GXTlutRegion* palette;
    SetNumber(texture->mMode0, sTexMode0Ids[map]);
    SetNumber(texture->mMode1, sTexMode1Ids[map]);
    SetNumber(texture->mImage0, sTexImage0Ids[map]);
    SetNumber(region->mEven, sTexImage1Ids[map]);
    SetNumber(region->mOdd, sTexImage2Ids[map]);
    SetNumber(texture->mImage3, sTexImage3Ids[map]);
    SendBp(texture->mMode0);
    SendBp(texture->mMode1);
    SendBp(texture->mImage0);
    SendBp(region->mEven);
    SendBp(region->mOdd);
    SendBp(texture->mImage3);
    if (!(texture->mFlags & 2)) {
        palette = gGx->mTlutRegionCallback(texture->mPalette);
        SetNumber(palette->mPalette.mFormat, sTexTlutIds[map]);
        SendBp(palette->mPalette.mFormat);
    }
    gGx->mTexImages[map] = texture->mImage0;
    gGx->mTexModes[map] = texture->mMode0;
    gGx->mDirty |= 1;
    gGx->mXfLast = 0;
}

void GXLoadTexObj(GXTexObj* texture, s32 map) {
    GXTexRegion* region = gGx->mTexRegionCallback(texture, map);
    GXLoadTexObjPreLoaded(texture, region, map);
}

void GXInitTlutObj(GXTlutObj* palette, void* colors, s32 format, u16 count) {
    palette->mFormat = 0;
    SetBits(palette->mFormat, 2, 10, format);
    SetBits(palette->mAddress, 21, 0, (u32)colors >> 5);
    SetNumber(palette->mAddress, 0x64);
    palette->mCount = count;
}

void GXLoadTlut(GXTlutObj* palette, u32 which) {
    GXTlutRegion* region = gGx->mTlutRegionCallback(which);
    u32 place;
    GXFinishBefore();
    SendBp(palette->mAddress);
    SendBp(region->mPlace);
    GXFinishBefore();
    place = region->mPlace & 0x3FF;
    SetBits(palette->mFormat, 10, 0, place);
    region->mPalette = *palette;
}

void GXInitTexCacheRegion(GXTexRegion* region, u8 is32Bit, u32 even, s32 evenSize, u32 odd, s32 oddSize) {
    u32 size;
    switch (evenSize) {
    case 0: size = 3; break;            /* 32 KB */
    case 1: size = 4; break;            /* 128 */
    case 2: size = 5; break;            /* 512 */
    }
    region->mEven = 0;
    SetBits(region->mEven, 15, 0, even >> 5);
    SetBits(region->mEven, 3, 15, size);
    SetBits(region->mEven, 3, 18, size);
    SetBits(region->mEven, 1, 21, 0);
    switch (oddSize) {
    case 0: size = 3; break;
    case 1: size = 4; break;
    case 2: size = 5; break;
    case 3: size = 0; break;            /* none */
    }
    region->mOdd = 0;
    SetBits(region->mOdd, 15, 0, odd >> 5);
    SetBits(region->mOdd, 3, 15, size);
    SetBits(region->mOdd, 3, 18, size);
    region->mIs32Bit = is32Bit;
    region->mIsCache = 1;
}

/* The address counts from the start of the chip's memory; palettes lie in its upper half. */
void GXInitTlutRegion(GXTlutRegion* region, u32 address, s32 size) {
    region->mPlace = 0;
    address -= 0x80000;
    SetBits(region->mPlace, 10, 0, address >> 9);
    SetBits(region->mPlace, 11, 10, size);
    SetNumber(region->mPlace, 0x65);
}

void GXInvalidateTexAll(void) {
    GXFinishBefore();
    SendBp(0x66001000);
    SendBp(0x66001100);
    GXFinishBefore();
}

GXTexRegionCallback GXSetTexRegionCallback(GXTexRegionCallback function) {
    GXTexRegionCallback before = gGx->mTexRegionCallback;
    gGx->mTexRegionCallback = function;
    return before;
}

GXTlutRegionCallback GXSetTlutRegionCallback(GXTlutRegionCallback function) {
    GXTlutRegionCallback before = gGx->mTlutRegionCallback;
    gGx->mTlutRegionCallback = function;
    return before;
}

/* A texture's size for a pair of coordinates, which runs from 0 to 1. */
void GXSendTexSize(u32 map, u32 coord) {
    u32 width, height;
    u8 repeatS, repeatT;
    width = gGx->mTexImages[map] & 0x3FF;
    height = (gGx->mTexImages[map] & 0xFFC00) >> 10;
    SetBits(gGx->mTexSizeS[coord], 16, 0, width);
    SetBits(gGx->mTexSizeT[coord], 16, 0, height);
    repeatS = (gGx->mTexModes[map] & 3) == 1;
    repeatT = (gGx->mTexModes[map] >> 2 & 3) == 1;
    SetBits(gGx->mTexSizeS[coord], 1, 16, repeatS);
    SetBits(gGx->mTexSizeT[coord], 1, 16, repeatT);
    SendBp(gGx->mTexSizeS[coord]);
    SendBp(gGx->mTexSizeT[coord]);
    gGx->mXfLast = 0;
}

void GXSendTexSizes(void) {
    u32 indirect, stages, i, map, coord, image;
    u32* order;
    if (gGx->mTexCoordsByHand == 0xFF) return;
    stages = (gGx->mGenMode >> 10 & 0xF) + 1;
    indirect = gGx->mGenMode >> 16 & 7;
    for (i = 0; i < indirect; i++) {
        switch (i) {
        case 0:
            map = gGx->mIndirectOrder & 7;
            coord = gGx->mIndirectOrder >> 3 & 7;
            break;
        case 1:
            map = gGx->mIndirectOrder >> 6 & 7;
            coord = gGx->mIndirectOrder >> 9 & 7;
            break;
        case 2:
            map = gGx->mIndirectOrder >> 12 & 7;
            coord = gGx->mIndirectOrder >> 15 & 7;
            break;
        case 3:
            map = gGx->mIndirectOrder >> 18 & 7;
            coord = gGx->mIndirectOrder >> 21 & 7;
            break;
        }
        if (!(gGx->mTexCoordsByHand & 1 << coord)) GXSendTexSize(map, coord);
    }
    for (i = 0; i < stages; i++) {
        order = &gGx->mTevOrder[i / 2];
        image = gGx->mTexMaps[i];
        map = image & ~0x100;
        if (i & 1) {
            coord = *order >> 15 & 7;
        } else {
            coord = *order >> 3 & 7;
        }
        if (map != 0xFF && !(gGx->mTexCoordsByHand & 1 << coord) && (gGx->mStagesWithCoord & 1 << i)) GXSendTexSize(map, coord);
    }
}

/* Marks the memory a cache's lines belong to, for each way to share it among the textures: levels in turns between two places. */
void GXSetTmemConfig(u32 config) {
    switch (config) {
    case 2:
        SendBp(0x8C0D8000);
        SendBp(0x900DC000);
        SendBp(0x8D0D8800);
        SendBp(0x910DC800);
        SendBp(0x8E0D9000);
        SendBp(0x920DD000);
        SendBp(0x8F0D9800);
        SendBp(0x930DD800);
        SendBp(0xAC0DA000);
        SendBp(0xB00DC400);
        SendBp(0xAD0DA800);
        SendBp(0xB10DCC00);
        SendBp(0xAE0DB000);
        SendBp(0xB20DD400);
        SendBp(0xAF0DB800);
        SendBp(0xB30DDC00);
        break;
    case 1:
        SendBp(0x8C0D8000);
        SendBp(0x900DC000);
        SendBp(0x8D0D8800);
        SendBp(0x910DC800);
        SendBp(0x8E0D9000);
        SendBp(0x920DD000);
        SendBp(0x8F0D9800);
        SendBp(0x930DD800);
        SendBp(0xAC0DA000);
        SendBp(0xB00DE000);
        SendBp(0xAD0DA800);
        SendBp(0xB10DE800);
        SendBp(0xAE0DB000);
        SendBp(0xB20DF000);
        SendBp(0xAF0DB800);
        SendBp(0xB30DF800);
        break;
    case 0:
    default:
        SendBp(0x8C0D8000);
        SendBp(0x900DC000);
        SendBp(0x8D0D8400);
        SendBp(0x910DC400);
        SendBp(0x8E0D8800);
        SendBp(0x920DC800);
        SendBp(0x8F0D8C00);
        SendBp(0x930DCC00);
        SendBp(0xAC0D9000);
        SendBp(0xB00DD000);
        SendBp(0xAD0D9400);
        SendBp(0xB10DD400);
        SendBp(0xAE0D9800);
        SendBp(0xB20DD800);
        SendBp(0xAF0D9C00);
        SendBp(0xB30DDC00);
        break;
    }
}
