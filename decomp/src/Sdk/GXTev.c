#include "Sdk/GXCommand.h"

/* The stages that put textures and colors together. */

/* mTevColor and mTevAlpha for the common modes, the first stage from the vertices' color, later ones from the stage before */
static u32 sFirstColors[5] = {0xC008F8AF, 0xC008A89F, 0xC008AC8F, 0xC008FFF8, 0xC008FFFA};
static u32 sLaterColors[5] = {0xC008F80F, 0xC008089F, 0xC0080C8F, 0xC008FFF8, 0xC008FFF0};
static u32 sFirstAlphas[5] = {0xC108F2F0, 0xC108FFD0, 0xC108F2F0, 0xC108FFC0, 0xC108FFD0};
static u32 sLaterAlphas[5] = {0xC108F070, 0xC108FF80, 0xC108F070, 0xC108FFC0, 0xC108FF80};

void GXSetTevOp(s32 stage, s32 mode) {
    u32* color;
    u32* alpha;
    u32 word;
    if (stage == 0) {
        color = &sFirstColors[mode];
        alpha = &sFirstAlphas[mode];
    } else {
        color = &sLaterColors[mode];
        alpha = &sLaterAlphas[mode];
    }
    word = (gGx->mTevColor[stage] & 0xFF000000) | (*color & 0xFFFFFF);
    SendBp(word);
    gGx->mTevColor[stage] = word;
    word = gGx->mTevAlpha[stage];
    word = (word & 0xFF00000F) | (*alpha & 0xFFFFF0);
    SendBp(word);
    gGx->mTevAlpha[stage] = word;
    gGx->mXfLast = 0;
}

void GXSetTevColorIn(s32 stage, s32 a, s32 b, s32 c, s32 d) {
    u32 word = gGx->mTevColor[stage];
    SetBits(word, 4, 12, a);
    SetBits(word, 4, 8, b);
    SetBits(word, 4, 4, c);
    SetBits(word, 4, 0, d);
    SendBp(word);
    gGx->mTevColor[stage] = word;
    gGx->mXfLast = 0;
}

void GXSetTevAlphaIn(s32 stage, s32 a, s32 b, s32 c, s32 d) {
    u32 word = gGx->mTevAlpha[stage];
    SetBits(word, 3, 13, a);
    SetBits(word, 3, 10, b);
    SetBits(word, 3, 7, c);
    SetBits(word, 3, 4, d);
    SendBp(word);
    gGx->mTevAlpha[stage] = word;
    gGx->mXfLast = 0;
}

/* Operations 0 and 1 calculate, the others compare. */
void GXSetTevColorOp(s32 stage, s32 op, s32 bias, s32 scale, u8 clamp, s32 to) {
    u32 word = gGx->mTevColor[stage];
    SetBits(word, 1, 18, op & 1);
    if (op <= 1) {
        SetBits(word, 2, 20, scale);
        SetBits(word, 2, 16, bias);
    } else {
        SetBits(word, 2, 20, op >> 1 & 3);
        SetBits(word, 2, 16, 3);
    }
    SetBits(word, 1, 19, clamp);
    SetBits(word, 2, 22, to);
    SendBp(word);
    gGx->mTevColor[stage] = word;
    gGx->mXfLast = 0;
}

void GXSetTevAlphaOp(s32 stage, s32 op, s32 bias, s32 scale, u8 clamp, s32 to) {
    u32 word = gGx->mTevAlpha[stage];
    SetBits(word, 1, 18, op & 1);
    if (op <= 1) {
        SetBits(word, 2, 20, scale);
        SetBits(word, 2, 16, bias);
    } else {
        SetBits(word, 2, 20, op >> 1 & 3);
        SetBits(word, 2, 16, 3);
    }
    SetBits(word, 1, 19, clamp);
    SetBits(word, 2, 22, to);
    SendBp(word);
    gGx->mTevAlpha[stage] = word;
    gGx->mXfLast = 0;
}

void GXSetTevColor(s32 which, GXColor color) {
    u32 redAlpha = 0;
    u32 blueGreen;
    SetBits(redAlpha, 11, 0, color.r);
    SetBits(redAlpha, 11, 12, color.a);
    SetNumber(redAlpha, 0xE0 + which * 2);
    blueGreen = 0;
    SetBits(blueGreen, 11, 0, color.b);
    SetBits(blueGreen, 11, 12, color.g);
    SetNumber(blueGreen, 0xE1 + which * 2);
    SendBp(redAlpha);
    SendBp(blueGreen);                  /* three times, perhaps because the chip takes a while */
    SendBp(blueGreen);
    SendBp(blueGreen);
    gGx->mXfLast = 0;
}

void GXSetTevColorS10(s32 which, GXColorS10 color) {
    u32 redAlpha = 0;
    u32 blueGreen;
    SetBits(redAlpha, 11, 0, color.r & 0x7FF);
    SetBits(redAlpha, 11, 12, color.a & 0x7FF);
    SetNumber(redAlpha, 0xE0 + which * 2);
    blueGreen = 0;
    SetBits(blueGreen, 11, 0, color.b & 0x7FF);
    SetBits(blueGreen, 11, 12, color.g & 0x7FF);
    SetNumber(blueGreen, 0xE1 + which * 2);
    SendBp(redAlpha);
    SendBp(blueGreen);
    SendBp(blueGreen);
    SendBp(blueGreen);
    gGx->mXfLast = 0;
}

