#include "Engine/Actor.h"
#include "Engine/Channel.h"
#include "Engine/DrawCall.h"
#include "Engine/Matrix.h"
#include "Engine/Memory.h"
#include "Engine/Message.h"
#include "Engine/ObjectDraw.h"
#include "Engine/Script.h"
#include "Engine/gcn_dgd.h"
#include "Game/SoundPlace.h"
#include "Sdk/GXVert.h"
#include "Sdk/OS.h"

/* The picture is cut into shards, small hexagons that glitter and come off one after the other: the change from one scene to the next (a
   guess). What was on the screen when it began is kept as a texture for them. A script starts it. */

enum { kWidth = 512, kHeight = 448 };
enum { kRows = 15, kColumns = 11, kShards = 8 * kColumns + 7 * (kColumns - 1) };        /* every other row has one fewer */
enum { kPointRows = 16, kPointColumns = 23, kFillPoints = 6, kEdgePoints = 7 };

enum {                              /* ScreenShards.mFlags */
    kShardsAppear = 1,              /* the other sound, and drawn by another function: ShardsMakeAppear */
    kShardsLast = 2,                /* all are gone: this is the last frame but one */
    kShardsDone = 4
};

typedef struct ScreenPoint {
    s16 x, y;
} ScreenPoint;

typedef struct ShardPoint {
    f32 x, y;                       /* pixels */
} ShardPoint;

typedef struct Shard {
    s16 mTime;                      /* 0x00  counts down to 0; the first ones begin at 0xC00 */
    s16 mGray;                      /* 0x02 */
    u16 mCorners[kFillPoints];      /* 0x04  as a strip */
    ShardPoint mMiddle;             /* 0x10 */
    struct Shard* mNext;            /* 0x18  in the list it is drawn with */
} Shard;
CHECK_SIZEOF(Shard, 0x1C);

typedef struct ScreenShards {
    Actor mActor;                                       /* 0x0000 */
    void* x30_[2];                                      /* 0x0030  only given back and handed on */
    ScreenPoint* mPlaces[2];                            /* 0x0038  sixteenths of a pixel; one side is drawn, the other one written */
    ScreenPoint* mTexCoords[2];                         /* 0x0040  4096 is the whole picture */
    GXColor* mColors[2];                                /* 0x0048 */
    ScreenPoint* mEdgePlaces[2];                        /* 0x0050  the lines around them */
    ScreenPoint* mEdgeTexCoords[2];                     /* 0x0058 */
    GXColor* mEdgeColors[2];                            /* 0x0060 */
    u8 x68_[8];
    Shard mShards[kShards];                             /* 0x0070 */
    ShardPoint mPoints[kPointRows * kPointColumns];     /* 0x11B8 */
    DrawCall* mDraw;                                    /* 0x1D38 */
    s32 mName;                                          /* 0x1D3C  a message to it whose first word is 0 ends it */
    u8 x1d40_[4];
    s32 mFlags;                                         /* 0x1D44 */
    s32 mStep;                                          /* 0x1D48  how fast mTime goes */
    u32 mColor;                                         /* 0x1D4C */
    s32 mCallback;                                      /* 0x1D50  a function of the script for the end, or 0 */
    s32 mCounts[3];                                     /* 0x1D54  how many of each kind */
    GXTexObj mTexture;                                  /* 0x1D60 */
    u8* mPicture;                                       /* 0x1D80 */
    u8 x1d84_[0xC];
} ScreenShards;
CHECK_SIZEOF(ScreenShards, 0x1D90);
CHECK_OFFSETOF(ScreenShards, mPoints, 0x11B8);
CHECK_OFFSETOF(ScreenShards, mTexture, 0x1D60);

static ScreenShards* sShards;       /* 8057F7E8  the only one, or NULL */

