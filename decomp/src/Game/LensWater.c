#include "Engine/Actor.h"
#include "Engine/Channel.h"
#include "Engine/DisplayLists.h"
#include "Engine/DrawCall.h"
#include "Engine/Matrix.h"
#include "Engine/Memory.h"
#include "Engine/NameHash.h"
#include "Engine/Object.h"
#include "Engine/ObjectDraw.h"
#include "Engine/Resource.h"
#include "Engine/Scratchpad.h"
#include "Engine/gcn_dgd.h"
#include "Game/HudFlags.h"
#include "Game/MeshMorph.h"
#include "Game/Situation.h"
#include "Runtime/String.h"
#include "Sdk/GXVert.h"
#include "Sdk/MTX.h"
#include "Sdk/OS.h"

/* Water that runs down the camera's glass, as after a dive (a guess): eight flat meshes whose shapes lie between those of a file, drawn with
   the picture behind them, taken from a little beside. Works as Game/WaterDrops.c does. It ends when all are gone or the camera is under
   water. */

enum { kWidth = 512, kHeight = 448, kStreaks = 8, kPoints = 85, kEdge = 8, kShapes = 4 };

/* One of a file's shapes for a mesh. */
typedef struct WaterShape {
    s32 x0_[4];
    MorphList mPositions;           /* 0x10 */
    MorphList mShifts;              /* 0x20  how far away the picture is taken from */
    s32 x30_[2];
} WaterShape;
CHECK_SIZEOF(WaterShape, 0x38);

typedef struct ScreenPoint {
    s16 x, y;
} ScreenPoint;

typedef struct WaterStreak {
    f32 mWidth;                     /* 0x0 */
    f32 mX;                         /* 0x4  pixels from the middle */
    f32 mWay;                       /* 0x8  how far it has run: 0.064 pixels each */
    s16 mPart1, mPart2;             /* 0xC  between the shapes: -4096 to 4096 */
} WaterStreak;
CHECK_SIZEOF(WaterStreak, 0x10);

typedef struct LensWater {
    Actor mActor;                   /* 0x000 */
    u8 x30_[8];
    ScreenPoint* mPlaces[2];        /* 0x038  sixteenths of a pixel; one side is drawn, the other one written */
    ScreenPoint* mTexCoords[2];     /* 0x040  4096 is the whole picture */
    u32* mColors[2];                /* 0x048 */
    WaterStreak mStreaks[kStreaks]; /* 0x050 */
    WaterShape* mShapes;            /* 0x0D0 */
    DrawCall* mDraw;                /* 0x0D4 */
    u8 xd8_[4];
    s32 xdc_;                       /* 0x0DC  120 */
    DisplayLists mLists;            /* 0x0E0 */
    s32 mPointCount;                /* 0x0FC */
    s32 mMeshCount;                 /* 0x100 */
    u8 mPointCounts[8];             /* 0x104  of each mesh, as far as they fit a byte */
    Model* mModel;                  /* 0x10C */
} LensWater;
CHECK_SIZEOF(LensWater, 0x110);

/* gScratchpad: the vertices of all shapes, */
typedef struct WaterWork {
    Vec4 mPlaces[kShapes][kPoints]; /* 0x0000 */
    Vec4 mShifts[2][kPoints];       /* 0x1540 */
} WaterWork;
CHECK_SIZEOF(WaterWork, 0x1FE0);

/* and behind them */
typedef struct WaterWorkEnd {
    s32 x0_[77];
    s32 mX;                         /* 0x134 */
} WaterWorkEnd;

/* What the two functions below work with. */
static Vec4 sMixed;                 /* 8057F7F8 */
static Vec4 sParts;                 /* 8057F808 */
static Vec4 sSize;                  /* 8057F818 */
static Vec4 sBend;                  /* 8057F828 */
static Vec4 sPart;                  /* 8057F838 */
static Vec4 sSum;                   /* 8057F848 */

