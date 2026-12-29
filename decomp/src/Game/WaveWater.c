#include "Game/WaveWater.h"
#include "Engine/Actor.h"
#include "Engine/DrawCall.h"
#include "Engine/Light.h"
#include "Engine/Matrix.h"
#include "Engine/Message.h"
#include "Engine/NameHash.h"
#include "Engine/Prim.h"
#include "Engine/Scratchpad.h"
#include "Engine/Script.h"
#include "Engine/Surface.h"
#include "Engine/Transform.h"
#include "Game/Control.h"
#include "Game/Situation.h"
#include "Runtime/String.h"
#include "Sdk/MTX.h"

/* Water whose surface swings: tiles of 15 by 15 heights, each pulled toward the average of its eight neighbors. Whoever is watched and
 * wades through it makes waves. */

enum { kSide = 15, kCells = kSide * kSide };
enum { kPointSide = kSide + 1, kPoints = kPointSide * kPointSide };
enum { kPadSide = kSide + 2 };
enum { kWatched = 8 };

typedef struct WaveTile {
    Vec4 mPlace;                    /* 0x000  its middle */
    Surface* mSurface;              /* 0x010 */
    f32 mHeights[kCells];           /* 0x014  row by row */
    f32 mSpeeds[kCells];            /* 0x398 */
    f32 mFirst[kSide];              /* 0x71C  each row's first height, for the tile beside it */
    f32 mLast[kSide];               /* 0x758 */
    struct WaveTile* mLeft;         /* 0x794  the tiles around it, or NULL */
    struct WaveTile* mRight;        /* 0x798 */
    struct WaveTile* mAbove;        /* 0x79C */
    struct WaveTile* mBelow;        /* 0x7A0 */
    struct WaveTile* mAboveLeft;    /* 0x7A4 */
    struct WaveTile* mAboveRight;   /* 0x7A8 */
    struct WaveTile* mBelowLeft;    /* 0x7AC */
    struct WaveTile* mBelowRight;   /* 0x7B0 */
} WaveTile;
CHECK_SIZEOF(WaveTile, 0x7B4);

/* Somebody who makes waves. */
typedef struct WaveWatched {
    s32 mIsUsed;                    /* 0x00 */
    s32 mName;                      /* 0x04 */
    Control* mControl;              /* 0x08 */
    s32 mTime;                      /* 0x0C  one push every 16 frames */
    Vec4 mLast;                     /* 0x10  where he was in the frame before */
} WaveWatched;
CHECK_SIZEOF(WaveWatched, 0x20);

typedef struct WaveWater {
    Actor mActor;                   /* 0x000 */
    Lighting mLighting;             /* 0x030 */
    Vec4 mPlace;                    /* 0x0B0  its middle */
    s32 mName;                      /* 0x0C0 */
    s32 mMap;                       /* 0x0C4 */
    s32 mFlags;                     /* 0x0C8  1: hidden */
    s32 mNumber;                    /* 0x0CC */
    s32 mArchive;                   /* 0x0D0 */
    s32 mTextureName;               /* 0x0D4 */
    Texture* mTexture;              /* 0x0D8 */
    u8 xdc_[0x10];
    s32 mStepX, mStepZ;             /* 0x0EC  from one point to the next */
    s32 mIsPlain;                   /* 0x0F4  1: it reflects nothing */
    u8 xf8_[8];
    Vec4 x100_, x110_;              /* 0x100  a box (a guess), and whether there is one. Nothing here reads them */
    s32 x120_;                      /* 0x120 */
    u8 x124_[4];
    s32 mFollowsLevel;              /* 0x128  it is as high as lbl_80556DEC */
    s32 x12c_;                      /* 0x12C  Surface.mFlags 0x80 */
    f32 mScale;                     /* 0x130 */
    f32 mPull;                      /* 0x134  toward the average */
    f32 mFast;                      /* 0x138  speeds above this one */
    f32 mSlowing;                   /* 0x13C  get so much of themselves */
    s32 mTilesX, mTilesZ;           /* 0x140 */
    WaveTile* mTiles;               /* 0x148 */
    SurfacePoint (*mPoints[2])[kPoints];    /* 0x14C  of each tile */
    SurfaceQuad (*mQuads)[kCells];  /* 0x154 */
    f32 mAverage;                   /* 0x158  height, is taken away again */
    f32 mStrength;                  /* 0x15C  of the waves that somebody makes */
    Vec4 mMin;                      /* 0x160 */
    Vec4 mMax;                      /* 0x170 */
    Matrix mMatrix;                 /* 0x180 */
    WaveWatched mWatched[kWatched]; /* 0x1C0 */
} WaveWater;
CHECK_SIZEOF(WaveWater, 0x2C0);
CHECK_OFFSETOF(WaveWater, mWatched, 0x1C0);