/* The shards of a list as strips, one Begin for each. kind 2: those that wait still, 1: in between, 0: the first to go. Returns the end. */
static ScreenPoint* ShardsMakeLeave(ScreenPoint* places, ScreenPoint* texCoords, GXColor* colors, Shard* shard, s32 count,
                                    ShardPoint* points, u32 color, s32 kind, s32 draw, s32 first) {
    ScreenPoint* place = places;
    s32 i, k;
    s32 r, g, b, a;
    f32 left, top, width, height;

    if (kind == 0) {
        left = 32.0f;
        top = 32.0f;
        width = 448.0f;
        height = 384.0f;
    } else if (kind == 1) {
        left = 32.0f;
        top = 32.0f;
        width = 448.0f;
        height = 384.0f;
    } else if (kind == 2) {
        left = 0.0f;
        top = 0.0f;
        width = 512.0f;
        height = 448.0f;
    } else {
        left = 0.0f;
        top = 0.0f;
        width = 512.0f;
        height = 448.0f;
    }
    r = color >> 24;
    g = color >> 16 & 0xFF;
    b = color >> 8 & 0xFF;
    for (i = 0; i < count; i++) {
        if (kind == 0) {
            r = shard->mGray;
            g = shard->mGray;
            b = shard->mGray;
            a = 128.0f - 128.0f * (shard->mTime - 0xA00) / 512.0f;
        } else if (kind == 1) {
            r = shard->mGray;
            g = shard->mGray;
            b = shard->mGray;
            a = 128.0f * (shard->mTime - 0x800) / 512.0f;
        } else if (kind == 2) {
            a = 128.0f - 128.0f * shard->mTime / 2048.0f;
        } else {
            a = 0;
        }
        if (draw) {
            GXBegin(kGXTriangleStrip, 4, kFillPoints);
        }
        if (a != 0) {
            a *= 2;
            a -= 1;
        }
        for (k = 0; k < kFillPoints; k++) {
            ShardPoint* point = &points[shard->mCorners[k]];
            f32 x = point->x;
            f32 y = point->y;
            s32 v, u;

            if (x < 0.0f) {
                x = 0.0f;
            } else if (x > 512.0f) {
                x = 512.0f;
            }
            if (y < 0.0f) {
                y = 0.0f;
            } else if (y > 448.0f) {
                y = 448.0f;
            }
            u = x * (width / 512.0f) + left;
            v = y * (height / 448.0f) + top;
            u = 4096.0f * (u / 512.0f);
            v = 4096.0f * (v / 448.0f);
            place->x = 512.0f * (16.0f * x) / 512.0f;
            place->y = 448.0f * (16.0f * y) / 448.0f;
            texCoords->x = u;
            texCoords->y = v;
            colors->r = r;
            colors->g = g;
            colors->b = b;
            colors->a = a;
            if (draw) {
                GXPosition1x16(first);
                GXColor1x16(first);
                GXTexCoord1x16(first);
            }
            place++;
            texCoords++;
            colors++;
            first++;
        }
        if (draw) {
            GXEnd();
        }
        shard = shard->mNext;
    }
    return place;
}

/* The same for kShardsAppear, but with a single Begin: a mistake, for a display list of it would join all shards. Nobody draws with it. */
static ScreenPoint* ShardsMakeAppear(ScreenPoint* places, ScreenPoint* texCoords, GXColor* colors, Shard* shard, s32 count,
                                     ShardPoint* points, u32 color, s32 kind, s32 draw, s32 first) {
    ScreenPoint* place = places;
    s32 i, k;
    s32 r, g, b, a;
    f32 left, top, width, height;

    if (kind == 0) {
        left = 0.0f;
        top = 0.0f;
        width = 512.0f;
        height = 448.0f;
    } else if (kind == 1) {
        left = 32.0f;
        top = 32.0f;
        width = 448.0f;
        height = 384.0f;
    } else if (kind == 2) {
        left = 32.0f;
        top = 32.0f;
        width = 448.0f;
        height = 384.0f;
    } else {
        left = 0.0f;
        top = 0.0f;
        width = 512.0f;
        height = 448.0f;
    }
    r = color >> 24;
    g = color >> 16 & 0xFF;
    b = color >> 8 & 0xFF;
    if (draw) {
        GXBegin(kGXTriangleStrip, 4, count * kFillPoints);
    }
    for (i = 0; i < count; i++) {
        if (kind == 0) {
            a = 128.0f * (shard->mTime - 0xA00) / 512.0f;
            if (a > 128) {
                a = 128;
            }
        } else if (kind == 1) {
            r = shard->mGray;
            g = shard->mGray;
            b = shard->mGray;
            a = 128.0f - 128.0f * (shard->mTime - 0x800) / 512.0f;
        } else if (kind == 2) {
            r = shard->mGray;
            g = shard->mGray;
            b = shard->mGray;
            a = 128.0f * shard->mTime / 2048.0f;
        } else {
            a = 0;
        }
        if (a != 0) {
            a *= 2;
            a -= 1;
        }
        for (k = 0; k < kFillPoints; k++) {
            ShardPoint* point = &points[shard->mCorners[k]];
            f32 x = point->x;
            f32 y = point->y;
            s32 v, u;

            if (x < 0.0f) {
                x = 0.0f;
            } else if (x > 512.0f) {
                x = 512.0f;
            }
            if (y < 0.0f) {
                y = 0.0f;
            } else if (y > 448.0f) {
                y = 448.0f;
            }
            u = x * (width / 512.0f) + left;
            v = y * (height / 448.0f) + top;
            u = 4096.0f * (u / 512.0f);
            v = 4096.0f * (v / 448.0f);
            place->x = 512.0f * (16.0f * x) / 512.0f;
            place->y = 448.0f * (16.0f * y) / 448.0f;
            texCoords->x = u;
            texCoords->y = v;
            colors->r = r;
            colors->g = g;
            colors->b = b;
            colors->a = a;
            if (draw) {
                GXPosition1x16(first);
                GXColor1x16(first);
                GXTexCoord1x16(first);
            }
            place++;
            texCoords++;
            colors++;
            first++;
        }
        shard = shard->mNext;
    }
    if (draw) {
        GXEnd();
    }
    return place;
}