static Vec4 sBendSize = {0.2f, 0.05f, 1.0f, 0.0f};      /* 7F482228 */

static void WaterSetBend(Vec4* bend) {
    sBend = *bend;
}

static void WaterSetParts(Vec4* parts, Vec4* size) {
    sParts = *parts;
    sSize = *size;
}

/* The place between three that parts says, times sBend. The third part is that of WaterSetParts, not of parts: a mistake. */
static void WaterMixShift(Vec4* to, Vec4* parts, Vec4* a, Vec4* b, Vec4* c);
static void WaterMixPlace(Vec4* to, Vec4* a, Vec4* b, Vec4* c, Vec4* d);

/* Moves all streaks and makes their points; returns how many are left. */
static s32 WaterMove(ScreenPoint* placesTo, ScreenPoint* texCoordsTo, u32* colorsTo, WaterStreak* streaks, WaterShape* shape, s32 count) {
    GXColor color = {255, 255, 255, 255};
    Vec4* place1 = (Vec4*)gScratchpad;
    Vec4* place2 = place1 + kPoints;
    Vec4* place3 = place2 + kPoints;
    Vec4* place4 = place3 + kPoints;
    Vec4* shift1 = place4 + kPoints;
    Vec4* shift2 = shift1 + kPoints;
    WaterWorkEnd* work = (WaterWorkEnd*)(shift2 + kPoints);
    s32 i, k;
    s32 left = count;
    WaterStreak* streak = streaks;
    ScreenPoint* places = placesTo;
    ScreenPoint* texCoords = texCoordsTo;
    u32* colors = colorsTo;

    if (gChannels[kChannelMain].mCamera.mRow[3].y < lbl_80556DEC) {
        return 0;
    }
    memcpy(place1, shape->mPositions.mVertices, sizeof(WaterWork));
    memcpy(shift1, shape->mShifts.mVertices, sizeof(Vec4) * 2 * kPoints);
    WaterSetBend(&sBendSize);
    for (i = 0; i < count; i++) {
        f32 rest2, part2, part1;
        Vec4 parts, size;

        part2 = __abs(streak->mPart2) / 4096.0f;
        rest2 = 1.0f - part2;
        part1 = __abs(streak->mPart1) / 4096.0f;
        parts = (Vec4){part1 * part2, part1 * rest2, (1.0f - part1) * part2, (1.0f - part1) * rest2};
        size = (Vec4){streak->mWidth, 0.064f, 1.0f, 0.0f};
        if (!(gPause & 2) && !HudFlagsGet(0x700)) {
            streak->mWay += 96.0f;
            if (streak->mWay > 4934.464f) {
                left--;
            }
        }
        work->mX = streak->mX;
        WaterSetParts(&parts, &size);
        for (k = 0; k < shape->mPositions.mIndexCount; k++) {
            s32 n;
            f32 way, x, y, u, v;
            Vec4 place, shift, bend;

            color.a = 255;
            n = shape->mPositions.mIndex[k].mNumber;
            WaterMixPlace(&place, &place1[n], &place2[n], &place3[n], &place4[n]);
            way = place.y - 0.064f * streak->mWay;
            if (way > 0.0f) {
                if (way > 16.384f) {
                    color.a = 0;
                    way = 16.384f;
                }
                bend.x = way = way / 16.384f * part2;
                bend.y = way = way / 16.384f * rest2;
                bend.z = 1.0f - way / 16.384f;
            } else {
                if (way < -65.536f) {
                    color.a = 0;
                    way = -65.536f;
                }
                bend.x = way = way / -65.536f * part2;
                bend.y = way = way / -65.536f * rest2;
                bend.z = 1.0f - way / -65.536f;
            }
            {
                Vec4 third = {0.0f, 0.0f, -1.0f, 0.0f};

                WaterMixShift(&shift, &bend, &shift1[n], &shift2[n], &third);
            }
            x = work->mX + (s32)place.x + kWidth / 2;
            y = (s32)place.y + kHeight / 2;
            u = x - (s32)shift.x;
            v = y - (s32)shift.y;
            if (u > kWidth - kEdge) {
                u = kWidth - kEdge;
            }
            if (u < kEdge) {
                u = kEdge;
            }
            if (v > kHeight - kEdge) {
                v = kHeight - kEdge;
            }
            if (v < kEdge) {
                v = kEdge;
            }
            places[n].x = 512.0f * (16.0f * x) / 512.0f;
            places[n].y = 448.0f * (16.0f * y) / 448.0f;
            colors[n] = *(u32*)&color;
            texCoords[n].x = 4096.0f * (u / 512.0f);
            texCoords[n].y = 4096.0f * (v / 448.0f);
        }
        streak++;
        places += kPoints;
        colors += kPoints;
        texCoords += kPoints;
    }
    return left;
}