/* The heights and speeds of a tile with a border of its neighbors' heights. */
typedef struct WavePad {
    f32 mHeights[kPadSide * kPadSide];      /* 0x000 */
    f32 mSpeeds[kPadSide * kPadSide];       /* 0x484 */
} WavePad;
CHECK_OFFSETOF(WavePad, mSpeeds, 0x484);

#define INSIDE (kPadSide + 1)       /* the first one that isn't border */

static s32 sWaveWaters;

/* 0 up to n; rand gives 15 bits */
#define RANDOM_BELOW(n) ((u32)((n) * rand()) >> 15)

static Surface* WaveTileMakeSurface(WaveWater* self, s32 tileX, s32 tileZ) {
    Surface* surface = SurfaceNew(kSurfaceClamps, 0, 0);
    SurfaceQuad* quad;
    s32 z, x;

    if (surface == NULL) {
        return NULL;
    }
    surface->mQuadCount = kCells;
    surface->mQuads = self->mQuads[tileX + tileZ * self->mTilesX];
    surface->mPoints[0] = self->mPoints[0][tileX + tileZ * self->mTilesX];
    surface->mPoints[1] = self->mPoints[1][tileX + tileZ * self->mTilesX];
    for (z = 0; z < kSide; z++) {
        for (x = 0; x < kSide; x++) {
            quad = &surface->mQuads[x + z * kSide];
            quad->mPoints[0] = x + z * kPointSide;
            quad->mPoints[1] = x + 1 + z * kPointSide;
            quad->mPoints[2] = x + (z + 1) * kPointSide;
            quad->mPoints[3] = x + 1 + (z + 1) * kPointSide;
            /* all tiles' quads lie one after the other */
            if (x > 0) {
                quad->mNext[0] = x - 1 + z * kSide;
            } else if (tileX > 0) {
                quad->mNext[0] = z * kSide - kCells + kSide - 1;
            } else {
                quad->mNext[0] = -1;
            }
            if (x < kSide - 1) {
                quad->mNext[1] = x + 1 + z * kSide;
            } else if (tileX < self->mTilesX - 1) {
                quad->mNext[1] = z * kSide + kCells;
            } else {
                quad->mNext[1] = -1;
            }
            if (z > 0) {
                quad->mNext[2] = x + (z - 1) * kSide;
            } else if (tileZ > 0) {
                quad->mNext[2] = x + (kSide - 1) * kSide + self->mTilesX * -kCells;
            } else {
                quad->mNext[2] = -1;
            }
            if (z < kSide - 1) {
                quad->mNext[3] = x + (z + 1) * kSide;
            } else if (tileZ < self->mTilesZ - 1) {
                quad->mNext[3] = x + self->mTilesX * kCells;
            } else {
                quad->mNext[3] = -1;
            }
            quad->mHidden = 0;
        }
    }
    return surface;
}

static void WaveTileInit(WaveWater* self, WaveTile* tile, s32 tileX, s32 tileZ, u8 alpha, u8 alphaMore) {
    Surface* surface = WaveTileMakeSurface(self, tileX, tileZ);
    SurfacePoint* point;
    s32 z, x;

    tile->mSurface = surface;
    if (self->mIsPlain != 1) {
        tile->mSurface->mFlags |= kSurfaceKind1;
    }
    if (self->mArchive == 0x379321) {
        surface->mFlags |= kSurfaceWritesDepth;
    }
    surface->mAlpha = alpha;
    surface->mAlphaMore = alphaMore;
    surface->mTpl = gFoundTpl;
    surface->mTplIndex = self->mTexture->mIndex;
    if (self->x12c_) {
        surface->mFlags |= 0x80;
    }
    surface->x44_ = &self->mLighting;
    surface->mGroups = (s32)CurrentTexture(self->mMap);
    SurfaceShow(surface);
    SurfaceSetDetail(surface, 10);
    surface->mArchive = self->mArchive;
    surface->mTexture = self->mTexture;
    for (z = 0; z < kSide; z++) {
        for (x = 0; x < kSide; x++) {
            s32 range = self->mStepZ;
            f32 speed = (s32)(RANDOM_BELOW(range / 32) - range / 64);

            tile->mSpeeds[x + z * kSide] = speed * self->mScale;
        }
    }
    point = surface->mPoints[0];
    for (z = 0; z < kPointSide; z++) {
        for (x = 0; x < kPointSide; x++) {
            point->mPlace.x = x * self->mStepX - self->mStepX * kSide / 2;
            point->mPlace.z = z * self->mStepZ - self->mStepZ * kSide / 2;
            point->mPlace.y = 0.0f;
            point->mPlace.w = 1.0f;
            point->mAlongX.x = self->mStepX;
            point->mAlongX.z = 0.0f;
            point->mAlongX.y = 0.0f;
            point->mAlongX.w = 0.0f;
            point->mAlongZ.x = 0.0f;
            point->mAlongZ.z = self->mStepZ;
            point->mAlongZ.y = 0.0f;
            point->mAlongZ.w = 0.0f;
            point->mTexCoord.x = x / 4.0f;
            point->mTexCoord.y = z / 4.0f;
            point->mTexCoord.z = 1.0f;
            point->mTexCoord.w = 128.0f;
            point++;
        }
    }
    memcpy(surface->mPoints[1], surface->mPoints[0], sizeof(SurfacePoint) * kPoints);
    SurfaceFindBoxes(surface);
}