/* once around a shard: the corners, and which way each lies */
static s32 sEdgeCorners[kEdgePoints] = {0, 1, 3, 5, 4, 2, 0};       /* 7F4821D0 */
static ShardPoint sEdgeWays[kEdgePoints] = {                         /* 7F4821EC */
    {-0.5f, -0.8660254f}, {-1.0f, 0.0f}, {-0.5f, 0.8660254f}, {0.5f, 0.8660254f}, {1.0f, 0.0f}, {0.5f, -0.8660254f}, {-0.5f, -0.8660254f}
};

/* The lines around all shards, a little inside. A light turns around each as its time goes. */
static ScreenPoint* ShardsMakeEdges(ScreenPoint* places, ScreenPoint* texCoords, GXColor* colors, Shard* shard, s32 count,
                                    ShardPoint* points, u32 color, s32 unused, s32 draw, s32 first) {
    ScreenPoint* place = places;
    s32 i, k;
    s32 r, g, b;

    if (draw) {
        GXBegin(kGXTriangleStrip, 4, count * kEdgePoints);
    }
    r = color >> 24;
    g = color >> 16 & 0xFF;
    b = color >> 8 & 0xFF;
    for (i = 0; i < count; i++) {
        f32 cosine = fn_7F22F6C4(shard->mTime * 4 / 3 % 4096 + 0x400);
        f32 sine = fn_7F22F6C4(shard->mTime * 4 / 3 % 4096);
        f32 red = r;
        f32 green = g;
        f32 blue = b;
        f32 a;

        if (shard->mTime > 0xC00) {
            a = 0.0f;
        } else if (shard->mTime > 0xB00) {
            a = 0x80 - (shard->mTime - 0xB00) / 2;
        } else if (shard->mTime > 0xA00) {
            a = (shard->mTime - 0xA00) / 4 + 0x40;
        } else if (shard->mTime > 0x500) {
            a = 64.0f;
        } else if (shard->mTime > 0x400) {
            a = 0x80 - (shard->mTime - 0x400) / 4;
        } else {
            a = shard->mTime / 8;
        }
        if (a) {
            a *= 2.0f;
            a -= 1.0f;
        }
        for (k = 0; k < kEdgePoints; k++) {
            s32 u, v, sx, sy;
            ShardPoint* point = &points[shard->mCorners[sEdgeCorners[k]]];
            f32 x = point->x;
            f32 y = point->y;
            f32 light = 0.5f * (cosine * sEdgeWays[k].x + sine * sEdgeWays[k].y);
            s32 cr = red * light + red;
            s32 cg = green * light + green;
            s32 cb = blue * light + blue;

            if (cr < 0) {
                cr = 0;
            } else if (cr > 255) {
                cr = 255;
            }
            if (cg < 0) {
                cg = 0;
            } else if (cg > 255) {
                cg = 255;
            }
            if (cb < 0) {
                cb = 0;
            } else if (cb > 255) {
                cb = 255;
            }
            x = shard->mMiddle.x + 23.5f * (x - shard->mMiddle.x) / 24.0f;
            y = shard->mMiddle.y + 23.5f * (y - shard->mMiddle.y) / 24.0f;
            if (x < 0.0f) {
                x = 0.0f;
            } else if (x > 512.0f) {
                x = 512.0f;
            }
            if (y < 0.0f) {
                y = 0.0f;
            } else if (y > 448.0f) {
                y = 448.0f;
            }
            sx = 512.0f * (16.0f * x) / 512.0f;
            sy = 448.0f * (16.0f * y) / 448.0f;
            u = 4096.0f * (x / 512.0f);
            v = 4096.0f * (y / 448.0f);
            cr = (cr - 0x80) * 2 + 0x80;
            cg = (cg - 0x80) * 2 + 0x80;
            cb = (cb - 0x80) * 2 + 0x80;
            place->x = sx;
            place->y = sy;
            texCoords->x = u;
            texCoords->y = v;
            colors->r = (s32)(0.9f * cr);          /* a dark one goes below 0 and comes out bright */
            colors->g = (s32)(0.9f * cg);
            colors->b = (s32)(0.9f * cb);
            colors->a = a;
            if (draw) {
                GXPosition1x16(first);
                GXColor1x16(first);
                GXTexCoord1x16(first);
            }
            place++;
            texCoords++;
            colors++;
            first++;
        }
        shard++;
    }
    if (draw) {
        GXEnd();
    }
    return place;
}

