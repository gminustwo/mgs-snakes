#include "Engine/Memory.h"
#include "Lib/WaveCoder.h"
#include "Runtime/Stdio.h"
#include "Runtime/String.h"
#include "Sdk/OS.h"

/* The wavelet transform of the photos. A row becomes a smooth half and a half with the differences, by the filters with nine and seven
 * points; then the columns. The smooth quarter goes through the same again. */

static f32* sRow;                   /* a copy of the row, with room for four mirrored points at each end */

#define CACHE ((char*)0xE0000000)   /* the locked cache */

/* Unpacks a photo into the picture's pixels. */
void WaveUnpack(u8* pixels, u8* packed, s32 size) {
    WavePicture* picture;
    WaveFile* file = AllocClear(size);

    memcpy(file, packed, size);
    file->mQuantizer = (Quantizer*)(packed + sizeof(WaveFile));
    file->mData = packed + kWaveFileData;
    file->mPicture = picture = NewWavePicture(file->mWidth, file->mHeight);
    memcpy(file->mPicture->mPartSizes, file->mPartSizes, sizeof(file->mPartSizes));
    DCInvalidateRange(CACHE, size);
    LCEnable();
    WavePictureClear(picture);
    WaveRead(picture, file);
    WaveFileToPixels(file, pixels);
    DCFlushRange(pixels, file->mWidth[0] * file->mHeight[0] * 2);
    LCDisable();
    WavePictureFree(picture);
    GV_FreeMemory(file);
}

static void WordsClear(void* at, u32 count) {
    memset(at, 0, count * 4);
}

static void* AllocWords(u32 size, u32 flags) {
    void* at;

    if (size == 0) {
        return AllocClear(4);
    }
    size = ((size - 1) / 4 + 1) * 4;
    at = AllocClear(size);
    if (at == NULL) {
        return NULL;
    }
    if (flags & 1) {
        WordsClear(at, size / 4);
    }
    return at;
}

Quantizer* NewQuantizer(s32 r3, f64 step) {
    Quantizer* self;

    if (step == 1.0) {
        self = AllocWords(8, 1);
        if (self == NULL) {
            return NULL;
        }
        self->mHasStep = 0;
        self->x4_ = r3;
    } else {
        self = AllocWords(sizeof(Quantizer), 1);
        if (self == NULL) {
            return NULL;
        }
        self->mHasStep = 1;
        self->x4_ = r3;
        self->mStep = step;
    }
    return self;
}

static void RowTransform(f32* row, s32 count) {
    f32* at = sRow + 4;
    f32* smooth;
    f32* rough;
    s32 i;

    memcpy(at, row, count * sizeof(f32));
    for (i = 1; i <= 4; i++) {
        at[-i] = at[i];
        at[count - 1 + i] = at[count - 1 - i];
    }
    count >>= 1;
    smooth = row;
    rough = row + count;
    for (i = count; i != 0; i--) {
        *smooth++ = 0.852699f * at[0] + (0.377403f * (at[1] + at[-1])
            + (0.0378285f * (at[4] + at[-4]) - 0.0238495f * (at[3] + at[-3]) - 0.110624f * (at[2] + at[-2])));
        *rough++ = 0.418092f * (at[2] + at[0]) + (-0.064539f * (at[4] + at[-2]) + 0.040689f * (at[3] + at[-1])) - 0.788486f * at[1];
        at += 2;
    }
}

/* Two points from sums of the smooth values and of the rough ones around them. */
#define EVEN(s, sNear, rFar, rNear)                                                                            \
    *to = 0.788486f * (s) - 0.0406894f * (sNear) - 0.023849f * (rFar) + 0.377403f * (rNear);                   \
    to += pitch
#define ODD(sNear, sFar, rFar, rNear, r)                                                                       \
    *to = 0.418092f * (sNear) - 0.0645389f * (sFar) - 0.037829f * (rFar) + 0.110624f * (rNear) - 0.852699f * (r);   \
    to += pitch