static void WaveTileEnd(WaveTile* tile) {
    SurfaceHide(tile->mSurface);
    SurfaceFree(tile->mSurface);
}

static f32 WaveTilePull(WaveWater* self, WaveTile* tile) {
    WavePad* pad = (WavePad*)gScratchpad;
    f32* heights = pad->mHeights;
    s32 i, k;
    f32* inside;
    f32* speeds;
    s32 middle, here;
    SurfacePoint* point;
    s32 left, right, above, below;
    f32 sum;

    {
        s32 i, k;
        f32* to;
        f32* from;

        from = tile->mHeights;
        to = &heights[INSIDE];
        for (i = 0; i < kSide; i++) {
            for (k = 0; k < kSide; k++) {
                *to++ = *from++;
            }
            to += 2;
        }
    }
    /* the border: what the tiles around have there, or the nearest of its own */
    {
        s32 i;
        f32* from;
        f32* to;

        to = &heights[kPadSide];
        if (tile->mLeft != NULL) {
            from = tile->mLeft->mLast;
            for (i = 0; i < kSide; i++) {
                *to = *from++;
                to += kPadSide;
            }
        } else {
            for (i = 0; i < kSide; i++) {
                *to = to[1];
                to += kPadSide;
            }
        }
        to = &heights[kPadSide * 2 - 1];
        if (tile->mRight != NULL) {
            from = tile->mRight->mFirst;
            for (i = 0; i < kSide; i++) {
                *to = *from++;
                to += kPadSide;
            }
        } else {
            for (i = 0; i < kSide; i++) {
                *to = to[-1];
                to += kPadSide;
            }
        }
        to = &heights[1];
        if (tile->mAbove != NULL) {
            from = &tile->mAbove->mHeights[(kSide - 1) * kSide];
        } else {
            from = to + kPadSide;
        }
        for (i = 0; i < kSide; i++) {
            *to++ = *from++;
        }
        to = &heights[(kPadSide - 1) * kPadSide + 1];
        if (tile->mBelow != NULL) {
            from = tile->mBelow->mHeights;
        } else {
            from = to - kPadSide;
        }
        for (i = 0; i < kSide; i++) {
            *to++ = *from++;
        }
        if (tile->mAboveLeft != NULL) {
            heights[0] = tile->mAboveLeft->mHeights[kCells - 1];
        } else {
            heights[0] = heights[INSIDE];
        }
        if (tile->mAboveRight != NULL) {
            heights[kPadSide - 1] = tile->mAboveRight->mHeights[(kSide - 1) * kSide];
        } else {
            heights[kPadSide - 1] = heights[kPadSide * 2 - 2];
        }
        if (tile->mBelowLeft != NULL) {
            heights[(kPadSide - 1) * kPadSide] = tile->mBelowLeft->mHeights[kSide - 1];
        } else {
            heights[(kPadSide - 1) * kPadSide] = heights[kSide * kPadSide + 1];
        }
        if (tile->mBelowRight != NULL) {
            heights[kPadSide * kPadSide - 1] = tile->mBelowRight->mHeights[0];
        } else {
            heights[kPadSide * kPadSide - 1] = heights[kSide * kPadSide + kSide];
        }
    }
    {
        s32 i, k;
        f32* to;
        f32* from;

        inside = &pad->mSpeeds[INSIDE];
        from = tile->mSpeeds;
        to = inside;
        for (i = 0; i < kSide; i++) {
            for (k = 0; k < kSide; k++) {
                *to++ = *from++;
            }
            to += 2;
        }
    }
    SurfaceSwapPoints(tile->mSurface);
    point = tile->mSurface->mPoints[tile->mSurface->mSet];
    speeds = pad->mSpeeds;
    sum = 0.0f;
    above = 0;
    here = kPadSide;
    below = kPadSide * 2;
    for (i = 0; i < kSide; i++) {
        left = 0;
        middle = 1;
        right = 2;
        for (k = 0; k < kSide; k++) {
            f32 speed, corners, beside;

            beside = 1.0f / 6.0f * (heights[left + here] + (heights[right + here] + (heights[middle + below] + heights[middle + above])));
            corners = 1.0f / 12.0f * (heights[left + above] + (heights[left + below] + (heights[right + below] + heights[right + above])));
            speed = beside + corners - heights[middle + here];
            speed = speed * self->mPull + speeds[middle + here];
            if (AbsF(speed) > self->mFast) {
                speed *= self->mSlowing;
            }
            speeds[middle + here] = speed;
            point->mPlace.y = heights[middle + here];
            point->mAlongX.y = 0.5f * (heights[right + here] - heights[left + here]);
            point->mAlongZ.y = 0.5f * (heights[middle + below] - heights[middle + above]);
            point++;
            sum += heights[middle + here];
            left++;
            middle++;
            right++;
        }
        point++;
        above += kPadSide;
        here += kPadSide;
        below += kPadSide;
    }
    sum *= 1.0f / kCells;
    {
        f32* to = tile->mSpeeds;
        s32 i, k;

        for (i = 0; i < kSide; i++) {
            for (k = 0; k < kSide; k++) {
                *to++ = *inside++;
            }
            inside += 2;
        }
    }
    return sum;
}