/* Lets the time go; returns how many still have some. */
static s32 ShardsAge(Shard* shard, s32 count, s32 step) {
    s32 left = count;
    s32 i;

    for (i = 0; i < count; i++) {
        shard->mTime -= step;
        if (shard->mTime < 0) {
            shard->mTime = 0;
            left--;
        }
        shard++;
    }
    return left;
}

/* Three lists by their times, then the points of all: those of the lists one after the other, and the edges. */
static void ShardsWriteLeave(ScreenShards* self, void* unused, ScreenPoint* places, ScreenPoint* texCoords, GXColor* colors,
                             ScreenPoint* edgePlaces, ScreenPoint* edgeTexCoords, GXColor* edgeColors, Shard* shards, s32 count,
                             ShardPoint* points, u32 color) {
    Shard* shard = shards;
    Shard* early = NULL;
    Shard* middle = NULL;
    Shard* late = NULL;
    s32 earlyCount = 0;
    s32 middleCount = 0;
    s32 lateCount = 0;
    s32 i;

    for (i = 0; i < count; i++) {
        switch (shard->mTime / 512) {
        case 0:
        case 1:
        case 2:
        case 3:
            shard->mNext = late;
            late = shard;
            lateCount++;
            break;
        case 4:
            shard->mNext = middle;
            middle = shard;
            middleCount++;
            break;
        case 5:
            shard->mNext = early;
            early = shard;
            earlyCount++;
            break;
        }
        shard++;
    }
    ShardsMakeLeave(places, texCoords, colors, early, earlyCount, points, 0x80808040, 0, 0, 0);
    self->mCounts[0] = earlyCount;
    ShardsMakeLeave(places + earlyCount * kFillPoints, texCoords + earlyCount * kFillPoints, colors + earlyCount * kFillPoints, middle,
                    middleCount, points, 0x80808040, 1, 0, earlyCount);
    self->mCounts[1] = middleCount;
    ShardsMakeLeave(places + (earlyCount + middleCount) * kFillPoints, texCoords + (earlyCount + middleCount) * kFillPoints,
                    colors + (earlyCount + middleCount) * kFillPoints, late, lateCount, points, color, 2, 0, earlyCount + middleCount);
    self->mCounts[2] = lateCount;
    ShardsMakeEdges(edgePlaces, edgeTexCoords, edgeColors, shards, count, points, 0x80808040, 0, 0, 0);
}