/* The other way: a row becomes every pitch-th point of to. The two points at each end are written out, with their neighbors mirrored. */
static void RowTransformBack(f32* s, s32 count, f32* to, s32 pitch) {
    f32* r;
    s32 i;

    count >>= 1;
    r = s + count;
    EVEN(s[0], s[1] + s[0], r[1] + r[0], r[0] + r[0]);
    ODD(s[1] + s[0], s[2] + s[0], r[2] + r[0], r[1] + r[0], r[0]);
    EVEN(s[1], s[2] + s[1], r[2] + r[1], r[1] + r[1]);
    ODD(s[2] + s[1], s[3] + s[1], r[3] + r[1], r[2] + r[1], r[1]);
    s += 2;
    r += 2;
    for (i = count - 4; i != 0; i--) {
        EVEN(s[0], s[1] + s[-1], r[1] + r[-2], r[0] + r[-1]);
        ODD(s[1] + s[0], s[2] + s[-1], r[2] + r[-2], r[1] + r[-1], r[0]);
        s++;
        r++;
    }
    EVEN(s[0], s[0] + s[-1], r[0] + r[-2], r[0] + r[-1]);
    ODD(s[0] + s[0], s[0] + s[-1], r[0] + r[-2], r[0] + r[-1], r[0]);
    EVEN(s[1], s[1] + s[0], r[1] + r[-1], r[1] + r[0]);
    ODD(s[1] + s[1], s[1] + s[0], r[1] + r[-1], r[1] + r[0], r[1]);
}

static void PlaneTransform(s16** from, f32** to, s32 width, s32 height, s32 levels) {
    s32 w, x, h, y;
    f32* column;
    s32 level;

    sRow = AllocClear((width + height + 8) * 4);
    if (sRow == NULL) {
        fn_8000D214("alloc failed");
        exit(10);
    }
    column = AllocClear(height * sizeof(f32));
    if (column == NULL) {
        fn_8000D214("alloc failed");
        exit(10);
    }
    for (y = 0; y < height; y++) {
        for (x = 0; x < width; x++) {
            to[y][x] = from[y][x];
        }
    }
    for (level = 0; level < levels; level++) {
        w = width >> level;
        h = height >> level;
        for (y = 0; y < h; y++) {
            RowTransform(to[y], w);
        }
        for (x = 0; x < w; x++) {
            for (y = 0; y < h; y++) {
                column[y] = to[y][x];
            }
            RowTransform(column, h);
            for (y = 0; y < h; y++) {
                to[y][x] = column[y];
            }
        }
    }
    GV_FreeMemory(sRow);
    sRow = NULL;
    GV_FreeMemory(column);
}

/* The columns in place, then the rows: each is copied into the locked cache while the one before it is worked on.
 * The game reads the finished points from the second row on (at was moved along the first one by the last columns), and so one row more than
 * there are: the picture is a row too high. The pixels are pairs of points, brightness and one of the colors; the colors have half the size. */
