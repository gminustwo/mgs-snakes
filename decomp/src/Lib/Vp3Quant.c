#include "Lib/Vp3.h"
#include "Runtime/String.h"

/* What the coefficients of the stream are multiplied with. */

static u32 kSteps[64] = {        /* 7F496A58  by quality */
    500, 450, 400, 370, 340, 310, 285, 265, 245, 225, 210, 195, 185, 180, 170, 160,
    150, 145, 135, 130, 125, 115, 110, 107, 100, 96, 93, 89, 85, 82, 75, 74,
    70, 68, 64, 60, 57, 56, 52, 50, 49, 45, 44, 43, 40, 38, 37, 35,
    33, 32, 30, 29, 28, 25, 24, 22, 21, 19, 18, 17, 15, 13, 12, 10
};

static s16 kFirstSteps[64] = {      /* 7F496B58  for the first coefficients */
    220, 200, 190, 180, 170, 170, 160, 160, 150, 150, 140, 140, 130, 130, 120, 120,
    110, 110, 100, 100, 90, 90, 90, 80, 80, 80, 70, 70, 70, 60, 60, 60,
    60, 50, 50, 50, 50, 40, 40, 40, 40, 40, 30, 30, 30, 30, 30, 30,
    30, 20, 20, 20, 20, 20, 20, 20, 20, 10, 10, 10, 10, 10, 10, 10
};

static s16 kGray[64] = {        /* 7F496BD8  the weights, in hundredths */
    16, 11, 10, 16, 24, 40, 51, 61,
    12, 12, 14, 19, 26, 58, 60, 55,
    14, 13, 16, 24, 40, 57, 69, 56,
    14, 17, 22, 29, 51, 87, 80, 62,
    18, 22, 37, 58, 68, 109, 103, 77,
    24, 35, 55, 64, 81, 104, 113, 92,
    49, 64, 78, 87, 103, 121, 120, 101,
    72, 92, 95, 98, 112, 100, 103, 99
};

static s16 kColor[64] = {        /* 7F496C58 */
    17, 18, 24, 47, 99, 99, 99, 99,
    18, 21, 26, 66, 99, 99, 99, 99,
    24, 26, 56, 99, 99, 99, 99, 99,
    47, 66, 99, 99, 99, 99, 99, 99,
    99, 99, 99, 99, 99, 99, 99, 99,
    99, 99, 99, 99, 99, 99, 99, 99,
    99, 99, 99, 99, 99, 99, 99, 99,
    99, 99, 99, 99, 99, 99, 99, 99
};

static s16 kChange[64] = {        /* 7F496CD8 */
    16, 16, 16, 20, 24, 28, 32, 40,
    16, 16, 20, 24, 28, 32, 40, 48,
    16, 20, 24, 28, 32, 40, 48, 64,
    20, 24, 28, 32, 40, 48, 64, 64,
    24, 28, 32, 40, 48, 64, 64, 64,
    28, 32, 40, 48, 64, 64, 64, 96,
    32, 40, 48, 64, 64, 64, 96, 128,
    40, 48, 64, 64, 64, 96, 128, 128
};

s32 kVp3Zigzag[64] = {              /* 7F496D58 */
    0, 1, 8, 16, 9, 2, 3, 10,
    17, 24, 32, 25, 18, 11, 4, 5,
    12, 19, 26, 33, 40, 48, 41, 34,
    27, 20, 13, 6, 7, 14, 21, 28,
    35, 42, 49, 56, 57, 50, 43, 36,
    29, 22, 15, 23, 30, 37, 44, 51,
    58, 59, 52, 45, 38, 31, 39, 46,
    53, 60, 61, 54, 47, 55, 62, 63
};

static s32 sZigzag[64];             /* 805B1648  0 to 63: the values stay in the stream's order */

static void MakeTables(Vp3* self, u32 step, u8 quality);

void Vp3SetSteps(Vp3* self) {
    memcpy(self->mSteps, kSteps, sizeof(kSteps));
}

void Vp3SetStep(Vp3* self, u32 step) {
    u32 used = step;

    if (step < self->mSteps[63]) {
        used = self->mSteps[63];
    } else if (step > self->mSteps[0]) {
        used = self->mSteps[0];
    }
    for (self->mQuality = 63; self->mQuality >= 0; self->mQuality--) {
        if ((u32)self->mQuality == 0 || self->mSteps[self->mQuality] >= step) {
            break;
        }
    }
    MakeTables(self, used, self->mQuality);
}

#define AT_LEAST(value, least)      \
    if ((value) < (least)) {        \
        (value) = (least);          \
    }

static void MakeTables(Vp3* self, u32 step, u8 quality) {
    s32 i, place;
    s16* change = kChange;
    s16* gray = kGray;
    s16* color = kColor;
    s16* firstSteps = kFirstSteps;

    self->mMakeOrder(self);
    for (i = 0; i < 64; i++) {
        place = self->mOrder[i];
        self->mGrayTable[place] = gray[i];
    }
    for (i = 0; i < 64; i++) {
        place = self->mOrder[i];
        self->mChangeTable[place] = change[i];
    }
    for (i = 0; i < 64; i++) {
        place = self->mOrder[i];
        self->mColorTable[place] = color[i];
    }
    for (i = 0; i < 64; i++) {
        place = self->mOrder[i];
        self->mGoldenColorTable[place] = change[i];
    }
    self->mGrayTable[0] = self->mGrayTable[0] * firstSteps[quality] / 100;
    AT_LEAST(self->mGrayTable[0], 4);
    self->mGrayTable[0] <<= 2;
    self->mColorTable[0] = self->mColorTable[0] * firstSteps[quality] / 100;
    AT_LEAST(self->mColorTable[0], 4);
    self->mColorTable[0] <<= 2;
    self->mChangeTable[0] = self->mChangeTable[0] * firstSteps[quality] / 100;
    AT_LEAST(self->mChangeTable[0], 8);
    self->mChangeTable[0] <<= 2;
    self->mGoldenColorTable[0] = self->mGoldenColorTable[0] * firstSteps[quality] / 100;
    AT_LEAST(self->mGoldenColorTable[0], 8);
    self->mGoldenColorTable[0] <<= 2;
    for (i = 1; i < 64; i++) {
        self->mGrayTable[i] = step * self->mGrayTable[i] / 100;
        AT_LEAST(self->mGrayTable[i], 2);
        self->mGrayTable[i] <<= 2;
        self->mColorTable[i] = step * self->mColorTable[i] / 100;
        AT_LEAST(self->mColorTable[i], 2);
        self->mColorTable[i] <<= 2;
        self->mChangeTable[i] = step * self->mChangeTable[i] / 100;
        AT_LEAST(self->mChangeTable[i], 4);
        self->mChangeTable[i] <<= 2;
        self->mGoldenColorTable[i] = step * self->mGoldenColorTable[i] / 100;
        AT_LEAST(self->mGoldenColorTable[i], 4);
        self->mGoldenColorTable[i] <<= 2;
    }
    self->mTable = self->mGrayTable;
}

void Vp3UseGrayTable(Vp3* self) {
    self->mTable = self->mGrayTable;
}

void Vp3UseChangeTable(Vp3* self) {
    self->mTable = self->mChangeTable;
}

void Vp3UseColorTable(Vp3* self) {
    self->mTable = self->mColorTable;
}

void Vp3MakeOrder(Vp3* self) {
    s32 i;

    self->mZigzag = sZigzag;
    for (i = 0; i < 64; i++) {
        sZigzag[i] = i;
        self->mOrder[kVp3Zigzag[i]] = i;
    }
}
