#include "Sdk/GXCommand.h"

/* What the chip counts, for whoever wants to know why a picture takes long. */

/* The two counters' kinds. The switches first turn off what counted before. */
void GXSetGPMetric(s32 kind0, s32 kind1) {
    switch (gGx->mCounter0) {
    case 0: case 1: case 2: case 3: case 4: case 5: case 6: case 7: case 8: case 9: case 10: case 34:
        SendXf(0x1006, 0);
        break;
    case 11: case 12: case 13: case 14: case 15: case 16: case 17: case 18: case 19: case 20: case 21:
    case 22: case 23: case 24: case 25: case 26:
        SendBp(0x23000000);
        break;
    case 27: case 28: case 29: case 30: case 31: case 32: case 33:
        SendBp(0x24000000);
        break;
    case 35:
        break;
    }
    switch (gGx->mCounter1) {
    case 0: case 1: case 2: case 3: case 4: case 5: case 6: case 7: case 8: case 21:
        SendBp(0x67000000);
        break;
    case 9: case 10: case 11: case 12: case 13: case 14: case 15: case 16:
        SetBits(gGx->mCounterSelect, 4, 4, 0);
        SendCp(0x20, gGx->mCounterSelect);
        break;
    case 17: case 18: case 19: case 20:
        gGxCp[3] = 0;
        break;
    case 22:
        break;
    }
    gGx->mCounter0 = kind0;
    switch (gGx->mCounter0) {
    case 0:
        SendXf(0x1006, 0x273);
        break;
    case 1:
        SendXf(0x1006, 0x14A);
        break;
    case 2:
        SendXf(0x1006, 0x16B);
        break;
    case 3:
        SendXf(0x1006, 0x84);
        break;
    case 4:
        SendXf(0x1006, 0xC6);
        break;
    case 5:
        SendXf(0x1006, 0x210);
        break;
    case 6:
        SendXf(0x1006, 0x252);
        break;
    case 7:
        SendXf(0x1006, 0x231);
        break;
    case 8:
        SendXf(0x1006, 0x1AD);
        break;
    case 9:
        SendXf(0x1006, 0x1CE);
        break;
    case 34:
        SendXf(0x1006, 0x21);
        break;
    case 10:
        SendXf(0x1006, 0x153);
        break;
    case 11:
        SendBp(0x2300AE7F);
        break;
    case 12:
        SendBp(0x23008E7F);
        break;
    case 13:
        SendBp(0x23009E7F);
        break;
    case 14:
        SendBp(0x23001E7F);
        break;
    case 15:
        SendBp(0x2300AC3F);
        break;
    case 16:
        SendBp(0x2300AC7F);
        break;
    case 17:
        SendBp(0x2300ACBF);
        break;
    case 18:
        SendBp(0x2300ACFF);
        break;
    case 19:
        SendBp(0x2300AD3F);
        break;
    case 20:
        SendBp(0x2300AD7F);
        break;
    case 21:
        SendBp(0x2300ADBF);
        break;
    case 22:
        SendBp(0x2300ADFF);
        break;
    case 23:
        SendBp(0x2300AE3F);
        break;
    case 24:
        SendBp(0x2300A27F);
        break;
    case 25:
        SendBp(0x2300A67F);
        break;
    case 26:
        SendBp(0x2300AA7F);
        break;
    case 27:
        SendBp(0x2402C0C6);
        break;
    case 28:
        SendBp(0x2402C16B);
        break;
    case 29:
        SendBp(0x2402C0E7);
        break;
    case 30:
        SendBp(0x2402C108);
        break;
    case 31:
        SendBp(0x2402C129);
        break;
    case 32:
        SendBp(0x2402C14A);
        break;
    case 33:
        SendBp(0x2402C1AD);
        break;
    case 35:
        break;
    }
    gGx->mCounter1 = kind1;
    switch (gGx->mCounter1) {
    case 0:
        SendBp(0x67000042);
        break;
    case 1:
        SendBp(0x67000084);
        break;
    case 2:
        SendBp(0x67000063);
        break;
    case 3:
        SendBp(0x67000129);
        break;
    case 8:
        SendBp(0x67000252);
        break;
    case 21:
        SendBp(0x67000021);
        break;
    case 4:
        SendBp(0x6700014B);
        break;
    case 5:
        SendBp(0x6700018D);
        break;
    case 6:
        SendBp(0x670001CF);
        break;
    case 7:
        SendBp(0x67000211);
        break;
    case 9:
        SetBits(gGx->mCounterSelect, 4, 4, 2);
        SendCp(0x20, gGx->mCounterSelect);
        break;
    case 10:
        SetBits(gGx->mCounterSelect, 4, 4, 3);
        SendCp(0x20, gGx->mCounterSelect);
        break;
    case 11:
        SetBits(gGx->mCounterSelect, 4, 4, 4);
        SendCp(0x20, gGx->mCounterSelect);
        break;
    case 12:
        SetBits(gGx->mCounterSelect, 4, 4, 5);
        SendCp(0x20, gGx->mCounterSelect);
        break;
    case 13:
        SetBits(gGx->mCounterSelect, 4, 4, 6);
        SendCp(0x20, gGx->mCounterSelect);
        break;
    case 14:
        SetBits(gGx->mCounterSelect, 4, 4, 7);
        SendCp(0x20, gGx->mCounterSelect);
        break;
    case 15:
        SetBits(gGx->mCounterSelect, 4, 4, 9);
        SendCp(0x20, gGx->mCounterSelect);
        break;
    case 16:
        SetBits(gGx->mCounterSelect, 4, 4, 8);
        SendCp(0x20, gGx->mCounterSelect);
        break;
    case 17:
        gGxCp[3] = 2;
        break;
    case 18:
        gGxCp[3] = 3;
        break;
    case 19:
        gGxCp[3] = 4;
        break;
    case 20:
        gGxCp[3] = 5;
        break;
    case 22:
        break;
    }
    gGx->mXfLast = 0;
}

void GXClearGPMetric(void) {
    gGxCp[2] = 4;
}
