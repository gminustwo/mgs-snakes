#include "Sdk/GXCommand.h"

/* Textures that move the coordinates of others. */

void GXSetTevIndirect(s32 stage, s32 indirect, s32 format, s32 bias, s32 matrix, s32 wrapS, s32 wrapT, u8 addPrevious, u8 lodAsIs,
                      s32 alpha) {
    u32 word = 0;
    SetBits(word, 2, 0, indirect);
    SetBits(word, 2, 2, format);
    SetBits(word, 3, 4, bias);
    SetBits(word, 2, 7, alpha);
    SetBits(word, 4, 9, matrix);
    SetBits(word, 3, 13, wrapS);
    SetBits(word, 3, 16, wrapT);
    SetBits(word, 1, 19, lodAsIs);
    SetBits(word, 1, 20, addPrevious);
    SetNumber(word, stage + 16);
    SendBp(word);
    gGx->mXfLast = 0;
}

/* The numbers have 10 bits after the point; two bits of the exponent go with each column. */
void GXSetIndTexMtx(s32 which, f32 matrix[2][3], s8 scale) {
    s32 parts[6];
    u32 word;
    u32 number;
    switch (which) {
    case 1:
    case 2:
    case 3:
        number = which - 1;
        break;
    case 5:
    case 6:
    case 7:
        number = which - 5;
        break;
    case 9:
    case 10:
    case 11:
        number = which - 9;
        break;
    default:
        number = 0;
        break;
    }
    parts[0] = (s32)(1024.0f * matrix[0][0]) & 0x7FF;
    parts[1] = (s32)(1024.0f * matrix[1][0]) & 0x7FF;
    scale += 17;
    word = 0;
    SetBits(word, 11, 0, parts[0]);
    SetBits(word, 11, 11, parts[1]);
    SetBits(word, 2, 22, scale & 3);
    SetNumber(word, number * 3 + 6);
    SendBp(word);
    parts[2] = (s32)(1024.0f * matrix[0][1]) & 0x7FF;
    parts[3] = (s32)(1024.0f * matrix[1][1]) & 0x7FF;
    word = 0;
    SetBits(word, 11, 0, parts[2]);
    SetBits(word, 11, 11, parts[3]);
    SetBits(word, 2, 22, scale >> 2 & 3);
    SetNumber(word, number * 3 + 7);
    SendBp(word);
    parts[4] = (s32)(1024.0f * matrix[0][2]) & 0x7FF;
    parts[5] = (s32)(1024.0f * matrix[1][2]) & 0x7FF;
    word = 0;
    SetBits(word, 11, 0, parts[4]);
    SetBits(word, 11, 11, parts[5]);
    SetBits(word, 2, 22, scale >> 4 & 3);
    SetNumber(word, number * 3 + 8);
    SendBp(word);
    gGx->mXfLast = 0;
}

void GXSetIndTexCoordScale(s32 stage, s32 s, s32 t) {
    switch (stage) {
    case 0:
        SetBits(gGx->mIndirectScale[0], 4, 0, s);
        SetBits(gGx->mIndirectScale[0], 4, 4, t);
        SetNumber(gGx->mIndirectScale[0], 0x25);
        SendBp(gGx->mIndirectScale[0]);
        break;
    case 1:
        SetBits(gGx->mIndirectScale[0], 4, 8, s);
        SetBits(gGx->mIndirectScale[0], 4, 12, t);
        SetNumber(gGx->mIndirectScale[0], 0x25);
        SendBp(gGx->mIndirectScale[0]);
        break;
    case 2:
        SetBits(gGx->mIndirectScale[1], 4, 0, s);
        SetBits(gGx->mIndirectScale[1], 4, 4, t);
        SetNumber(gGx->mIndirectScale[1], 0x26);
        SendBp(gGx->mIndirectScale[1]);
        break;
    case 3:
        SetBits(gGx->mIndirectScale[1], 4, 8, s);
        SetBits(gGx->mIndirectScale[1], 4, 12, t);
        SetNumber(gGx->mIndirectScale[1], 0x26);
        SendBp(gGx->mIndirectScale[1]);
        break;
    }
    gGx->mXfLast = 0;
}

void GXSetIndTexOrder(s32 stage, s32 coord, s32 map) {
    if (map == 0xFF) map = 0;
    if (coord == 0xFF) coord = 0;
    switch (stage) {
    case 0:
        SetBits(gGx->mIndirectOrder, 3, 0, map);
        SetBits(gGx->mIndirectOrder, 3, 3, coord);
        break;
    case 1:
        SetBits(gGx->mIndirectOrder, 3, 6, map);
        SetBits(gGx->mIndirectOrder, 3, 9, coord);
        break;
    case 2:
        SetBits(gGx->mIndirectOrder, 3, 12, map);
        SetBits(gGx->mIndirectOrder, 3, 15, coord);
        break;
    case 3:
        SetBits(gGx->mIndirectOrder, 3, 18, map);
        SetBits(gGx->mIndirectOrder, 3, 21, coord);
        break;
    }
    SendBp(gGx->mIndirectOrder);
    gGx->mDirty |= 3;
    gGx->mXfLast = 0;
}

void GXSetNumIndStages(u8 count) {
    SetBits(gGx->mGenMode, 3, 16, count);
    gGx->mDirty |= 6;
}

void GXSetTevDirect(s32 stage) {
    GXSetTevIndirect(stage, 0, 0, 0, 0, 0, 0, 0, 0, 0);
}

/* Takes three stages: the bump's two directions, each by its own half of the matrix, and one that only adds. */
void GXSetTevIndBumpST(s32 stage, s32 indirect, s32 matrix) {
    s32 first, second;
    switch (matrix) {
    case 1:
        first = 5;
        second = 9;
        break;
    case 2:
        first = 6;
        second = 10;
        break;
    case 3:
        first = 7;
        second = 11;
        break;
    }
    GXSetTevIndirect(stage, indirect, 0, 3, first, 6, 6, 0, 0, 0);
    GXSetTevIndirect(stage + 1, indirect, 0, 3, second, 6, 6, 1, 0, 0);
    GXSetTevIndirect(stage + 2, indirect, 0, 0, 0, 0, 0, 1, 0, 0);
}

void GXSendIndirectMask(void) {
}

void GXSendMaskStart(u32 textures) {
    SetBits(gGx->mMask, 8, 0, textures);
    SendBp(gGx->mMask);
    gGx->mXfLast = 0;
}

void GXFinishBefore(void) {
    SendBp(gGx->mMask);
    gGx->mXfLast = 0;
}