static void WaterMixShift(Vec4* to, Vec4* parts, Vec4* a, Vec4* b, Vec4* c) {
    PSVECScale(a, &sSum, parts->x);
    PSVECScale(b, &sPart, parts->y);
    PSVEC4Add(&sPart, &sSum, &sSum);
    PSVECScale(c, &sPart, sParts.z);
    PSVEC4Add(&sPart, &sSum, &sMixed);
    fn_7F115684(to, &sMixed, &sBend);
}

/* The place between four that sParts says, times sSize. */
static void WaterMixPlace(Vec4* to, Vec4* a, Vec4* b, Vec4* c, Vec4* d) {
    PSVECScale(a, &sSum, sParts.x);
    PSVECScale(b, &sPart, sParts.y);
    PSVEC4Add(&sPart, &sSum, &sSum);
    PSVECScale(c, &sPart, sParts.z);
    PSVEC4Add(&sPart, &sSum, &sSum);
    PSVECScale(d, &sPart, sParts.w);
    PSVEC4Add(&sPart, &sSum, &sMixed);
    fn_7F115684(to, &sMixed, &sSize);
}

static void LensWaterUpdate(LensWater* self) {
    if (WaterMove(self->mPlaces[gDrawBuffer], self->mTexCoords[gDrawBuffer], self->mColors[gDrawBuffer], self->mStreaks, self->mShapes,
                  kStreaks) == 0) {
        self->mDraw->mFlags |= kDrawCallNotIn;
        ActorEnd(self);
    }
}

