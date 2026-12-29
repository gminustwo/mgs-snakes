#include "Engine/Memory.h"
#include "Lib/WavePicture.h"
#include "Runtime/String.h"

void* AllocClear(s32 size) {
    void* p = GV_AllocMemory(size);

    if (p != NULL) {
        memset(p, 0, size);
    }
    return p;
}

WavePicture* NewWavePicture(s32* widths, s32* heights) {
    WavePicture* self;
    s16** rows;
    s32 i, y;

    self = AllocClear(sizeof(WavePicture));
    if (self == NULL) {
        return NULL;
    }
    self->mPlanes = kWavePlanes;
    self->mAllBytes = 0;
    self->mAllPoints = 0;
    for (i = 0; i < kWavePlanes; i++) {
        self->mWidth[i] = widths[i];
        self->mHeight[i] = heights[i];
        self->mPoints[i] = widths[i] * heights[i];
        self->mBytes[i] = self->mPoints[i] * sizeof(s16);
        self->mAllBytes += self->mBytes[i];
        self->mAllPoints += self->mPoints[i];
    }
    if ((self->mRows = AllocClear(kWavePlanes * sizeof(s16**))) == NULL) {
        WavePictureFree(self);
        return NULL;
    }
    for (i = 0; i < kWavePlanes; i++) {
        self->mRows[i] = AllocClear((heights[i] + 1) * sizeof(s16*));
        rows = self->mRows[i];
        if (rows == NULL) {
            WavePictureFree(self);
            return NULL;
        }
        rows[0] = AllocClear(self->mBytes[i] + heights[i]);
        if (rows[0] == NULL) {
            WavePictureFree(self);
            return NULL;
        }
        for (y = 1; y <= heights[i]; y++) {
            rows[y] = rows[y - 1] + widths[i];
        }
    }
    self->mLevels[0] = 3;
    self->mLevels[1] = 3;
    self->mLevels[2] = 3;
    return self;
}

void WavePictureClear(WavePicture* self) {
    s32 i;

    for (i = 0; i < self->mPlanes; i++) {
        memset(self->mRows[i][0], 0, self->mBytes[i]);
    }
}

void WavePictureFree(WavePicture* self) {
    s32 i;

    if (self != NULL) {
        if (self->mRows != NULL) {
            for (i = 0; i < self->mPlanes; i++) {
                if (self->mRows[i] != NULL) {
                    if (self->mRows[i][0] != NULL) {
                        GV_FreeMemory(self->mRows[i][0]);
                    }
                    GV_FreeMemory(self->mRows[i]);
                }
            }
            GV_FreeMemory(self->mRows);
        }
        GV_FreeMemory(self);
    }
}

void WaveTableFree(WaveTable* self) {
    s32 i;

    if (self != NULL) {
        if (self->mRows != NULL) {
            for (i = 0; i < self->mPlanes; i++) {
                if (self->mRows[i] != NULL) {
                    if (self->mRows[i][0] != NULL) {
                        GV_FreeMemory(self->mRows[i][0]);
                    }
                    GV_FreeMemory(self->mRows[i]);
                }
            }
            GV_FreeMemory(self->mRows);
        }
        GV_FreeMemory(self);
    }
}

WaveTable* NewWaveTable(s32* widths, s32* heights, s32 planes) {
    WaveTable* self;
    f32** rows;
    s32 i, y;

    self = AllocClear(sizeof(WaveTable));
    if (self == NULL) {
        return NULL;
    }
    self->mPlanes = planes;
    self->mAllBytes = 0;
    self->mAllPoints = 0;
    for (i = 0; i < planes; i++) {
        self->mWidth[i] = widths[i];
        self->mHeight[i] = heights[i];
        self->mPoints[i] = widths[i] * heights[i];
        self->mBytes[i] = self->mPoints[i] * sizeof(f32);
        self->mAllBytes += self->mBytes[i];
        self->mAllPoints += self->mPoints[i];
    }
    if ((self->mRows = AllocClear(planes * sizeof(f32**))) == NULL) {
        WaveTableFree(self);
        return NULL;
    }
    for (i = 0; i < planes; i++) {
        if ((self->mRows[i] = AllocClear((heights[i] + 1) * sizeof(f32*))) == NULL) {
            WaveTableFree(self);
            return NULL;
        }
        rows = self->mRows[i];
        rows[0] = AllocClear(self->mBytes[i] + heights[i]);
        if (rows[0] == NULL) {
            WaveTableFree(self);
            return NULL;
        }
        for (y = 1; y <= heights[i]; y++) {
            rows[y] = rows[y - 1] + widths[i];
        }
    }
    return self;
}

/* It writes to the new one before it looks whether there is one. */
WaveTable* NewWaveTableFor(WavePicture* picture) {
    WaveTable* self = NewWaveTable(picture->mWidth, picture->mHeight, picture->mPlanes);

    self->mLevels[0] = picture->mLevels[0];
    self->mLevels[1] = picture->mLevels[1];
    self->mLevels[2] = picture->mLevels[2];
    if (self == NULL) {
        return NULL;
    }
    return self;
}
