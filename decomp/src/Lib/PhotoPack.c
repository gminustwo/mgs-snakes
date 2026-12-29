#include "Lib/PhotoPack.h"
#include "Lib/WaveCoder.h"
#include "Lib/WavePicture.h"
#include "Runtime/String.h"
#include "Sdk/OS.h"

static s16 Smooth3(s16* at);

#define CACHE ((s16*)0xE0000000)    /* the locked half of the data cache: a line of each color */

/* The pixels are pairs: brightness, first color, brightness, second color. A color's lines are smoothed and those of two rows
 * averaged. The second row isn't added to the second color: its lines overwrite each other. */
WavePicture* WavePictureFromPixels(u8* pixels, s32 width, s32 height) {
    s32 widths[3];
    s32 heights[3];
    s32 half, y;
    s16* second;
    s16 color;
    u8 gray, c1, c2;
    s32 x;
    WavePicture* self;
    s32 i;

    half = width >> 1;
    widths[0] = width >> 1;
    heights[0] = height >> 1;
    widths[1] = width >> 1;
    heights[1] = height >> 1;
    widths[2] = width >> 1;
    heights[2] = height >> 1;
    widths[0] = width;
    heights[0] = height;
    DCInvalidateRange(CACHE, 0x2000);
    LCEnable();
    second = CACHE + width;
    self = NewWavePicture(widths, heights);
    for (y = 0; y < height; y++) {
        for (x = 0; x < width; x += 2) {
            c1 = pixels[x * 2 + 1];
            c2 = pixels[x * 2 + 3];
            self->mRows[0][y][x] = pixels[x * 2];
            CACHE[x] = c1;
            second[x] = c2;
            gray = pixels[x * 2 + 2];
            if (x != width - 2) {
                c1 = (pixels[x * 2 + 1] + pixels[x * 2 + 5]) / 2;
                c2 = (pixels[x * 2 + 3] + pixels[x * 2 + 7]) / 2;
            } else {
                c1 = pixels[x * 2 + 1];
                c2 = pixels[x * 2 + 3];
            }
            self->mRows[0][y][x + 1] = gray;
            CACHE[x + 1] = c1;
            second[x + 1] = c2;
        }
        for (x = 0; x < half; x++) {
            i = x * 2 + 1;
            if (x < half - 1) {
                color = Smooth3(&CACHE[i - 1]);
            } else {
                color = CACHE[i];
            }
            self->mRows[2][y >> 1][x] = color;
            if (x < half - 1) {
                color = Smooth3(&second[i]);
            } else {
                color = second[i];
            }
            if (y & 1) {
                self->mRows[1][y >> 1][x] += (s16)color;
                self->mRows[1][y >> 1][x] /= 2;
            } else {
                self->mRows[1][y >> 1][x] = color;
            }
        }
        pixels += (u32)width * 2;
    }
    LCDisable();
    return self;
}

static s16 Smooth3(s16* at) {
    return (u8)((at[0] + at[1] * 2 + at[2]) >> 2);
}

void PhotoPack(u8* pixels, s32 width, s32 height, u8* to, s32 size) {
    WavePicture* picture;
    WaveFile* file;
    s32 limit = size - kWaveFileData;

    picture = WavePictureFromPixels(pixels, width, height);
    file = NewWaveFile(picture, 0, 1.0, limit);
    WaveWrite(picture, file, limit);
    file->mLimit = limit;
    file->mSize = limit;
    memcpy(to, file, 0x70);
    memcpy(to + 0x70, file->mQuantizer, 8);
    memcpy(to + kWaveFileData, file->mData, limit);
    WaveFileFree(file);
    WavePictureFree(picture);
}