static void ShardsWriteAppear(ScreenShards* self, void* unused, ScreenPoint* places, ScreenPoint* texCoords, GXColor* colors,
                              ScreenPoint* edgePlaces, ScreenPoint* edgeTexCoords, GXColor* edgeColors, Shard* shards, s32 count,
                              ShardPoint* points, u32 color) {
    Shard* shard = shards;
    Shard* early = NULL;
    Shard* middle = NULL;
    Shard* late = NULL;
    s32 earlyCount = 0;
    s32 middleCount = 0;
    s32 lateCount = 0;
    s32 i;

    for (i = 0; i < count; i++) {
        switch (shard->mTime / 512) {
        case 0:
        case 1:
        case 2:
        case 3:
            shard->mNext = late;
            late = shard;
            lateCount++;
            break;
        case 4:
            shard->mNext = middle;
            middle = shard;
            middleCount++;
            break;
        case 5:
        case 6:
        case 7:
        case 8:
            shard->mNext = early;
            early = shard;
            earlyCount++;
            break;
        }
        shard++;
    }
    ShardsMakeAppear(places, texCoords, colors, early, earlyCount, points, color, 0, 0, 0);
    self->mCounts[0] = earlyCount;
    ShardsMakeAppear(places + earlyCount * kFillPoints, texCoords + earlyCount * kFillPoints, colors + earlyCount * kFillPoints, middle,
                     middleCount, points, 0x80808040, 1, 0, earlyCount);
    self->mCounts[1] = middleCount;
    ShardsMakeAppear(places + (earlyCount + middleCount) * kFillPoints, texCoords + (earlyCount + middleCount) * kFillPoints,
                     colors + (earlyCount + middleCount) * kFillPoints, late, lateCount, points, 0x80808040, 2, 0,
                     earlyCount + middleCount);
    self->mCounts[2] = lateCount;
    ShardsMakeEdges(edgePlaces, edgeTexCoords, edgeColors, shards, count, points, 0x80808040, 0, 0, 0);
}

static void ScreenShardsUpdate(ScreenShards* self) {
    Message* message;
    s32 count = MessagesFor(self->mName, &message);

    message = &message[count - 1];
    for (; --count >= 0; message--) {
        switch (message->mWords[0]) {
        case 0:
            ActorEnd(self);
            break;
        }
    }
    if (!(self->mFlags & kShardsDone)) {
        if (!(self->mFlags & kShardsLast)) {
            if (ShardsAge(self->mShards, kShards, self->mStep) == 0) {
                self->mFlags |= kShardsLast;
            }
        } else {
            self->mFlags |= kShardsDone;
            if (self->mCallback != 0) {
                ScriptCall(self->mCallback, NULL);
            }
            if (!(self->mFlags & kShardsAppear)) {
                ActorEnd(self);
            }
        }
    }
    if (self->mFlags & kShardsAppear) {
        ShardsWriteLeave(self, self->x30_[gDrawBuffer], self->mPlaces[gDrawBuffer], self->mTexCoords[gDrawBuffer],
                         self->mColors[gDrawBuffer], self->mEdgePlaces[gDrawBuffer], self->mEdgeTexCoords[gDrawBuffer],
                         self->mEdgeColors[gDrawBuffer], self->mShards, kShards, self->mPoints, self->mColor);
    } else {
        ShardsWriteAppear(self, self->x30_[gDrawBuffer], self->mPlaces[gDrawBuffer], self->mTexCoords[gDrawBuffer],
                          self->mColors[gDrawBuffer], self->mEdgePlaces[gDrawBuffer], self->mEdgeTexCoords[gDrawBuffer],
                          self->mEdgeColors[gDrawBuffer], self->mShards, kShards, self->mPoints, self->mColor);
    }
}

static void ScreenShardsEnd(ScreenShards* self) {
    if (self->mDraw != NULL) {
        DrawCallHide(self->mDraw);
        DrawCallFree(self->mDraw);
    }
    if (self->x30_[0] != NULL) {
        MemoryFreeLater(self->x30_[0]);
    }
    if (self->mPlaces[0] != NULL) {
        MemoryFreeLater(self->mPlaces[0]);
    }
    if (self->mTexCoords[0] != NULL) {
        MemoryFreeLater(self->mTexCoords[0]);
    }
    if (self->mColors[0] != NULL) {
        MemoryFreeLater(self->mColors[0]);
    }
    if (self->mEdgePlaces[0] != NULL) {
        MemoryFreeLater(self->mEdgePlaces[0]);
    }
    if (self->mEdgeTexCoords[0] != NULL) {
        MemoryFreeLater(self->mEdgeTexCoords[0]);
    }
    if (self->mEdgeColors[0] != NULL) {
        MemoryFreeLater(self->mEdgeColors[0]);
    }
    sShards = NULL;
    fn_8004B850(4, 0);
    self->mPicture = NULL;
}