static void WaveTileMove(WaveTile* tile, f32 average) {
    WavePad* pad = (WavePad*)gScratchpad;
    f32* heights;

    {
        s32 i, k;
        f32* to;
        f32* from;

        heights = &pad->mHeights[INSIDE];
        to = heights;
        from = tile->mHeights;
        for (i = 0; i < kSide; i++) {
            for (k = 0; k < kSide; k++) {
                *to++ = *from++;
            }
            to += 2;
        }
    }
    {
        s32 i, k;
        f32* to;
        f32* speeds;
        f32* from;

        speeds = &pad->mSpeeds[INSIDE];
        to = speeds;
        from = tile->mSpeeds;
        for (i = 0; i < kSide; i++) {
            for (k = 0; k < kSide; k++) {
                *to++ = *from++;
            }
            to += 2;
        }
        {
            f32* moved = heights;
            s32 z, x;

            for (z = 0; z < kSide; z++) {
                for (x = 0; x < kSide; x++) {
                    *moved++ += *speeds++ - average;
                }
                speeds += 2;
                moved += 2;
            }
        }
    }
    {
        s32 i, k;
        f32* to = tile->mHeights;

        for (i = 0; i < kSide; i++) {
            for (k = 0; k < kSide; k++) {
                *to++ = *heights++;
            }
            heights += 2;
        }
    }
    {
        f32* to;
        f32* from;
        s32 i;

        from = &pad->mHeights[INSIDE];
        to = tile->mFirst;
        for (i = 0; i < kSide; i++) {
            *to++ = *from;
            from += kPadSide;
        }
    }
    {
        f32* to;
        f32* from;
        s32 i;

        from = &pad->mHeights[kPadSide * 2 - 2];
        to = tile->mLast;
        for (i = 0; i < kSide; i++) {
            *to++ = *from;
            from += kPadSide;
        }
    }
}

static void WaveWaterPush(WaveWater* self, Vec4* at, f32 power) {
    s32 tileZ, tileX;

    for (tileZ = 0; tileZ < self->mTilesZ; tileZ++) {
        for (tileX = 0; tileX < self->mTilesX; tileX++) {
            WaveTile* tile = &self->mTiles[tileX + tileZ * self->mTilesX];
            f32 atX, atZ, tileAtZ, lowX, lowZ, highX, highZ;

            tileAtZ = tile->mPlace.z;
            atX = tile->mPlace.x + (at->x - tile->mPlace.x) / self->mScale;
            atZ = tileAtZ + (at->z - tileAtZ) / self->mScale;
            lowX = tile->mPlace.x - 7.5f * self->mStepX;
            lowZ = tileAtZ - 7.5f * self->mStepZ;
            highX = tile->mPlace.x + 7.5f * self->mStepX;
            highZ = tileAtZ + 7.5f * self->mStepZ;
            if (atX < highX && atX >= lowX && atZ < highZ && atZ >= lowZ) {
                f32* height0;
                f32* height1;
                f32* height2;
                f32* height3;
                f32* speed0;
                f32* speed1;
                f32* speed2;
                f32* speed3;
                s32 x = (s32)(atX - lowX) / self->mStepX;
                s32 z = (s32)(atZ - lowZ) / self->mStepZ;
                f32 partX, partZ;

                partX = (atX - (lowX + x * self->mStepX)) / self->mStepX;
                partZ = (atZ - (lowZ + z * self->mStepZ)) / self->mStepZ;
                height1 = height2 = height3 = height0 = &tile->mHeights[x + z * kSide];
                speed1 = speed2 = speed3 = speed0 = &tile->mSpeeds[x + z * kSide];
                if (x + 1 < kSide) {
                    height1 = &tile->mHeights[x + z * kSide + 1];
                    speed1 = &tile->mSpeeds[x + z * kSide + 1];
                } else if (tile->mRight != NULL) {
                    height1 = &tile->mRight->mHeights[z * kSide];
                    speed1 = &tile->mRight->mSpeeds[z * kSide];
                }
                if (z + 1 < kSide) {
                    height2 = &tile->mHeights[x + (z + 1) * kSide];
                    speed2 = &tile->mSpeeds[x + (z + 1) * kSide];
                } else if (tile->mBelow != NULL) {
                    height2 = &tile->mBelow->mHeights[x];
                    speed2 = &tile->mBelow->mSpeeds[x];
                }
                if (x + 1 < kSide && z + 1 < kSide) {
                    height3 = &tile->mHeights[x + 1 + (z + 1) * kSide];
                    speed3 = &tile->mSpeeds[x + 1 + (z + 1) * kSide];
                } else {
                    WaveTile* next;

                    x++;
                    z++;
                    if (x == kSide && z == kSide) {
                        next = tile->mBelowRight;
                        x = 0;
                        z = 0;
                    } else if (x == kSide) {
                        next = tile->mRight;
                        x = 0;
                    } else {
                        next = tile->mBelow;
                        z = 0;
                    }
                    if (next != NULL) {
                        height3 = &next->mHeights[x + z * kSide];
                        speed3 = &next->mSpeeds[x + z * kSide];
                    }
                }
                *height0 -= (1.0f - partZ) * (power * (1.0f - partX));
                *height1 -= (1.0f - partZ) * (power * partX);
                *height2 -= partZ * (power * (1.0f - partX));
                *height3 -= partZ * (power * partX);
                *speed0 = (1.0f - partZ) * (power * (1.0f - partX));
                *speed1 = (1.0f - partZ) * (power * partX);
                *speed2 = partZ * (power * (1.0f - partX));
                *speed3 = partZ * (power * partX);
            }
        }
    }
}