static void LensWaterEnd(LensWater* self) {
    if (self->mDraw != NULL) {
        DrawCallHide(self->mDraw);
        DrawCallFree(self->mDraw);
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
    if (self->mLists.mSides[0] != NULL) {
        fn_7F2EA3DC(&self->mLists);
    }
}

/* In pairs: the second one of each has the first one's place across, and comes a little later. */
static void WaterInitStreaks(WaterStreak* streak, s32 count) {
    s32 i;

    for (i = 0; i < count / 2; i++) {
        streak[0].mWidth = 0.064f * Random01() + 0.032f;
        streak[0].mX = 200.0f * RandomBothWays();
        streak[0].mWay = -4000.0f * Random01() + -6000.0f;
        streak[0].mPart1 = 0x1000;
        streak[0].mPart2 = Random() & 0xFFF;
        streak[1].mWidth = streak[0].mWidth;
        streak[1].mX = streak[0].mX;
        streak[1].mWay = streak[0].mWay - 1200.0f - 800.0f * Random01();
        streak[1].mPart1 = 0x400;
        streak[1].mPart2 = streak[0].mPart2;
        streak += 2;
    }
}

static void WaterNoteMeshes(LensWater* self, Model* model) {
    ModelPart* part = model->mLevel->mParts;
    ModelMesh* mesh = part->mMeshes;
    s32 i;

    self->mMeshCount = part->mMeshCount;
    for (i = 0; i < part->mMeshCount; i++) {
        self->mPointCounts[i] = mesh->mPointCount;
        mesh++;
    }
}

/* The display list of all streaks, and first contents for their points. */
static void WaterMakeList(LensWater* self, ScreenPoint* placesTo, ScreenPoint* texCoordsTo, u32* colors, WaterShape* shapes, Model* model,
                          s32 count, s32 pointCount) {
    GXColor color = {255, 255, 255, 255};
    ScreenPoint* places = placesTo;
    ScreenPoint* texCoords = texCoordsTo;
    s32 k, mesh, strip, i, points, at;

    for (i = 0; i < count; i++) {
        at = 0;
        for (mesh = 0; mesh < model->mLevel->mParts[1].mMeshCount; mesh++) {
            for (strip = 0; strip < model->mLevel->mParts[1].mMeshes[mesh].mStripCount; strip++) {
                points = model->mLevel->mParts[1].mMeshes[mesh].mStrips[strip].mPointCount;
                GXBegin(kGXTriangleStrip, 4, points);
                for (k = 0; k < points; k++) {
                    s32 m = shapes[1].mShifts.mIndex[at].mNumber;
                    s32 n = shapes[1].mPositions.mIndex[at].mNumber;
                    Vec4* shift = &shapes[1].mShifts.mVertices[m];
                    Vec4* place = &shapes[1].mPositions.mVertices[n];
                    s32 x = (2560.0f + place->x) / 16.0f;
                    s32 y = ((s32)place->y + 0x8C0) / 16;
                    s32 u = x + (s32)(256.0f * (shift->x / 256.0f)) / 20;
                    s32 v = y + (s32)(256.0f * (shift->y / 256.0f)) / 20;
                    u16 number;

                    if (u > kWidth * 16 - kEdge) {
                        u = kWidth * 16 - kEdge;
                    }
                    if (v > kHeight * 16 - kEdge) {
                        v = kHeight * 16 - kEdge;
                    }
                    if (u < kEdge) {
                        u = 0;
                    }
                    if (v < kEdge) {
                        v = 0;
                    }
                    places[(u16)n].x = x * (kWidth * 16) / kWidth;
                    places[(u16)n].y = y * (kHeight * 16) / kHeight;
                    colors[(u16)n] = *(u32*)&color;
                    texCoords[(u16)n].x = 4096.0f * (u / 512.0f);
                    texCoords[(u16)n].y = 4096.0f * (v / 448.0f);
                    number = shapes[1].mPositions.mIndex[at].mNumber + i * kPoints;
                    GXPosition1x16(number);
                    GXColor1x16(number);
                    GXTexCoord1x16(number);
                    at++;
                }
                GXEnd();
            }
        }
        places += kPoints;
        texCoords += kPoints;
    }
}

/* A DrawCallFunc. */
static void LensWaterDraw(void* data) {
    LensWater* self = data;
    u8* picture;
    ScreenPoint* places;
    ScreenPoint* texCoords;
    u32* colors;
    GXTexObj texture;

    if (self == NULL) {
        return;
    }
    places = self->mPlaces[gDrawBuffer];
    texCoords = self->mTexCoords[gDrawBuffer];
    colors = self->mColors[gDrawBuffer];
    GXSetBlendMode(1, 4, 5, 0);
    GXSetZMode(1, 3, 0);
    GXSetTexCopySrc(0, 0, kWidth, kHeight);
    picture = fn_8004C3D0();
    if (picture != NULL) {
        fn_8004B588(4, 1);
        GXSetTexCopyDst(kWidth, kHeight, kGXRgba8, 0);
        GXInitTexObj(&texture, picture, kWidth, kHeight, kGXRgba8, 0, 0, 0);
    } else {
        picture = fn_8004C6F0();
        fn_8004B784(4, 0);
        GXSetTexCopyDst(kWidth, kHeight, 4, 0);
        GXInitTexObj(&texture, picture, kWidth, kHeight, 4, 0, 0, 0);
    }
    GXCopyTex(picture, 0);
    GXInitTexObjLOD(&texture, 0, 0, 0.0f, 0.0f, 0.0f, 0, 0, 0);
    GXPixModeSync();
    GXLoadTexObj(&texture, 0);
    GXSetArray(9, places, sizeof(ScreenPoint));
    GXSetArray(11, colors, sizeof(u32));
    GXSetArray(13, texCoords, sizeof(ScreenPoint));
    DCFlushRange(places, fn_7F22DE1C(self->mModel, 0) * (kStreaks * sizeof(ScreenPoint)));
    DCFlushRange(colors, fn_7F22DE1C(self->mModel, 0) * (kStreaks * sizeof(u32)));
    DCFlushRange(texCoords, fn_7F22DE1C(self->mModel, 0) * (kStreaks * sizeof(ScreenPoint)));
    fn_8004D870();
    fn_7F2EA6CC(&self->mLists);
    fn_8004D990();
}

static void WaterSetFormat(void);

static s32 LensWaterInit(LensWater* self) {
    s32 side;
    s32 size;
    void* memory;
    Model* model;
    DisplayLists* before;
    DrawCall* draw;
    WaterShape* shapes;
    s32 count;
    s32 i;


    if ((self->mModel = model = ResourceGet(ResourceId(NameHash("scr_waterline01"), 'k'))) == NULL) {
        return -1;
    }
    shapes = self->mShapes = ResourceGet(ResourceId(NameHash("scr_waterline01"), 'c'));
    if (shapes == NULL) {
        return -1;
    }
    count = fn_7F22DE1C(model, 0);
    self->mPointCount = count;
    side = count * (kStreaks * sizeof(ScreenPoint));
    memory = GV_AllocMemory(count * (2 * kStreaks * sizeof(ScreenPoint)));
    if (memory == NULL) {
        return -1;
    }
    self->mPlaces[0] = memory;
    self->mPlaces[1] = (ScreenPoint*)((u8*)memory + side);
    size = side * 2;
    memory = GV_AllocMemory(size);
    if (memory == NULL) {
        return -1;
    }
    self->mTexCoords[0] = memory;
    self->mTexCoords[1] = (ScreenPoint*)((u8*)memory + side);
    memory = GV_AllocMemory(size);
    if (memory == NULL) {
        return -1;
    }
    self->mColors[0] = memory;
    self->mColors[1] = (u32*)((u8*)memory + side);
    self->mDraw = draw = DrawCallNew(kDrawCallWorld, 4, 128);
    if (draw == NULL) {
        return -1;
    }
    DrawCallShow(draw);
    fn_7F2EA328(&self->mLists, 424);
    DrawCallSet(draw, LensWaterDraw, self);
    WaterNoteMeshes(self, model);
    WaterInitStreaks(self->mStreaks, kStreaks);
    fn_7F2EA428(&self->mLists);
    before = fn_7F2EA4A0(&self->mLists);
    WaterSetFormat();
    for (i = 0; i < 2; i++) {
        WaterMakeList((LensWater*)self->mStreaks, self->mPlaces[i], self->mTexCoords[i], self->mColors[i], shapes, model, kStreaks, count);
    }
    fn_7F2EA688(&self->mLists, before);
    self->xdc_ = 120;
    return 0;
}

static void WaterSetFormat(void) {
    GXClearVtxDesc();
    GXSetVtxDesc(9, 3);
    GXSetVtxDesc(11, 3);
    GXSetVtxDesc(13, 3);
    fn_7F2EA9DC();
}

void* NewLensWater(void) {
    LensWater* self = ActorNew(10, 0x2000, sizeof(LensWater), 0);

    if (self != NULL) {
        ActorSetFuncs(self, (ActorFunc)LensWaterUpdate, (ActorFunc)LensWaterEnd);
        self->mActor.mFlags |= 0x80;
        self->mActor.mSibling = NULL;
        self->mActor.mOwner = NULL;
        self->mActor.mChild = NULL;
        self->mActor.mMessage = ActorDefaultMessage;
        if (LensWaterInit(self) < 0) {
            ActorEnd(self);
            return NULL;
        }
    }
    return self;
}