/* A DrawCallFunc. */
static void ScreenShardsDraw(void* data) {
    ScreenShards* self = data;
    s32 number;
    s32 i, k;

    if (self == NULL) {
        return;
    }
    number = 0;
    fn_8004D870();
    GXSetBlendMode(1, 4, 5, 3);
    GXSetTexCopySrc(0, 0, kWidth, kHeight);
    GXSetTexCopyDst(kWidth, kHeight, 4, 0);
    GXPixModeSync();
    GXLoadTexObj(&self->mTexture, 0);
    GXSetChanCtrl(4, 0, 1, 1, 0, 0, 2);
    GXSetTevAlphaIn(0, 7, 6, 5, 7);
    GXSetTevColorIn(0, 15, 8, 10, 15);
    GXClearVtxDesc();
    GXSetVtxDesc(9, 3);
    GXSetVtxDesc(11, 3);
    GXSetVtxDesc(13, 3);
    DCStoreRange(self->mPlaces[gDrawBuffer], kShards * kFillPoints * sizeof(ScreenPoint));
    DCStoreRange(self->mTexCoords[gDrawBuffer], kShards * kFillPoints * sizeof(ScreenPoint));
    DCStoreRange(self->mColors[gDrawBuffer], kShards * kFillPoints * sizeof(GXColor));
    GXSetArray(9, self->mPlaces[gDrawBuffer], sizeof(ScreenPoint));
    GXSetArray(13, self->mTexCoords[gDrawBuffer], sizeof(ScreenPoint));
    GXSetArray(11, self->mColors[gDrawBuffer], sizeof(GXColor));
    if (self->mFlags & kShardsAppear) {
        GXSetTevColorIn(0, 15, 8, 12, 15);
        GXSetBlendMode(1, 4, 1, 0);
    } else {
        GXSetTevColorIn(0, 15, 8, 10, 15);
        GXSetBlendMode(1, 4, 5, 0);
    }
    for (i = 0; i < self->mCounts[0]; i++) {
        GXBegin(kGXTriangleStrip, 4, kFillPoints);
        for (k = 0; k < kFillPoints; k++) {
            GXPosition1x16(number);
            GXColor1x16(number);
            GXTexCoord1x16(number);
            number++;
        }
        GXEnd();
    }
    if (self->mFlags & kShardsAppear) {
        GXSetBlendMode(1, 4, 1, 0);
        GXSetTevColorIn(0, 15, 8, 12, 15);
    } else {
        GXSetBlendMode(1, 4, 1, 0);
        GXSetTevColorIn(0, 15, 8, 12, 15);
    }
    for (i = 0; i < self->mCounts[1]; i++) {
        GXBegin(kGXTriangleStrip, 4, kFillPoints);
        for (k = 0; k < kFillPoints; k++) {
            GXPosition1x16(number);
            GXColor1x16(number);
            GXTexCoord1x16(number);
            number++;
        }
        GXEnd();
    }
    if (self->mFlags & kShardsAppear) {
        GXSetBlendMode(1, 4, 5, 0);
        GXSetTevColorIn(0, 15, 8, 10, 15);
    } else {
        GXSetBlendMode(1, 4, 1, 0);
        GXSetTevColorIn(0, 15, 8, 12, 15);
    }
    for (i = 0; i < self->mCounts[2]; i++) {
        GXBegin(kGXTriangleStrip, 4, kFillPoints);
        for (k = 0; k < kFillPoints; k++) {
            GXPosition1x16(number);
            GXColor1x16(number);
            GXTexCoord1x16(number);
            number++;
        }
        GXEnd();
    }
    DCStoreRange(self->mEdgePlaces[gDrawBuffer], kShards * kEdgePoints * sizeof(ScreenPoint));
    DCStoreRange(self->mEdgeTexCoords[gDrawBuffer], kShards * kEdgePoints * sizeof(ScreenPoint));
    DCStoreRange(self->mEdgeColors[gDrawBuffer], kShards * kEdgePoints * sizeof(GXColor));
    GXSetArray(9, self->mEdgePlaces[gDrawBuffer], sizeof(ScreenPoint));
    GXSetArray(13, self->mEdgeTexCoords[gDrawBuffer], sizeof(ScreenPoint));
    GXSetArray(11, self->mEdgeColors[gDrawBuffer], sizeof(GXColor));
    GXSetLineWidth(7, 0);
    GXSetBlendMode(1, 4, 5, 0);
    GXSetTevColorIn(0, 15, 12, 10, 15);
    number = 0;
    for (i = 0; i < kShards; i++) {
        GXBegin(kGXLineStrip, 4, kEdgePoints);
        for (k = 0; k < kEdgePoints; k++) {
            GXPosition1x16(number);
            GXColor1x16(number);
            GXTexCoord1x16(number);
            number++;
        }
        GXEnd();
    }
    GXCopyTex(self->mPicture, 0);
    GXInitTexObjLOD(&self->mTexture, 1, 1, 0.0f, 0.0f, 0.0f, 0, 0, 0);
    fn_8004D990();
}