static Control* WaveWaterControl(s32 maps, u32 name) {
    Control* control;
    Control** at = gControls;
    s32 i;

    for (i = 0; i < gControlCount; i++, at++) {
        control = *at;
        if (control->mName == name && control->mMapBit & maps) {
            return control;
        }
    }
    return NULL;
}

static void WaveWaterWatch(WaveWater* self, s32 name) {
    Control* control = WaveWaterControl(self->mMap, name);
    s32 i;

    if (control != NULL) {
        for (i = 0; i < kWatched; i++) {
            WaveWatched* watched = &self->mWatched[i];

            if (watched->mIsUsed == 0) {
                watched->mIsUsed = 1;
                watched->mControl = control;
                watched->mName = name;
                watched->mLast = control->mPosition;
                watched->mTime = RANDOM_BELOW(64);
                return;
            }
        }
        if (i == kWatched) {
            return;     /* no room */
        }
    }
}

/* Forgets the first one, whatever the name: the game's mistake. */
static void WaveWaterForget(WaveWater* self, s32 name) {
    s32 i;

    for (i = 0; i < kWatched; i++) {
        WaveWatched* watched = &self->mWatched[i];

        if (watched->mIsUsed) {
            watched->mIsUsed = 0;
            return;
        }
    }
}

static void WaveWaterCheckWatched(WaveWater* self) {
    WaveWatched* watched;
    s32 i;

    for (i = 0; i < kWatched; i++) {
        watched = &self->mWatched[i];

        if (watched->mIsUsed) {
            Control* control = WaveWaterControl(self->mMap, watched->mName);

            if (control == NULL || control != watched->mControl) {
                watched->mIsUsed = 0;
            }
        }
    }
}

/* Up to the next power of two, the size of the whole picture that the texture is a part of. The width is dropped; that the height is the
 * result is a guess: it is left in r3, but nobody reads it. */
static s32 WaveWaterTextureSize(Texture* texture) {
    s32 size;
    s32 width = 1 << (s32)(texture->mTex0 >> 26 & 0xF);
    s32 height = 1 << (s32)(texture->mTex0 >> 30 & 0xF);

    width = width * texture->mScaleU;
    for (size = 1; size < width; size <<= 1) {
    }
    height = height * texture->mScaleV;
    for (size = 1; size < height; size <<= 1) {
    }
    return size;
}