static void PlaneTransformBack(u8* pixels, f32** rows, s32 width, s32 height, s32 levels, s32 plane, f32* cache) {
    f32* buffers[2];
    s32 i, w, h, level;
    f32* column;
    f32* at;
    u32 bytes;
    s32 buffer, k;
    f32* from;
    f32* to;

    column = cache + 0xA20 / 4;
    buffers[0] = column;
    buffers[1] = column + 0x2880 / 4;
    buffer = 0;
    sRow = cache;
    for (level = levels - 1; level >= 0; level--) {
        w = width >> level;
        h = height >> level;
        bytes = (w * sizeof(f32) + 31) & ~31;
        at = rows[0];
        for (i = 0; i < w; i++) {
            from = at;
            to = column;
            for (k = h; k > 0; k--) {
                *to++ = *from;
                from += width;
            }
            RowTransformBack(column, h, at, width);
            at++;
        }
        DCFlushRange(rows[0], bytes);
        LCLoadData(buffers[buffer], rows[0], bytes);
        buffer ^= 1;
        h--;
        for (i = 0; i < h; i++) {
            DCFlushRange(rows[i + 1], bytes);
            LCLoadData(buffers[buffer], rows[i + 1], bytes);
            buffer ^= 1;
            LCQueueWait(1);
            RowTransformBack(buffers[buffer], w, rows[i], 1);
        }
        RowTransformBack(buffers[buffer], w, rows[i], 1);
    }
    switch (plane) {
    case 0:
        for (k = width * height; k != 0; k--) {
            *pixels = *at++;
            pixels += 2;
        }
        break;
    case 1:
        pixels += 2;
    case 2:
        for (i = 0; i < height; i++) {
            for (k = width; k != 0; k--) {
                pixels[1] = *at;
                pixels[0x401] = *at++;
                pixels += 4;
            }
            pixels += 0x400;
        }
        break;
    }
}

void WaveTransformPlane(WavePicture* picture, f32** to, s32 plane) {
    PlaneTransform(picture->mRows[plane], to, picture->mWidth[plane], picture->mHeight[plane], picture->mLevels[plane]);
}

void WaveTransform(WavePicture* picture, WaveTable* table, u32 isBack, u8* pixels) {
    s32 i;

    for (i = 0; i < picture->mPlanes; i++) {
        if (isBack) {
            PlaneTransformBack(pixels, table->mRows[i], picture->mWidth[i], picture->mHeight[i], picture->mLevels[i], i, (f32*)CACHE);
        } else {
            PlaneTransform(picture->mRows[i], table->mRows[i], picture->mWidth[i], picture->mHeight[i], picture->mLevels[i]);
        }
    }
}

/* Rounds a part of the coefficients towards 0. */
void WaveRound(f32** from, s16** to, s32 width, s32 height, s32 pitch, s32 first, f32 step) {
    s32 y;
    f64 scale = 1.0 / step;
    f64 value;
    f32* point;
    s16* out;
    s32 x, sign;

    for (y = 0; y < height; y++) {
        point = *from + first;
        out = *to + first;
        for (x = 0; x < width; x++) {
            value = *point++;
            if (value == 0.0) {
                *out++ = 0;
            } else {
                if (value < 0.0) {
                    value = -value;
                    sign = -1;
                } else {
                    sign = 1;
                }
                *out++ = sign * (s32)(scale * value);
            }
        }
        from++;
        to++;
    }
}

static void PointsToFloats(s16* from, f32* to, s32 width, s32 height, s32 pitch) {
    s32 x, y;
    s32 gap = pitch - width;

    for (y = 0; y < height; y++) {
        for (x = 0; x < width; x += 2) {
            *to++ = *from++;
            *to++ = *from++;
        }
        from += gap;
        to += gap;
    }
}

static void BandsToFloats(WavePicture* picture, WaveTable* table) {
    s32 level, i, w;
    f32** to;
    s32 h;
    s16** from;

    for (i = 0; i < picture->mPlanes; i++) {
        from = picture->mRows[i];
        to = table->mRows[i];
        for (level = picture->mLevels[0]; level > 0; level--) {
            if (level <= picture->mLevels[i]) {
                w = picture->mWidth[i] >> level;
                h = picture->mHeight[i] >> level;
                if (level == picture->mLevels[i]) {
                    PointsToFloats(from[0], to[0], w, h, picture->mWidth[i]);
                }
                PointsToFloats(from[0] + w, to[0] + w, w, h, picture->mWidth[i]);
                PointsToFloats(from[h], to[h], w, h, picture->mWidth[i]);
                PointsToFloats(from[h] + w, to[h] + w, w, h, picture->mWidth[i]);
            }
        }
    }
}

void WaveBandsToFloats(WavePicture* picture, WaveTable* table) {
    BandsToFloats(picture, table);
}