/* the first contents of both sides */
static void ShardsFirstPoints(ScreenPoint* places, ScreenPoint* texCoords, GXColor* colors, Shard* shards, ShardPoint* points) {
    ShardsMakeLeave(places, texCoords, colors, shards, kShards, points, 0x80808000, 0, 0, 0);
    ShardsMakeLeave(places + kShards * kFillPoints, texCoords + kShards * kFillPoints, colors + kShards * kFillPoints, shards, kShards,
                    points, 0x80808000, 0, 0, 0);
}

static void ShardsFirstEdges(ScreenPoint* places, ScreenPoint* texCoords, GXColor* colors, Shard* shards, ShardPoint* points) {
    ShardsMakeEdges(places, texCoords, colors, shards, kShards, points, 0x80808000, 0, 0, 0);
    ShardsMakeEdges(places + kShards * kEdgePoints, texCoords + kShards * kEdgePoints, colors + kShards * kEdgePoints, shards, kShards,
                    points, 0x80808000, 0, 0, 0);
}

/* The corners of all hexagons: columns of points, every other one shifted. */
static void ShardsMakeGrid(ShardPoint* point) {
    f32 xs[2][16];
    f32 ys[24];
    s32 i, k;

    xs[0][0] = 0.0f;
    xs[1][0] = -12.0f;
    for (i = 1; i < 16; i++) {
        xs[0][i] = xs[0][i - 1] + (i & 1 ? 24.0f : 48.0f);
        xs[1][i] = xs[1][i - 1] + (i & 1 ? 48.0f : 24.0f);
    }
    ys[0] = -41.569217f;
    for (i = 1; i < 24; i++) {
        ys[i] = ys[i - 1] + 20.784608f;
    }
    for (i = 0; i < 24; i++) {
        ys[i] *= 1.12f;
    }
    for (i = 0; i < kPointRows; i++) {
        for (k = 0; k < kPointColumns; k++) {
            point->x = xs[k & 1][i];
            point->y = ys[k + 1];
            point++;
        }
    }
}

static void ShardsInit(Shard* shard, s32 rows, s32 columns, ShardPoint* points, s32 flags) {
    s32 count, isOdd, row, i, k;

    if (flags & kShardsAppear) {
        SoundPlayAt(0xFD, &gChannels[kChannelMain].mCamera.mRow[3], 1);
    } else {
        SoundPlayAt(0xFC, &gChannels[kChannelMain].mCamera.mRow[3], 1);
    }
    for (row = 0; row < rows; row++) {
        isOdd = row & 1;
        count = columns - isOdd;
        for (i = 0; i < count; i++) {
            f32 x, y;

            if (Random() & 0x1000) {
                Random();
            }
            shard->mTime = (Random() & 0x3FF) + 0xC00;
            shard->mGray = ((Random() & 0x7F) + 0x80) * 4 / 10u;
            shard->mCorners[0] = i * 2 + isOdd + row * kPointColumns;
            shard->mCorners[1] = row * kPointColumns + i * 2 + isOdd + 1;
            shard->mCorners[2] = row * kPointColumns + i * 2 + isOdd + kPointColumns;
            shard->mCorners[3] = row * kPointColumns + i * 2 + isOdd + 2;
            shard->mCorners[4] = row * kPointColumns + i * 2 + isOdd + kPointColumns + 1;
            shard->mCorners[5] = row * kPointColumns + i * 2 + isOdd + kPointColumns + 2;
            if (row != 0 || i != 0) {
                shard[-1].mNext = shard;
            }
            shard->mNext = NULL;
            x = y = 0.0f;
            for (k = 0; k < kFillPoints; k++) {
                x += points[shard->mCorners[k]].x;
                y += points[shard->mCorners[k]].y;
            }
            shard->mMiddle.x = x / 6.0f;
            shard->mMiddle.y = y / 6.0f;
            shard++;
        }
    }
}