static void WaveWaterUpdate(WaveWater* self) {
    s32 i;
    s32 count;
    s32 tileZ, tileX;
    s32 seen;
    Vec4 way;
    Message* message;
    f32 average = 0.0f;

    WaveWaterCheckWatched(self);
    count = MessagesFor(self->mName, &message);
    if (count > 0) {
        for (; count > 0; count--, message++) {
            switch (message->mWords[0]) {
            case 0:
                WaveWaterWatch(self, message->mWords[1]);
                break;
            case 1:
                WaveWaterForget(self, message->mWords[1]);
                break;
            case 0x100:
                self->mPlace.x = message->mWords[1];
                self->mPlace.y = message->mWords[2];
                self->mPlace.z = message->mWords[3];
                break;
            case 0x101:
                self->mStrength = message->mWords[1];
                break;
            case 0x102:
                self->mFlags &= ~1;
                break;
            case 0x103:
                self->mFlags |= 1;
                break;
            }
        }
    }
    for (i = 0; i < kWatched; i++) {
        WaveWatched* watched = &self->mWatched[i];

        if (watched->mIsUsed) {
            Control* control = watched->mControl;
            f32 xx, yy, zz, speed, height;

            PSVEC4Subtract(&control->mPosition, &watched->mLast, &way);
            xx = way.x * way.x;
            yy = way.y * way.y;
            zz = way.z * way.z;
            speed = SqrtAbs(xx + yy + zz);
            if (speed > 100.0f) {
                speed = 100.0f;
            }
            height = control->mPosition.y - self->mPlace.y;
            if (height < 1000.0f && height > -1000.0f) {
                watched->mTime = (watched->mTime + 1) & 0xF;
                if (watched->mTime == 0) {
                    WaveWaterPush(self, &watched->mLast, speed * self->mStrength);
                }
            }
            watched->mLast = control->mPosition;
        }
    }
    seen = -1;
    for (tileZ = 0; tileZ < self->mTilesZ; tileZ++) {
        for (tileX = 0; tileX < self->mTilesX; tileX++) {
            WaveTile* tile = &self->mTiles[tileX + tileZ * self->mTilesX];

            if (ChannelsMissBoxAll(&tile->mSurface->mMatrix, &tile->mSurface->mBox.mLeast, &tile->mSurface->mBox.mMost) == -1
                || self->mFlags & 1) {
                tile->mSurface->mFlags |= 3;
            } else {
                seen = 0;
                tile->mSurface->mFlags &= ~3;
            }
        }
    }
    if (self->mFollowsLevel) {
        self->mPlace.y = lbl_80556DEC;
        for (tileZ = 0; tileZ < self->mTilesZ; tileZ++) {
            for (tileX = 0; tileX < self->mTilesX; tileX++) {
                WaveTile* tile = &self->mTiles[tileX + tileZ * self->mTilesX];

                tile->mPlace.x = self->mPlace.x + self->mScale * (self->mStepX * kSide * (0.5f + (tileX - 0.5f * self->mTilesX)));
                tile->mPlace.y = lbl_80556DEC;
                tile->mPlace.z = self->mPlace.z + self->mScale * (self->mStepZ * kSide * (0.5f + (tileZ - 0.5f * self->mTilesZ)));
                tile->mSurface->mMatrix.mRow[3].x = tile->mPlace.x;
                tile->mSurface->mMatrix.mRow[3].y = tile->mPlace.y;
                tile->mSurface->mMatrix.mRow[3].z = tile->mPlace.z;
            }
        }
    }
    for (tileZ = 0; tileZ < self->mTilesZ; tileZ++) {
        for (tileX = 0; tileX < self->mTilesX; tileX++) {
            WaveTile* tile = &self->mTiles[tileX + tileZ * self->mTilesX];

            if (seen != -1) {
                WaveTileMove(tile, self->mAverage);
            }
        }
    }
    for (tileZ = 0; tileZ < self->mTilesZ; tileZ++) {
        for (tileX = 0; tileX < self->mTilesX; tileX++) {
            WaveTile* tile = &self->mTiles[tileX + tileZ * self->mTilesX];

            if (seen != -1) {
                average = WaveTilePull(self, tile);     /* only the last tile's counts: the game's mistake */
            }
        }
    }
    self->mAverage = average / (self->mTilesX * self->mTilesZ);
    /* the points on a tile's edge are the first ones of the next */
    for (tileZ = 0; tileZ < self->mTilesZ; tileZ++) {
        for (tileX = 0; tileX < self->mTilesX; tileX++) {
            WaveTile* tile = &self->mTiles[tileX + tileZ * self->mTilesX];

            if (seen != -1) {
                SurfacePoint* from;
                SurfacePoint* to;
                s32 k;

                if (tile->mLeft != NULL) {
                    from = tile->mSurface->mPoints[tile->mSurface->mSet];
                    to = tile->mLeft->mSurface->mPoints[tile->mLeft->mSurface->mSet];
                    for (k = 0; k < kSide; k++) {
                        to[k * kPointSide + kSide].mPlace.y = from[k * kPointSide].mPlace.y;
                        to[k * kPointSide + kSide].mAlongX = from[k * kPointSide].mAlongX;
                        to[k * kPointSide + kSide].mAlongZ = from[k * kPointSide].mAlongZ;
                    }
                }
                if (tile->mAbove != NULL) {
                    from = tile->mSurface->mPoints[tile->mSurface->mSet];
                    to = tile->mAbove->mSurface->mPoints[tile->mAbove->mSurface->mSet];
                    for (k = 0; k < kSide; k++) {
                        to[k + kSide * kPointSide].mPlace.y = from[k].mPlace.y;
                        to[k + kSide * kPointSide].mAlongX = from[k].mAlongX;
                        to[k + kSide * kPointSide].mAlongZ = from[k].mAlongZ;
                    }
                }
                if (tile->mAboveLeft != NULL) {
                    from = tile->mSurface->mPoints[tile->mSurface->mSet];
                    to = tile->mAboveLeft->mSurface->mPoints[tile->mAboveLeft->mSurface->mSet];
                    to[kPoints - 1].mPlace.y = from[0].mPlace.y;
                    to[kPoints - 1].mAlongX.y = from[0].mAlongX.y;
                    to[kPoints - 1].mAlongZ.y = from[0].mAlongZ.y;
                }
            }
        }
    }
}