void GXSetTevKColor(s32 which, GXColor color) {
    u32 redAlpha = 0;
    u32 blueGreen;
    SetBits(redAlpha, 8, 0, color.r);
    SetBits(redAlpha, 8, 12, color.a);
    SetBits(redAlpha, 4, 20, 8);
    SetNumber(redAlpha, 0xE0 + which * 2);
    blueGreen = 0;
    SetBits(blueGreen, 8, 0, color.b);
    SetBits(blueGreen, 8, 12, color.g);
    SetBits(blueGreen, 4, 20, 8);
    SetNumber(blueGreen, 0xE1 + which * 2);
    SendBp(redAlpha);
    SendBp(blueGreen);
    gGx->mXfLast = 0;
}

void GXSetTevKColorSel(s32 stage, s32 which) {
    u32* word = &gGx->mTevKonst[stage >> 1];
    if (stage & 1) {
        SetBits(*word, 5, 14, which);
    } else {
        SetBits(*word, 5, 4, which);
    }
    SendBp(*word);
    gGx->mXfLast = 0;
}

void GXSetTevKAlphaSel(s32 stage, s32 which) {
    u32* word = &gGx->mTevKonst[stage >> 1];
    if (stage & 1) {
        SetBits(*word, 5, 19, which);
    } else {
        SetBits(*word, 5, 9, which);
    }
    SendBp(*word);
    gGx->mXfLast = 0;
}

void GXSetTevSwapMode(s32 stage, s32 colorTable, s32 textureTable) {
    u32* word = &gGx->mTevAlpha[stage];
    SetBits(*word, 2, 0, colorTable);
    SetBits(*word, 2, 2, textureTable);
    SendBp(*word);
    gGx->mXfLast = 0;
}

void GXSetTevSwapModeTable(s32 table, s32 r, s32 g, s32 b, s32 a) {
    s32 first = table * 2;
    u32* word = &gGx->mTevKonst[first];
    SetBits(*word, 2, 0, r);
    SetBits(*word, 2, 2, g);
    SendBp(*word);
    word = &gGx->mTevKonst[first + 1];
    SetBits(*word, 2, 0, b);
    SetBits(*word, 2, 2, a);
    SendBp(*word);
    gGx->mXfLast = 0;
}

void GXSetAlphaCompare(s32 compare0, u8 value0, s32 op, s32 compare1, u8 value1) {
    u32 word = 0xF3000000;
    SetBits(word, 8, 0, value0);
    SetBits(word, 8, 8, value1);
    SetBits(word, 3, 16, compare0);
    SetBits(word, 3, 19, compare1);
    SetBits(word, 2, 22, op);
    SendBp(word);
    gGx->mXfLast = 0;
}

void GXSetZTexture(s32 op, s32 format, u32 bias) {
    u32 first = 0;
    u32 second;
    u32 kind;
    SetBits(first, 24, 0, bias);
    SetNumber(first, 0xF4);
    second = 0;
    switch (format) {
    case 0x11: kind = 0; break;         /* 8 bits */
    case 0x13: kind = 1; break;         /* 16 */
    case 0x16: kind = 2; break;         /* 24 */
    default: kind = 2; break;
    }
    SetBits(second, 2, 0, kind);
    SetBits(second, 2, 2, op);
    SetNumber(second, 0xF5);
    SendBp(first);
    SendBp(second);
    gGx->mXfLast = 0;
}

void GXSetTevOrder(s32 stage, s32 coord, s32 map, s32 channel) {
    /* what the chip calls the channels */
    static s32 sColorSource[9] = {0, 1, 0, 1, 0, 1, 7, 5, 6};
    u32* word;
    u32 number;
    word = &gGx->mTevOrder[stage / 2];
    gGx->mTexMaps[stage] = map;
    number = map & ~0x100;
    number = number >= 8 ? 0 : number;
    if (coord >= 8) {
        coord = 0;
        gGx->mStagesWithCoord = gGx->mStagesWithCoord & ~(1 << stage);
    } else {
        gGx->mStagesWithCoord = gGx->mStagesWithCoord | 1 << stage;
    }
    if (stage & 1) {
        SetBits(*word, 3, 12, number);
        SetBits(*word, 3, 15, coord);
        SetBits(*word, 3, 19, channel == 0xFF ? 7 : sColorSource[channel]);
        SetBits(*word, 1, 18, map != 0xFF && !(map & 0x100));
    } else {
        SetBits(*word, 3, 0, number);
        SetBits(*word, 3, 3, coord);
        SetBits(*word, 3, 7, channel == 0xFF ? 7 : sColorSource[channel]);
        SetBits(*word, 1, 6, map != 0xFF && !(map & 0x100));
    }
    SendBp(*word);
    gGx->mXfLast = 0;
    gGx->mDirty |= 1;
}

void GXSetNumTevStages(u8 count) {
    SetBits(gGx->mGenMode, 4, 10, count - 1);
    gGx->mDirty |= 4;
}