/* t: frames, m: kShardsAppear, p: mCallback, c: a color */
static s32 ScreenShardsReadOptions(ScreenShards* self) {
    s32 time = ScriptNumber('t', 100);
    s32 appears = ScriptNumber('m', 0);
    u32 color;
    s32 callback = ScriptNumber('p', 0);

    if (ScriptFind('c') != NULL) {
        color = ScriptNextNumber() << 24;
        color |= (ScriptNextNumber() & 0xFF) << 16;
        color |= (ScriptNextNumber() & 0xFF) << 8;
    } else {
        color = 0x80808000;
    }
    self->mStep = 3520.0f / time;
    if (appears) {
        self->mFlags = kShardsAppear;
    } else {
        self->mFlags = 0;
    }
    self->mColor = color;
    return self->mCallback = callback;
}

static s32 ScreenShardsInit(ScreenShards* self) {
    void* places;
    void* texCoords;
    void* colors;
    DrawCall* draw;

    ScreenShardsReadOptions(self);
    self->mPicture = fn_8004C45C(4);
    fn_8004B7D8(4, 0);
    fn_8004B850(4, 1);
    GXInitTexObj(&self->mTexture, self->mPicture, kWidth, kHeight, 4, 0, 0, 0);
    GXSetTexCopySrc(0, 0, kWidth, kHeight);
    GXSetTexCopyDst(kWidth, kHeight, 4, 0);
    GXCopyTex(self->mPicture, 0);
    places = GV_AllocMemory(2 * kShards * kFillPoints * sizeof(ScreenPoint));
    texCoords = GV_AllocMemory(2 * kShards * kFillPoints * sizeof(ScreenPoint));
    colors = GV_AllocMemory(2 * kShards * kFillPoints * sizeof(GXColor));
    self->mPlaces[0] = places;
    self->mPlaces[1] = (ScreenPoint*)places + kShards * kFillPoints;
    self->mTexCoords[0] = texCoords;
    self->mTexCoords[1] = (ScreenPoint*)texCoords + kShards * kFillPoints;
    self->mColors[0] = colors;
    self->mColors[1] = (GXColor*)colors + kShards * kFillPoints;
    places = GV_AllocMemory(2 * kShards * kEdgePoints * sizeof(ScreenPoint));
    texCoords = GV_AllocMemory(2 * kShards * kEdgePoints * sizeof(ScreenPoint));
    colors = GV_AllocMemory(2 * kShards * kEdgePoints * sizeof(GXColor));
    self->mEdgePlaces[0] = places;
    self->mEdgePlaces[1] = (ScreenPoint*)places + kShards * kEdgePoints;
    self->mEdgeTexCoords[0] = texCoords;
    self->mEdgeTexCoords[1] = (ScreenPoint*)texCoords + kShards * kEdgePoints;
    self->mEdgeColors[0] = colors;
    self->mEdgeColors[1] = (GXColor*)colors + kShards * kEdgePoints;
    self->mDraw = draw = DrawCallNew(0xE1, 4, 0x91);
    if (draw == NULL) {
        return -1;
    }
    DrawCallShow(draw);
    DrawCallSet(draw, ScreenShardsDraw, self);
    ShardsMakeGrid(self->mPoints);
    ShardsInit(self->mShards, kRows, kColumns, self->mPoints, self->mFlags);
    ShardsFirstPoints(self->mPlaces[0], self->mTexCoords[0], self->mColors[0], self->mShards, self->mPoints);
    ShardsFirstEdges(self->mEdgePlaces[0], self->mEdgeTexCoords[0], self->mEdgeColors[0], self->mShards, self->mPoints);
    return 0;
}

void* NewScreenShards(s32 name) {
    ScreenShards* self;

    if (sShards != NULL) {
        sShards->mName = name;
        ScreenShardsReadOptions(sShards);
        ShardsInit(sShards->mShards, kRows, kColumns, sShards->mPoints, sShards->mFlags);
        return sShards;
    }
    self = ActorNew(10, 0x2000, sizeof(ScreenShards), 0);
    if (self != NULL) {
        ActorSetFuncs(self, (ActorFunc)ScreenShardsUpdate, (ActorFunc)ScreenShardsEnd);
        self->mActor.mFlags |= 0x80;
        self->mActor.mSibling = NULL;
        self->mActor.mOwner = NULL;
        self->mActor.mChild = NULL;
        self->mActor.mMessage = ActorDefaultMessage;
        self->mName = name;
        if (ScreenShardsInit(self) < 0) {
            ActorEnd(self);
            return NULL;
        }
        sShards = self;
    }
    return self;
}