static void WaveWaterEnd(WaveWater* self) {
    s32 tileZ, tileX;

    for (tileZ = 0; tileZ < self->mTilesZ; tileZ++) {
        for (tileX = 0; tileX < self->mTilesX; tileX++) {
            WaveTileEnd(&self->mTiles[tileX + tileZ * self->mTilesX]);
        }
    }
    sWaveWaters = 0;
}

/* "t": the texture's archive and name, "p": the place, "w": pull, slowing, fast, "s": the scale (256 is 1), "f": how strong waves are,
   "c": it is as high as the level's water, "i": a box, "a": Surface.mFlags 0x80, "h", "l": Surface.mAlphaMore, mAlpha */
static s32 WaveWaterInit(WaveWater* self, s32 name, s32 map) {
    s32 tileZ, tileX;
    u8 alpha;
    u8 alphaMore;
    WaveTile* tile;
    Texture* texture;
    Vec4 place;

    self->mName = name;
    self->mMap = map;
    gCurrentMap = map;
    alpha = 0x20;
    alphaMore = 0x80;
    self->mLighting.mColors[3].x = 128.0f;
    self->mLighting.mColors[3].y = 128.0f;
    self->mLighting.mColors[3].z = 128.0f;
    self->mLighting.mColors[3].w = 128.0f;
    if (ScriptFind('t') != NULL) {
        self->mArchive = ScriptNextNumber();
        self->mTextureName = ScriptNextNumber();
    } else {
        self->mArchive = NameHash("wave");
        self->mTextureName = NameHash("wave06");
    }
    if (ScriptFind('p') != NULL) {
        place.x = ScriptNextNumber();
        place.y = ScriptNextNumber();
        place.z = ScriptNextNumber();
    } else {
        place = lbl_7F493220;
    }
    self->mPlace = place;
    if (ScriptFind('w') != NULL) {
        self->mPull = ScriptNextNumber() / 200.0f;
        self->mSlowing = ScriptNextNumber() / 200.0f;
        self->mFast = ScriptNextNumber();
    } else {
        self->mPull = 0.2f;
        self->mSlowing = 0.8f;
        self->mFast = 3.0f;
    }
    if (ScriptFind('s') != NULL) {
        self->mScale = ScriptNextNumber() / 256.0f;
    } else {
        self->mScale = 1.0f;
    }
    if (ScriptFind('f') != NULL) {
        self->mStrength = ScriptNextNumber();
    } else {
        self->mStrength = 10.0f;
    }
    if (ScriptFind('c') != NULL) {
        self->mFollowsLevel = 1;
    }
    if (ScriptFind('i') != NULL) {
        self->x100_.x = ScriptNextNumber();
        self->x100_.y = ScriptNextNumber();
        self->x100_.z = ScriptNextNumber();
        self->x110_.x = ScriptNextNumber();
        self->x110_.y = ScriptNextNumber();
        self->x110_.z = ScriptNextNumber();
        self->x100_.w = self->x110_.w = 1.0f;
        self->x120_ = 1;
    }
    if (ScriptFind('a') != NULL) {
        self->x12c_ = 1;
    }
    if (ScriptFind('h') != NULL) {
        alphaMore = ScriptNextNumber();
    }
    if (ScriptFind('l') != NULL) {
        alpha = ScriptNextNumber();
    }
    texture = TextureFindIn(self->mArchive, self->mTextureName);
    self->mTexture = texture;
    WaveWaterTextureSize(texture);
    for (tileZ = 0; tileZ < self->mTilesZ; tileZ++) {
        for (tileX = 0; tileX < self->mTilesX; tileX++) {
            tile = &self->mTiles[tileX + tileZ * self->mTilesX];
            WaveTileInit(self, tile, tileX, tileZ, alpha, alphaMore);
            tile->mPlace.x = place.x + self->mScale * (self->mStepX * kSide * (0.5f + (tileX - 0.5f * self->mTilesX)));
            tile->mPlace.y = place.y;
            tile->mPlace.z = place.z + self->mScale * (self->mStepZ * kSide * (0.5f + (tileZ - 0.5f * self->mTilesZ)));
            tile->mPlace.w = 1.0f;
            tile->mSurface->mMatrix.mRow[3].x = tile->mPlace.x;
            tile->mSurface->mMatrix.mRow[3].y = tile->mPlace.y;
            tile->mSurface->mMatrix.mRow[3].z = tile->mPlace.z;
            PSVEC4Scale(&tile->mSurface->mMatrix.mRow[0], &tile->mSurface->mMatrix.mRow[0], self->mScale);
            PSVEC4Scale(&tile->mSurface->mMatrix.mRow[1], &tile->mSurface->mMatrix.mRow[1], self->mScale);
            PSVEC4Scale(&tile->mSurface->mMatrix.mRow[2], &tile->mSurface->mMatrix.mRow[2], self->mScale);
            if (tileX > 0) {
                tile->mLeft = &self->mTiles[tileX - 1 + tileZ * self->mTilesX];
            }
            if (tileX < self->mTilesX - 1) {
                tile->mRight = &self->mTiles[tileX + 1 + tileZ * self->mTilesX];
            }
            if (tileZ > 0) {
                tile->mAbove = &self->mTiles[tileX + (tileZ - 1) * self->mTilesX];
            }
            if (tileZ < self->mTilesZ - 1) {
                tile->mBelow = &self->mTiles[tileX + (tileZ + 1) * self->mTilesX];
            }
            if (tileX > 0 && tileZ > 0) {
                tile->mAboveLeft = &self->mTiles[tileX - 1 + (tileZ - 1) * self->mTilesX];
            }
            if (tileX < self->mTilesX - 1 && tileZ > 0) {
                tile->mAboveRight = &self->mTiles[tileX + 1 + (tileZ - 1) * self->mTilesX];
            }
            if (tileX > 0 && tileZ < self->mTilesZ - 1) {
                tile->mBelowLeft = &self->mTiles[tileX - 1 + (tileZ + 1) * self->mTilesX];
            }
            if (tileX < self->mTilesX - 1 && tileZ < self->mTilesZ - 1) {
                tile->mBelowRight = &self->mTiles[tileX + 1 + (tileZ + 1) * self->mTilesX];
            }
        }
    }
    self->mMax.x = self->mScale * (self->mTilesX * (self->mStepX * kSide) / 2);
    self->mMax.z = self->mScale * (self->mTilesZ * (self->mStepZ * kSide) / 2);
    self->mMax.y = 500.0f;
    self->mMax.w = 1.0f;
    self->mMin.x = -self->mMax.x;
    self->mMin.z = -self->mMax.z;
    self->mMin.y = -self->mMax.y;
    self->mMin.w = 1.0f;
    PSMTX44Identity(&self->mMatrix);
    self->mMatrix.mRow[3] = place;
    self->mNumber = sWaveWaters++;
    return 0;
}

/* "n": how many tiles in each direction, "d": from one point to the next in each, "r": 1: it reflects nothing */
void* NewWaveWater(s32 name, s32 map) {
    s32 bothSize;
    s32 tilesX, tilesZ;
    s32 quadsSize;
    s32 tilesSize, pointsSize;
    s32 tiles, points;
    WaveWater* self;

    if (ScriptFind('n') != NULL) {
        tilesX = ScriptNextNumber();
        tilesZ = ScriptNextNumber();
    } else {
        tilesX = 1;
        tilesZ = 1;
    }
    tilesSize = tilesZ * (tilesX * sizeof(WaveTile));
    pointsSize = tilesZ * (tilesX * sizeof(SurfacePoint)) * kPoints;
    bothSize = pointsSize * 2;
    quadsSize = tilesZ * (tilesX * sizeof(SurfaceQuad)) * kCells;
    self = ActorNew(6, 0x2000, sizeof(WaveWater) + tilesSize + bothSize + quadsSize, 0);
    self->mTilesX = tilesX;
    self->mTilesZ = tilesZ;
    if (ScriptFind('d') != NULL) {
        self->mStepX = ScriptNextNumber();
        self->mStepZ = ScriptNextNumber();
    } else {
        self->mStepX = 1800;
        self->mStepZ = 1800;
    }
    if (ScriptFind('r') != NULL) {
        self->mIsPlain = ScriptNextNumber();
    } else {
        self->mIsPlain = 0;
    }
    tiles = (s32)(self + 1);
    points = tilesSize + tiles;
    self->mTiles = (WaveTile*)tiles;
    self->mPoints[0] = (void*)points;
    self->mPoints[1] = (void*)(pointsSize + points);
    self->mQuads = (void*)(points + bothSize);
    if (self != NULL) {
        ActorSetFuncs(self, (ActorFunc)WaveWaterUpdate, (ActorFunc)WaveWaterEnd);
        self->mActor.mFlags |= 0x80;
        self->mActor.mSibling = NULL;
        self->mActor.mOwner = NULL;
        self->mActor.mChild = NULL;
        self->mActor.mMessage = ActorDefaultMessage;
        if (WaveWaterInit(self, name, map) < 0) {
            ActorEnd(self);
            return NULL;
        }
    }
    return self;
}
