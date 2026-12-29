#include "Engine/Prim.h"
#include "Engine/Actor.h"
#include "Engine/Channel.h"
#include "Engine/Matrix.h"
#include "Engine/Memory.h"
#include "Engine/Scratchpad.h"
#include "Engine/Script.h"
#include "Engine/View.h"
#include "Engine/gcn_dgd.h"
#include "Runtime/String.h"
#include "Sdk/GX.h"
#include "Sdk/GXVert.h"
#include "Sdk/MTX.h"
#include "Sdk/OS.h"

/* Making prims, sorting their pieces by distance, and drawing them. Prims of the usual shapes are drawn by lists of indices made once
   (PrimDrawInit); points and vertices are read by the graphics chip where they are. */

/* The library's three rows of a matrix whose rows and columns are swapped. */
#define MTX(matrix) ((f32 (*)[4])&(matrix))

typedef struct IndexList {
    void* mData;                    /* 0x0  a display list, or NULL */
    u32 mSize;                      /* 0x4 */
} IndexList;

enum { kListed = 129 };             /* index lists exist for fewer points than this */
enum { kMaxMatrices = 10 };
enum { kIndexBytes = 0x2320, kTriangleLists = 127, kTriangleListBytes = 0x20 };

enum { kGXPosition = 9, kGXColor = 11, kGXTexCoord = 13 };
enum { kGXFlushVertices = 1 };      /* GXSetMisc */

enum { kFormatNone = 0, kFormatDirect = 1, kFormatIndexed = 2 };        /* PrimDraw.mFormat */

/* What the drawing functions keep. The second half is what the graphics chip was last told. */
typedef struct PrimDraw {
    u8 mWhite[0x100];               /* 0x0000  8 x 8 white pixels */
    GXTexObj mWhiteTexture;         /* 0x0100 */
    IndexList mDots[kListed];            /* 0x0120  by the count of points */
    IndexList mLines[kListed];           /* 0x0528 */
    IndexList mLineStrips[kListed];      /* 0x0930 */
    IndexList mTriangles[kListed];       /* 0x0D38 */
    IndexList mStrips[kListed];          /* 0x1140 */
    IndexList mQuads[kListed];           /* 0x1548  points of a strip in pairs, as quads */
    IndexList mSprites[kListed];         /* 0x1950  by the count of sprites */
    u8* mIndexData;                 /* 0x1D58 */
    s32 mIndexUsed;                 /* 0x1D5C */
    u8* mTriangleData;              /* 0x1D60  the triangles of a strip, each a list */
    s32 mFormat;                    /* 0x1D64 */
    s32 mZFunction;                 /* 0x1D68 */
    u8 mZWrite;                     /* 0x1D6C */
    s32 mMatrix;                    /* 0x1D70 */
    s32 x1d74_;                     /* 0x1D74 */
    TPLFile* mTpl;                  /* 0x1D78 */
    s32 mTplIndex;                  /* 0x1D7C  -2: the white one */
    s32 mAlpha;                     /* 0x1D80 */
    s32 mLineWidth;                 /* 0x1D84 */
    s32 mDotSize;                   /* 0x1D88 */
    s32 mIsNew;                     /* 0x1D8C  the first since PrimDrawReset */
    s32 mTevStages;                 /* 0x1D90 */
    s32 mAlphaTest;                 /* 0x1D94 */
    s32 mBlend;                     /* 0x1D98  what DrawSetBlend said: 1 needs a second stage, 2 keeps the fog's color */
    Matrix mMatrices[kMaxMatrices]; /* 0x1D9C  each really an Mtx */
    s32 mMatricesLoaded;            /* 0x201C */
    s32 mMatrixCount;               /* 0x2020 */
    u32 mFogColor;                  /* 0x2024 */
    u32 mFogColorNow;               /* 0x2028 */
    s32 mCount;                     /* 0x202C  what the arrays were set for */
    Vec4* mPoints;                  /* 0x2030 */
    void* mVertices;                /* 0x2034 */
    u8 x2038_[8];
} PrimDraw;
CHECK_OFFSETOF(PrimDraw, mIndexData, 0x1D58);
CHECK_SIZEOF(PrimDraw, 0x2040);

/* The scratchpad while prims are sorted. */
typedef struct PrimSorting {
    Matrix mNearProjection;         /* 0x000 */
    Matrix mWorldToNear;            /* 0x040 */
    Matrix mWorldToScreen;          /* 0x080 */
    Matrix mWorld;                  /* 0x0C0  the prim's */
    Matrix mScreen;                 /* 0x100 */
    u8 x140_[0x80];
    f32 mHalfWidth, mHalfHeight;    /* 0x1C0 */
    u8 x1c8_[0x18];
    PrimPiece* mByThird[64];        /* 0x1E0  sorted by the last six bits first */
    PrimPiece* mBySecond[64];       /* 0x2E0 */
    PrimPiece* mByFirst[64];        /* 0x3E0 */
    f32 mGXProjection[7];           /* 0x4E0 */
    f32 mGXViewport[6];             /* 0x4FC */
    Mtx mGXView;                    /* 0x514 */
} PrimSorting;
CHECK_OFFSETOF(PrimSorting, mGXView, 0x514);

s32 gPrimMemoryLimit;               /* 8059F2C0  for sprites' corners, -1: none */
s32 gPrimMemoryUsed;
PrimPiece* gPrimsByDepth[64];
static PrimDraw sDraw;
static Matrix sWorld;               /* what PrimSetWorld was given */

extern Matrix kIdentityMatrix;      /* 7F49327C */
extern Vec kZeroVec;                /* 7F493230 */

s32 sMatrixIds[kMaxMatrices] = {0, 3, 6, 9, 12, 15, 18, 21, 24, 27};
s32 sIndexedFormat[] = {kGXPosition, 2, kGXColor, 2, kGXTexCoord, 2, 0xFF, 0};
s32 sDirectFormat[] = {kGXPosition, 1, kGXColor, 1, kGXTexCoord, 1, 0xFF, 0};


/* Puts a piece on the first of the three sorting tables. */
static void PrimPieceSort(PrimPiece* piece, s32 priority) {
    PrimSorting* pad = (PrimSorting*)gScratchpad;
    u32 depth = piece->mDepth + 0x7FFFFF - priority;
    PrimPiece** slot;

    piece->mDepth = depth >> 6;
    slot = &pad->mByFirst[(depth >> 6) & 63];
    piece->mNext = *slot;
    *slot = piece;
}

/* A radix sort: each pass keeps the order of the one before. */
typedef struct TwoPieces { f64 a, b; } TwoPieces;
static void PrimsSortAll(void) {
    PrimSorting* pad = (PrimSorting*)gScratchpad;
    s32 i;
    PrimPiece* piece;
    PrimPiece* next;
    PrimPiece** slot;

    for (i = 63; i >= 0; i--) {
        next = pad->mByFirst[i];
        while (next != NULL) {
            piece = next;
            next = next->mNext;
            slot = &pad->mBySecond[((u32)piece->mDepth >> 6) & 63];
            piece->mNext = *slot;
            *slot = piece;
        }
    }
    for (i = 0; i < 64; i++) {
        next = pad->mBySecond[i];
        while (next != NULL) {
            piece = next;
            next = next->mNext;
            slot = &pad->mByThird[((u32)piece->mDepth >> 12) & 63];
            piece->mNext = *slot;
            *slot = piece;
        }
    }
    {
        TwoPieces* to = (TwoPieces*)gPrimsByDepth;
        TwoPieces* from = (TwoPieces*)pad->mByThird;

        for (i = 0; i < 16; i++) {
            *to++ = *from++;
        }
    }
}

void PrimDrawReset(void) {
    sDraw.mFormat = kFormatNone;
    sDraw.mMatrix = -1;
    sDraw.mAlpha = -1;
    sDraw.mZFunction = -1;
    sDraw.mZWrite = 0xFF;
    sDraw.mLineWidth = -1;
    sDraw.mDotSize = -1;
    sDraw.mIsNew = 1;
    sDraw.mTpl = NULL;
    sDraw.mTplIndex = -1;
    sDraw.mTevStages = -1;
    sDraw.mFogColorNow = -1;
    sDraw.mAlphaTest = -1;
    sDraw.x1d74_ = 2;
    sDraw.mMatricesLoaded = 0;
    sDraw.mCount = -1;
    sDraw.mPoints = NULL;
    sDraw.mVertices = NULL;
}

/* A point whose vertex has the same number. */
#define INDEX(n)           \
    GXPosition1x8(n);      \
    GXColor1x8(n);         \
    GXTexCoord1x8(n)

/* The index list that draws so many points as this kind of thing. */
static void PrimMakeList(s32 kind, IndexList* lists, s32 count) {
    s32 i;
    s32 number;

    lists += count;
    lists->mData = sDraw.mIndexData + sDraw.mIndexUsed;
    GXBeginDisplayList(lists->mData, kIndexBytes - sDraw.mIndexUsed);
    GXResetWriteGatherPipe();
    switch (kind) {
    case kGXQuads:
        GXBegin(kind, 6, count);
        for (i = 0; i < count; i += 4) {
            INDEX(i);
            INDEX(i + 1);
            INDEX(i + 3);
            INDEX(i + 2);
        }
        GXEnd();
        break;
    case kGXTriangles:
        GXBegin(kGXTriangles, 6, count);
        for (i = 0, number = 0; i < count; i += 3, number++) {
            if (!(number & 1)) {
                INDEX(i);
                INDEX(i + 1);
                INDEX(i + 2);
            } else {
                INDEX(i + 2);
                INDEX(i + 1);
                INDEX(i);
            }
        }
        GXEnd();
        break;
    case kGXTriangleStrip:
    case kGXLines:
    case kGXLineStrip:
    default:
        GXBegin(kind, 6, count);
        for (i = 0; i < count; i++) {
            INDEX(i);
        }
        GXEnd();
        break;
    }
    lists->mSize = GXEndDisplayList();
    sDraw.mIndexUsed += lists->mSize;
}

/* The list for so many sprites: four corners each, that share a color. */
static void PrimMakeSpriteList(s32 count) {
    IndexList* list = sDraw.mSprites;
    s32 corner, i;

    list += count;
    list->mData = sDraw.mIndexData + sDraw.mIndexUsed;
    GXBeginDisplayList(list->mData, kIndexBytes - sDraw.mIndexUsed);
    GXResetWriteGatherPipe();
    GXBegin(kGXQuads, 6, count * 4);
    for (i = 0, corner = 0; i < count; corner += 4, i++) {
        GXPosition1x8(corner);
        GXColor1x8(i);
        GXTexCoord1x8(corner);
        GXPosition1x8(corner + 1);
        GXColor1x8(i);
        GXTexCoord1x8(corner + 1);
        GXPosition1x8(corner + 2);
        GXColor1x8(i);
        GXTexCoord1x8(corner + 2);
        GXPosition1x8(corner + 3);
        GXColor1x8(i);
        GXTexCoord1x8(corner + 3);
    }
    GXEnd();
    list->mSize = GXEndDisplayList();
    sDraw.mIndexUsed += list->mSize;
}

/* Makes the lists for the counts of points that the game uses. */
void PrimDrawInit(void) {
    s32 offset = 0;
    s32 i;

    gPrimMemoryUsed = 0;
    MemClear(&sDraw, sizeof(sDraw));
    PSMTX44Copy(&kIdentityMatrix, &sDraw.mMatrices[0]);
    memset(sDraw.mWhite, -1, sizeof(sDraw.mWhite));
    DCFlushRange(sDraw.mWhite, sizeof(sDraw.mWhite));
    GXInitTexObj(&sDraw.mWhiteTexture, sDraw.mWhite, 8, 8, kGXRgba8, 0, 0, 0);
    GXInitTexObjLOD(&sDraw.mWhiteTexture, 0, 0, 0.0f, 0.0f, 0.0f, 0, 0, 0);
    sDraw.mIndexData = fn_8004DD4C(kIndexBytes + 0x20, 1, "GCN_prim2.c", 1246);
    sDraw.mIndexData[kIndexBytes + 1] = 0xFF;
    sDraw.mIndexData[kIndexBytes + 2] = 0;
    DCFlushRange(sDraw.mIndexData, kIndexBytes + 0x20);
    PrimMakeList(kGXPoints, sDraw.mDots, 2);
    PrimMakeList(kGXPoints, sDraw.mDots, 3);
    PrimMakeList(kGXPoints, sDraw.mDots, 5);
    PrimMakeList(kGXPoints, sDraw.mDots, 24);
    PrimMakeList(kGXPoints, sDraw.mDots, 30);
    PrimMakeList(kGXPoints, sDraw.mDots, 64);
    PrimMakeList(kGXLines, sDraw.mLines, 2);
    PrimMakeList(kGXLines, sDraw.mLines, 8);
    PrimMakeList(kGXLines, sDraw.mLines, 24);
    PrimMakeList(kGXLines, sDraw.mLines, 64);
    PrimMakeList(kGXLineStrip, sDraw.mLineStrips, 3);
    PrimMakeList(kGXLineStrip, sDraw.mLineStrips, 4);
    PrimMakeList(kGXLineStrip, sDraw.mLineStrips, 5);
    PrimMakeList(kGXLineStrip, sDraw.mLineStrips, 6);
    PrimMakeList(kGXLineStrip, sDraw.mLineStrips, 16);
    PrimMakeList(kGXLineStrip, sDraw.mLineStrips, 32);
    PrimMakeList(kGXLineStrip, sDraw.mLineStrips, 64);
    PrimMakeList(kGXTriangles, sDraw.mTriangles, 3);
    PrimMakeList(kGXTriangleStrip, sDraw.mStrips, 6);
    PrimMakeList(kGXTriangleStrip, sDraw.mStrips, 10);
    PrimMakeList(kGXTriangleStrip, sDraw.mStrips, 18);
    PrimMakeList(kGXTriangleStrip, sDraw.mStrips, 32);
    PrimMakeList(kGXTriangleStrip, sDraw.mStrips, 34);
    PrimMakeList(kGXTriangleStrip, sDraw.mStrips, 52);
    PrimMakeList(kGXTriangleStrip, sDraw.mStrips, 64);
    PrimMakeList(kGXQuads, sDraw.mQuads, 4);
    PrimMakeList(kGXQuads, sDraw.mQuads, 8);
    PrimMakeList(kGXQuads, sDraw.mQuads, 12);
    PrimMakeList(kGXQuads, sDraw.mQuads, 16);
    PrimMakeList(kGXQuads, sDraw.mQuads, 20);
    PrimMakeList(kGXQuads, sDraw.mQuads, 32);
    PrimMakeList(kGXQuads, sDraw.mQuads, 48);
    PrimMakeList(kGXQuads, sDraw.mQuads, 64);
    PrimMakeList(kGXQuads, sDraw.mQuads, 80);
    PrimMakeList(kGXQuads, sDraw.mQuads, 128);
    PrimMakeSpriteList(1);
    PrimMakeSpriteList(2);
    PrimMakeSpriteList(3);
    PrimMakeSpriteList(4);
    PrimMakeSpriteList(5);
    PrimMakeSpriteList(6);
    PrimMakeSpriteList(8);
    PrimMakeSpriteList(10);
    PrimMakeSpriteList(12);
    PrimMakeSpriteList(13);
    PrimMakeSpriteList(15);
    PrimMakeSpriteList(16);
    PrimMakeSpriteList(17);
    PrimMakeSpriteList(20);
    PrimMakeSpriteList(24);
    PrimMakeSpriteList(32);
    PrimMakeSpriteList(45);
    PrimMakeSpriteList(48);
    PrimMakeSpriteList(60);
    PrimMakeSpriteList(64);
    sDraw.mTriangleData = fn_8004DD4C(0x1000, 1, "GCN_prim2.c", 1326);
    for (i = 0; i < kTriangleLists; i++) {
        GXBeginDisplayList(sDraw.mTriangleData + offset, kTriangleListBytes);
        GXResetWriteGatherPipe();
        if (!(i & 1)) {
            GXBegin(kGXTriangles, 6, 3);
            INDEX(i);
            INDEX(i + 1);
            INDEX(i + 2);
            GXEnd();
        } else {
            GXBegin(kGXTriangles, 6, 3);
            INDEX(i + 2);
            INDEX(i + 1);
            INDEX(i);
            GXEnd();
        }
        GXEndDisplayList();
        offset += kTriangleListBytes;
    }
}

void PrimFogKeep(void) {
    s32 r, g, b;

    FogGetColor(&r, &g, &b);
    sDraw.mFogColor = r << 24 | g << 16 | b << 8;
}

void PrimFogRestore(void) {
    if (sDraw.mFogColor != sDraw.mFogColorNow) {
        FogSetColor(sDraw.mFogColor >> 24, (sDraw.mFogColor >> 16) & 0xFF, (sDraw.mFogColor >> 8) & 0xFF);
        sDraw.mFogColorNow = sDraw.mFogColor;
    }
}

static void PrimPieceDrawKind(PrimPiece* piece, s32 direct);
static void PrimMakeCorners(PrimPiece* piece);
static void PrimMakeTurnedCorners(PrimPiece* piece);

/* Tells the graphics chip what is new since the last piece, then draws. */
s32 PrimPieceDraw(PrimPiece* piece, s32 r4, s32 r5, s32 direct) {
    Prim* prim;
    GXTexObj texture;
    GXTlutObj palette;

    if (piece->mCount == 0) {
        return 0;
    }
    prim = piece->mPrim;
    if (sDraw.mIsNew) {
        GXSetTevDirect(0);
        GXSetTevDirect(1);
        GXSetTevOrder(0, 0, 0, 4);
        GXSetTevOrder(1, 0, 0, 4);
        GXSetTexCoordGen(0, 1, 4, kGXIdentity);
        GXSetTevOrder(0, 0, 0, 4);
        GXSetChanCtrl(4, 0, 1, 1, 0, 0, 2);
        GXSetTevAlphaOp(0, 0, 0, 1, 1, 0);
        GXSetTevColorOp(0, 0, 0, 0, 1, 0);
        GXSetTevAlphaIn(0, 7, 4, 5, 7);
        GXSetTevColorIn(0, 15, 8, 10, 15);
        GXSetTevAlphaIn(1, 7, 7, 7, 0);
        GXSetTevAlphaOp(1, 0, 0, 1, 1, 0);
        GXSetTevColorIn(1, 15, 0, 11, 15);
        GXSetTevColorOp(1, 0, 0, 1, 1, 0);
        sDraw.mIsNew = 0;
    }
    if (!sDraw.mMatricesLoaded) {
        PrimMatricesLoad();
    }
    if ((prim->mFlags & kPrimTextured) && prim->mTpl != NULL) {
        if (sDraw.mTplIndex != (s32)prim->mTplIndex || sDraw.mTpl != prim->mTpl) {
            DrawGetTexture(prim->mTpl, prim->mTplIndex, &texture, &palette, 0);
            GXLoadTexObj(&texture, 0);
            sDraw.mTpl = prim->mTpl;
            sDraw.mTplIndex = prim->mTplIndex;
        }
    } else if (sDraw.mTplIndex != -2) {
        GXLoadTexObj(&sDraw.mWhiteTexture, 0);
        sDraw.mTplIndex = -2;
    }
    if (!(prim->mFlags & (kPrimFrontOnly | kPrimBackOnly))) {
        DrawSetCull(0, 0);
    } else if (prim->mFlags & kPrimFrontOnly) {
        DrawSetCull(2, 0);
    } else {
        DrawSetCull(1, 0);
    }
    if (prim->mFlags & (kPrimBlended | kPrimBlended2)) {
        u32 alpha = prim->mAlpha & 0xFF;

        if (sDraw.mAlpha != alpha) {
            s32 blend = DrawSetBlend(alpha);

            sDraw.mAlpha = alpha;
            sDraw.mBlend = blend;
        }
    } else if (sDraw.mAlpha != 0) {
        s32 blend = DrawSetBlend(0);

        sDraw.mAlpha = 0;
        sDraw.mBlend = blend;
    }
    {
        s32 function = 3;
        u8 write;

        if (prim->mFlags & kPrimOnTop) {
            function = 7;
        }
        write = (prim->mFlags & kPrimWritesDepth) != 0;
        if (sDraw.mZFunction != function || sDraw.mZWrite != write) {
            GXSetZMode(1, function, write);
            sDraw.mZFunction = function;
            sDraw.mZWrite = write;
        }
    }
    {
        s32 test = (prim->mFlags & kPrimAlphaTest) != 0;

        if (sDraw.mAlphaTest != test) {
            sDraw.mAlphaTest = test;
            if (test) {
                GXSetZCompLoc(0);
                GXSetAlphaCompare(6, 9, 0, 3, 0xFF);
            } else {
                GXSetZCompLoc(1);
                GXSetAlphaCompare(7, 0, 0, 7, 0);
            }
        }
    }
    {
        s32 stages = (sDraw.mBlend == 1) + 1;

        if (sDraw.mTevStages != stages) {
            GXSetNumTevStages(stages);
            sDraw.mTevStages = stages;
        }
    }
    if (prim->mFlags & kPrimFog) {
        if (sDraw.mBlend != 2) {
            if (sDraw.mFogColorNow != 0) {
                FogSetColor(0, 0, 0);
                sDraw.mFogColorNow = 0;
            }
        } else {
            PrimFogRestore();
        }
        fn_7F1DED48(1);
    } else {
        fn_7F1DED48(0);
    }
    {
        s32 matrix = sMatrixIds[prim->mMatrixIndex];

        if (sDraw.mMatrix != matrix) {
            GXSetCurrentMtx(matrix);
            sDraw.mMatrix = matrix;
        }
    }
    if (prim->mFlags & kPrimSingle) {
        if (sDraw.mFormat != kFormatDirect) {
            sDraw.mFormat = kFormatDirect;
            GXClearVtxDesc();
            GXSetVtxDescv(sDirectFormat);
        }
    } else if (piece->mKind == kPrimSprites || piece->mKind == kPrimSpritesTurned) {
        if (piece->mCorners != NULL && direct != 1) {
            if (sDraw.mFormat != kFormatIndexed) {
                sDraw.mFormat = kFormatIndexed;
                GXClearVtxDesc();
                GXSetVtxDescv(sIndexedFormat);
            }
            if (piece->mKind == kPrimSprites) {
                PrimMakeCorners(piece);
            } else {
                PrimMakeTurnedCorners(piece);
            }
            DCFlushRange(piece->mCorners, piece->mCount * (4 * sizeof(Vec4)));
            DCFlushRange(piece->mVertices, piece->mCount * sizeof(PrimSprite));
            DCFlushRange(piece->mCornerTexCoords, piece->mCount * 16);
            sDraw.mCount = -1;
            sDraw.mPoints = NULL;
            sDraw.mVertices = NULL;
            GXSetArray(kGXPosition, piece->mCorners, sizeof(Vec4));
            GXSetArray(kGXColor, piece->mVertices, sizeof(PrimSprite));
            GXSetArray(kGXTexCoord, piece->mCornerTexCoords, 4);
        } else if (sDraw.mFormat != kFormatDirect) {
            sDraw.mFormat = kFormatDirect;
            GXClearVtxDesc();
            GXSetVtxDescv(sDirectFormat);
        }
    } else {
        if (sDraw.mFormat != kFormatIndexed) {
            sDraw.mFormat = kFormatIndexed;
            GXClearVtxDesc();
            GXSetVtxDescv(sIndexedFormat);
        }
        if (sDraw.mCount != piece->mCount) {
            sDraw.mCount = piece->mCount;
            DCFlushRange(piece->mPoints, piece->mCount * sizeof(Vec4));
            DCFlushRange(piece->mVertices, piece->mCount * sizeof(PrimVertex));
            if (sDraw.mPoints != piece->mPoints) {
                sDraw.mPoints = piece->mPoints;
                GXSetArray(kGXPosition, piece->mPoints, sizeof(Vec4));
            }
            if (sDraw.mVertices != piece->mVertices) {
                sDraw.mVertices = piece->mVertices;
                GXSetArray(kGXTexCoord, &((PrimVertex*)piece->mVertices)->u, sizeof(PrimVertex));
                GXSetArray(kGXColor, piece->mVertices, sizeof(PrimVertex));
            }
        } else {
            if (sDraw.mPoints != piece->mPoints) {
                sDraw.mPoints = piece->mPoints;
                DCFlushRange(piece->mPoints, piece->mCount * sizeof(Vec4));
                GXSetArray(kGXPosition, piece->mPoints, sizeof(Vec4));
            }
            if (sDraw.mVertices != piece->mVertices) {
                sDraw.mVertices = piece->mVertices;
                DCFlushRange(piece->mVertices, piece->mCount * sizeof(PrimVertex));
                GXSetArray(kGXTexCoord, &((PrimVertex*)piece->mVertices)->u, sizeof(PrimVertex));
                GXSetArray(kGXColor, piece->mVertices, sizeof(PrimVertex));
            }
        }
    }
    PrimPieceDrawKind(piece, direct);
    return 0;
}

static void PrimDrawTurnedSprites(PrimPiece* piece);
static void PrimDrawSprites(PrimPiece* piece);
static void PrimDrawSpriteList(s32 count);
static void PrimDrawStrip(PrimPiece* piece);
static void PrimDrawLines(PrimPiece* piece);
static void PrimDrawDots(PrimPiece* piece);

static void PrimPieceDrawKind(PrimPiece* piece, s32 direct) {
    Prim* prim = piece->mPrim;

    switch (piece->mKind) {
    case kPrimDots:
        PrimDrawDots(piece);
        break;
    case kPrimLines:
        PrimDrawLines(piece);
        break;
    case kPrimStrip:
    case kPrimStrip3:
        PrimDrawStrip(piece);
        break;
    case kPrimSprites:
    case kPrimSpritesTurned:
        GXSetMisc(kGXFlushVertices, 8);
        if (piece->mCorners != NULL && !(prim->mFlags & kPrimSingle) && direct != 1) {
            PrimDrawSpriteList(piece->mCount);
        } else if (piece->mKind == kPrimSprites) {
            PrimDrawSprites(piece);
        } else {
            PrimDrawTurnedSprites(piece);
        }
        GXSetMisc(kGXFlushVertices, 0);
        break;
    }
}

static void PrimDrawTurnedSprites(PrimPiece* piece) {
    s32 width, height;
    s32 i;
    s32 count = piece->mCount;
    f32 (*view)[4] = piece->mPrim->mView;
    Vec4* point = piece->mPoints;
    PrimSprite* sprite = piece->mVertices;
    Vec at;

    GXBegin(kGXQuads, 6, count * 4);
    for (i = 0; i < count; i++) {
        f32 x, y, x1, y1;

        PSMTXMultVec(view, (Vec*)point, &at);
        width = sprite->mWidth;
        height = sprite->mHeight;
        x = at.x;
        y = at.y;
        x1 = x + height;
        y1 = y;
        y1 -= width;
        GXPosition3f32(x1, y - height, at.z);
        GXColor1u32(sprite->mColor);
        GXTexCoord2u16(sprite->u0, sprite->v1);
        GXPosition3f32(x1, y1, at.z);
        GXColor1u32(sprite->mColor);
        GXTexCoord2u16(sprite->u1, sprite->v1);
        GXPosition3f32(x + width, y + height, at.z);
        GXColor1u32(sprite->mColor);
        GXTexCoord2u16(sprite->u1, sprite->v0);
        GXPosition3f32(x - height, y + width, at.z);
        GXColor1u32(sprite->mColor);
        GXTexCoord2u16(sprite->u0, sprite->v0);
        point++;
        sprite++;
    }
    GXEnd();
}

static void PrimDrawSprites(PrimPiece* piece) {
    s32 count = piece->mCount;
    f32 (*view)[4] = piece->mPrim->mView;
    Vec4* point = piece->mPoints;
    PrimSprite* sprite = piece->mVertices;
    s32 i;
    Vec at;

    GXBegin(kGXQuads, 6, count * 4);
    for (i = 0; i < count; i++) {
        s32 width, height;
        f32 x0, x1, y0, y1;
        PSMTXMultVec(view, (Vec*)point, &at);
        width = sprite->mWidth;
        height = sprite->mHeight;
        x0 = at.x - width;
        x1 = at.x + width;
        y0 = at.y - height;
        y1 = at.y + height;
        GXPosition3f32(x0, y0, at.z);
        GXColor1u32(sprite->mColor);
        GXTexCoord2u16(sprite->u0, sprite->v1);
        GXPosition3f32(x1, y0, at.z);
        GXColor1u32(sprite->mColor);
        GXTexCoord2u16(sprite->u1, sprite->v1);
        GXPosition3f32(x1, y1, at.z);
        GXColor1u32(sprite->mColor);
        GXTexCoord2u16(sprite->u1, sprite->v0);
        GXPosition3f32(x0, y1, at.z);
        GXColor1u32(sprite->mColor);
        GXTexCoord2u16(sprite->u0, sprite->v0);
        point++;
        sprite++;
    }
    GXEnd();
}

#define CALL_LIST(lists, count)                                         \
    if (count < kListed && lists[count].mData != NULL) {            \
        GXCallDisplayList(lists[count].mData, lists[count].mSize);      \
    }

/* the same for a count that isn't known to have a list: then nothing is drawn */
static void PrimDrawSpriteList(s32 count) {
    CALL_LIST(sDraw.mSprites, count)
}

#define VERTEX(n)                                                       \
    GXPosition3f32(point[n].x, point[n].y, point[n].z);                 \
    GXColor1u32(vertex[n].mColor);                                   \
    GXTexCoord2u16(vertex[n].u, vertex[n].v)

static void PrimDrawStrip(PrimPiece* piece) {
    s32 count;
    PrimVertex* vertex;
    s32 flags;
    s32 i;
    Vec4* point;
    s32 kind;
    s32 offset;

    kind = kGXTriangles;
    count = piece->mCount;
    vertex = piece->mVertices;
    flags = piece->mPrim->mFlags;
    if (count > 3 && !(vertex[3].mFlags & 0x8000)) {
        if (count > 4 && !(vertex[4].mFlags & 0x8000)) {
            kind = kGXTriangleStrip;
        } else {
            kind = kGXQuads;
        }
    }
    if (!(flags & kPrimSingle)) {
        if (count <= 3) {
            GXSetMisc(kGXFlushVertices, 8);
        }
        if (flags & kPrimBroken) {
            offset = 0;
            vertex += 2;
            for (i = 2; i < count; i++, offset += kTriangleListBytes) {
                if (!(vertex->mFlags & 0x8000) && offset < kTriangleLists * kTriangleListBytes) {
                    GXCallDisplayList(sDraw.mTriangleData + offset, kTriangleListBytes);
                }
                vertex++;
            }
        } else {
            switch (kind) {
            case kGXTriangles:
                CALL_LIST(sDraw.mTriangles, count)
                break;
            case kGXTriangleStrip:
                CALL_LIST(sDraw.mStrips, count)
                break;
            case kGXQuads:
                CALL_LIST(sDraw.mQuads, count)
                break;
            }
        }
        if (count <= 3) {
            GXSetMisc(kGXFlushVertices, 0);
        }
    } else {
        point = piece->mPoints;

        GXSetMisc(kGXFlushVertices, 8);
        for (i = 2; i < count; i++) {
            if (!(vertex[2].mFlags & 0x8000)) {
                GXBegin(kGXTriangles, 6, 3);
                if (!(i & 1)) {
                    VERTEX(0);
                    VERTEX(1);
                    VERTEX(2);
                    vertex++;
                    point++;
                } else {
                    VERTEX(2);
                    VERTEX(1);
                    VERTEX(0);
                    vertex++;
                    point++;
                }
                GXEnd();
            } else {
                vertex++;
                point++;
            }
        }
        GXSetMisc(kGXFlushVertices, 0);
    }
}

static void PrimDrawLines(PrimPiece* piece) {
    s32 broken, flags, kind, count;
    PrimVertex* vertex;
    s32 i;

    kind = kGXLineStrip;
    count = piece->mCount;
    vertex = piece->mVertices;

    flags = piece->mPrim->mFlags;
    broken = flags & kPrimBroken;
    if (!broken && (count < 3 || (vertex[2].mFlags & 0x8000))) {
        kind = kGXLines;
    }
    if (flags & kPrimSize) {
        if (sDraw.mLineWidth != 36) {
            GXSetLineWidth(36, 5);
            sDraw.mLineWidth = 36;
        }
    } else {
        if (sDraw.mLineWidth != 10) {
            GXSetLineWidth(10, 5);
            sDraw.mLineWidth = 36;          /* so it is set again every time */
        }
    }
    if (count <= 3) {
        GXSetMisc(kGXFlushVertices, 8);
    }
    if (flags & kPrimSingle) {
        Vec4* point = piece->mPoints;

        if (broken) {
            for (i = 1; i < count; i++) {
                if (!(vertex[i].mFlags & 0x8000)) {
                    GXSetMisc(kGXFlushVertices, 8);
                    GXBegin(kGXLines, 6, 2);
                    VERTEX(i - 1);
                    VERTEX(i);
                    GXEnd();
                    GXSetMisc(kGXFlushVertices, 0);
                }
            }
        } else {
            if (kind == kGXLineStrip) {
                GXBegin(kGXLineStrip, 6, count);
            } else {
                GXBegin(kGXLines, 6, count);
            }
            for (i = 0; i < count; i++) {
                VERTEX(0);
                point++;
                vertex++;
            }
            GXEnd();
        }
    } else if (broken) {
        GXSetMisc(kGXFlushVertices, 8);
        for (i = 1; i < count; i++) {
            if (!(vertex[i].mFlags & 0x8000)) {
                GXBegin(kGXLines, 6, 2);
                INDEX(i - 1);
                INDEX(i);
                GXEnd();
            }
        }
        GXSetMisc(kGXFlushVertices, 0);
    } else if (kind == kGXLineStrip) {
        CALL_LIST(sDraw.mLineStrips, count)
    } else {
        GXSetMisc(kGXFlushVertices, 8);
        CALL_LIST(sDraw.mLines, count)
        GXSetMisc(kGXFlushVertices, 0);
    }
    if (count <= 3) {
        GXSetMisc(kGXFlushVertices, 0);
    }
}

static void PrimDrawDots(PrimPiece* piece) {
    s32 count = piece->mCount;
    s32 i;
    Prim* prim = piece->mPrim;

    if (prim->mFlags & kPrimSize) {
        if (sDraw.mDotSize != piece->mDotSize) {
            GXSetPointSize(piece->mDotSize, 5);
            sDraw.mDotSize = piece->mDotSize;
        }
    } else {
        if (sDraw.mDotSize != 16) {
            GXSetPointSize(16, 5);
            sDraw.mDotSize = 16;
        }
    }
    if (count <= 2) {
        GXSetMisc(kGXFlushVertices, 8);
    }
    if (prim->mFlags & kPrimSingle) {
        Vec4* point = piece->mPoints;
        PrimVertex* vertex = piece->mVertices;

        GXBegin(kGXPoints, 6, count);
        for (i = 0; i < count; i++) {
            VERTEX(0);
            point++;
            vertex++;
        }
        GXEnd();
    } else {
        CALL_LIST(sDraw.mDots, count)
    }
    if (count <= 2) {
        GXSetMisc(kGXFlushVertices, 0);
    }
}

void PrimMatricesReset(void) {
    sDraw.mMatricesLoaded = 0;
    sDraw.mMatrixCount = 1;         /* the first is no turn at all */
}

void PrimMatricesLoad(void) {
    s32 i;

    for (i = 0; i < sDraw.mMatrixCount; i++) {
        GXLoadPosMtxImm(MTX(sDraw.mMatrices[i]), sMatrixIds[i]);
    }
    sDraw.mMatricesLoaded = 1;
}

s32 PrimPieceMatrix(PrimPiece* piece) {
    Prim* prim = piece->mPrim;
    s32 i;

    if (prim->mMatrixIndex != -1) {
        return prim->mMatrixIndex;
    }
    if (prim->mFlags & kPrimPlain) {
        prim->mMatrixIndex = 0;
        return 0;
    }
    if (piece->mCount == 0) {
        prim->mMatrixIndex = 0;
        return sDraw.mMatrixCount;
    }
    if (piece->mKind == kPrimSprites || piece->mKind == kPrimSpritesTurned || (prim->mFlags & kPrimInView)) {
        prim->mMatrixIndex = 0;
        return sDraw.mMatrixCount;
    }
    for (i = 0; i < sDraw.mMatrixCount; i++) {
        u32* have = (u32*)&sDraw.mMatrices[i];
        u32* end = (u32*)&sDraw.mMatrices[i + 1];
        u32* want = (u32*)prim->mView;
        s32 same = 1;

        for (; have < end; have++, want++) {
            if (*want != *have) {
                same = 0;
                break;
            }
        }
        if (same) {
            prim->mMatrixIndex = i;
            return sDraw.mMatrixCount;
        }
    }
    if ((u32)sDraw.mMatrixCount >= kMaxMatrices) {
        return -1;
    }
    prim->mMatrixIndex = sDraw.mMatrixCount;
    PSMTX44Copy((Matrix*)prim->mView, &sDraw.mMatrices[prim->mMatrixIndex]);
    return ++sDraw.mMatrixCount;
}

/* How far away it is: the middle of its points. */
static void PrimPieceFindDepth(PrimPiece* piece, s32 flags, Channel* channel) {
    PrimSorting* pad = (PrimSorting*)gScratchpad;
    f32 share = 1.0f / piece->mCount;
    Vec middle = kZeroVec;
    Vec4* point = piece->mPoints;
    s32 i;

    for (i = 0; i < piece->mCount; i++) {
        PSVECAdd(&middle, point, &middle);
        point++;
    }
    PSVECScale(&middle, &middle, share);
    PSMTXMultVec(MTX(sWorld), &middle, &middle);
    if (flags & kPrimInView) {
        piece->mDepth = middle.z;
    } else {
        f32 x, y, z;

        GXProject(middle.x, middle.y, middle.z, pad->mGXView, pad->mGXProjection, pad->mGXViewport, &x, &y, &z);
        piece->mDepth = 1000000.0f * z;
    }
}

/* 2: the box is outside of the picture, its corners are all beyond the same edge. */
static s32 PrimBoxMissed(const Matrix* screen, const Vec4* box) {
    Vec4 corner, at;
    s32 all = -1;
    s32 out, i;
    f32 w;

    for (i = 8; i > 0; i--) {
        corner.x = i & 1 ? box[0].x : box[1].x;
        corner.y = i & 2 ? box[0].y : box[1].y;
        corner.z = i & 4 ? box[0].z : box[1].z;
        corner.w = 1.0f;
        MatrixApply(screen, &corner, &at);
        out = 0;
        w = AbsF(at.w);
        if (at.x > w) {
            out |= 2;
        }
        if (at.x < -w) {
            out |= 1;
        }
        if (at.y > w) {
            out |= 8;
        }
        if (at.y < -w) {
            out |= 4;
        }
        if (at.z < at.w) {
            out |= 0x10;
        }
        all &= out;
    }
    return all & 0x3F ? 2 : 0;
}

#define MIN(a, b) ((a) < (b) ? (a) : (b))
#define MAX(a, b) ((a) > (b) ? (a) : (b))

void PrimMakeBox(Prim* prim) {
    Vec4* point = prim->mPoints[prim->mBuffer];
    PrimPiece* piece = prim->mPieces[prim->mBuffer];
    s32 i;

    prim->mMin.x = point->x;
    prim->mMin.y = point->y;
    prim->mMin.z = point->z;
    prim->mMax.x = point->x;
    prim->mMax.y = point->y;
    prim->mMax.z = point->z;
    for (i = 0; i < prim->mPointCount * prim->mPieceCount; i++) {
        prim->mMin.x = MIN(prim->mMin.x, point->x);
        prim->mMin.y = MIN(prim->mMin.y, point->y);
        prim->mMin.z = MIN(prim->mMin.z, point->z);
        prim->mMax.x = MAX(prim->mMax.x, point->x);
        prim->mMax.y = MAX(prim->mMax.y, point->y);
        prim->mMax.z = MAX(prim->mMax.z, point->z);
        point++;
    }
    if (prim->mKind == kPrimSprites || prim->mKind == kPrimSpritesTurned) {
        PrimSprite* sprite = piece->mVertices;
        s16 size = MAX(sprite->mWidth, sprite->mHeight);

        prim->mMin.x -= size;
        prim->mMin.y -= size;
        prim->mMin.z -= size;
        prim->mMax.x += size;
        prim->mMax.y += size;
        prim->mMax.z += size;
    }
}

static void PrimSetWorld(const Matrix* world);

void PrimsSort(Channel* channel, s32 buffer) {
    Prim** at;
    Prim* prim;
    s32 count, groups;
    DrawList* list;
    s32 hidden;
    PrimSorting* pad = (PrimSorting*)gScratchpad;
    PrimPiece* piece;
    s32 pieces;
    Matrix projection, worldToScreen, turned;

    list = channel->mLists;
    if (list == NULL) {
        return;
    }
    count = list[kDrawListPrims].mCount;
    if (count == 0) {
        return;
    }
    MemClear(pad->mByThird, 3 * sizeof(pad->mByThird));
    at = (Prim**)list[kDrawListPrims].mItems;
    groups = gShownGroups;
    PSMTX44Copy(&channel->mNearProjectionTurned, &((PrimSorting*)gScratchpad)->mWorldToScreen);
    PSMTX44Copy(&channel->mWorldToNearTurned, &((PrimSorting*)gScratchpad)->mNearProjection);
    PSMTX44Copy(&channel->mWorldToNear4096Turned, &((PrimSorting*)gScratchpad)->mWorldToNear);
    ((PrimSorting*)gScratchpad)->mHalfWidth = channel->mWidth / 2;
    ((PrimSorting*)gScratchpad)->mHalfHeight = channel->mHeight / 2;
    hidden = kPrimHidden << channel->mNumber;
    PSMTX44Copy(&pad->mNearProjection, &worldToScreen);
    MTX44Transpose(&channel->mProjection, &projection);
    MatrixToMtx(&channel->mView, pad->mGXView);
    GXGetProjectionv(pad->mGXProjection);
    GXGetViewportv(pad->mGXViewport);
    for (; count > 0; count--, at++) {
        prim = *at;
        if (prim->mFlags & hidden) {
            continue;
        }
        if (prim->mGroups != 0 && !(prim->mGroups & groups)) {
            continue;
        }
        if (prim->mParent != NULL) {
            MatrixTurned(prim->mParent, &prim->mMatrix);
        }
        PSMTX44Copy(&prim->mMatrix, &pad->mWorld);
        PrimSetWorld(&pad->mWorld);
        if (prim->mFlags & kPrimInView) {
            PSMTX44Copy(&kIdentityMatrix, (Matrix*)prim->mView);
        } else {
            PSMTXConcat(MTX(channel->mViewTurned), MTX(pad->mWorld), prim->mView);
            PSMTX44Concat(&worldToScreen, &pad->mWorld, &pad->mScreen);
        }
        if (!(prim->mFlags & kPrimInView) && !(prim->mFlags & kPrimNoCull) && !(prim->mFlags & kPrimPlain)) {
            if (!(prim->mFlags & kPrimFixedBox)) {
                PrimMakeBox(prim);
            }
            MatrixTranspose(&pad->mScreen, &turned);
            if (PrimBoxMissed(&turned, &prim->mMin) == 2) {
                continue;
            }
        }
        piece = prim->mPieces[prim->mBuffer];
        for (pieces = prim->mPieceCount; pieces > 0; pieces--, piece++) {
            if (!(piece->mFlags & hidden)) {
                PrimPieceFindDepth(piece, prim->mFlags, channel);
                PrimPieceSort(piece, prim->mPriority);
            }
        }
    }
    PrimsSortAll();
}

static void PrimSetWorld(const Matrix* world) {
    PSMTX44Copy(world, &sWorld);
}

Prim* PrimMake(s32 kind, s32 count, s32 points, s32 xac) {
    s32 copies, noBuffers, flags;
    Prim* prim;
    s32 size;
    Vec4* corners = NULL;
    s32 shape, vertexSize;
    u16 pieceFlags = kind;
    s32 cornerSize;
    s32 hasCorners = 0;
    s32 pointSize, texCoordSize;
    PrimPiece* piece;
    PrimPiece* to;
    Vec4* point;
    u8* vertex;
    Vec4* corner;
    Vec4* texCoord;
    s32 i;
    s32 k;
    Vec4* cornersOf[2];
    Vec4* texCoordsOf[2];

    flags = kind | 0xC000;
    shape = flags & kPrimKind;
    copies = (flags & kPrimSingle ? -1 : 0) + 2;
    cornersOf[0] = NULL;
    cornersOf[1] = NULL;
    texCoordsOf[0] = NULL;
    texCoordsOf[1] = NULL;
    if (shape < kPrimSprites || shape == kPrimDots) {
        vertexSize = sizeof(PrimVertex);
    } else {
        vertexSize = sizeof(PrimSprite);
    }
    noBuffers = flags & kPrimNoBuffers;
    if (!noBuffers) {
        s32 before;

        before = copies * (count * sizeof(PrimPiece)) + copies * (pointSize = points * (count * sizeof(Vec4)));
        size = before + copies * (points * (vertexSize * count));
        size += sizeof(Prim);
        if (shape == kPrimSpritesTurned || shape == kPrimSprites) {
            pointSize *= 4;
            texCoordSize = points * (count * 4) * 4;
            cornerSize = (s32)(copies * pointSize) + (s32)(copies * texCoordSize);
            if (gPrimMemoryLimit == -1 || gPrimMemoryUsed + cornerSize < gPrimMemoryLimit) {
                corners = GV_AllocMemory(cornerSize);
                if (corners == NULL) {
                    hasCorners = 0;
                } else {
                    gPrimMemoryUsed += cornerSize;
                    MemClear(corners, cornerSize);
                    hasCorners = 1;
                }
            }
        }
    } else {
        size = copies * (count * sizeof(PrimPiece)) + sizeof(Prim);
    }
    prim = GV_AllocMemory(size);
    if (prim == NULL) {
        return NULL;
    }
    MemClear(prim, sizeof(Prim));
    prim->mFlags = flags;
    PSMTX44Copy(&kIdentityMatrix, &prim->mMatrix);
    prim->mGroups = 0;
    prim->xac_ = xac;
    prim->mKind = shape;
    prim->mPieceCount = count;
    prim->mPointCount = points;
    piece = (PrimPiece*)(prim + 1);
    prim->mPieces[0] = piece;
    prim->mPieces[1] = piece + count * (copies - 1);
    if (!noBuffers) {
        Vec4* at = (Vec4*)(piece + count * copies);
        u8* vertices;

        prim->mPoints[0] = at;
        prim->mPoints[1] = at + (copies - 1) * (count * points);
        vertices = (u8*)(at + copies * (count * points));
        prim->mVertices[0] = vertices;
        prim->mVertices[1] = vertices + (copies - 1) * (points * (vertexSize * count));
        if (hasCorners) {
            cornersOf[0] = corners;
            cornersOf[1] = (Vec4*)((u8*)corners + (copies - 1) * (points * (count * 64)));
            texCoordsOf[0] = (Vec4*)((u8*)corners + copies * (points * (count * 64)));
            texCoordsOf[1] = (Vec4*)((u8*)texCoordsOf[0] + (copies - 1) * (points * (count * 16)));
        }
        for (i = 0; i < 2; i++) {
            to = prim->mPieces[i];
            point = prim->mPoints[i];
            vertex = prim->mVertices[i];
            corner = cornersOf[i];
            texCoord = texCoordsOf[i];
            if (hasCorners) {
                for (k = 0; k < count; k++) {
                    to->mPrim = prim;
                    to->mKind = shape;
                    to->mFlags = pieceFlags;
                    to->mCount = points;
                    to->mPoints = point;
                    point += points;
                    to->mVertices = vertex;
                    vertex += vertexSize * points;
                    to->mCorners = corner;
                    corner += points * 4;
                    to->mCornerTexCoords = (u16*)texCoord;
                    texCoord += points;
                    to++;
                }
            } else {
                for (k = 0; k < count; k++) {
                    to->mPrim = prim;
                    to->mKind = shape;
                    to->mFlags = pieceFlags;
                    to->mCount = points;
                    to->mPoints = point;
                    point += points;
                    to->mVertices = vertex;
                    vertex += vertexSize * points;
                    to->mCorners = corner;
                    to->mCornerTexCoords = (u16*)texCoord;
                    to++;
                }
            }
        }
    } else {
        for (i = 0; i < 2; i++) {
            piece = prim->mPieces[i];

            for (k = 0; k < count; k++) {
                piece->mCorners = NULL;
                piece->mCornerTexCoords = NULL;
                piece++;
            }
        }
    }
    return prim;
}

Prim* PrimNew(s32 kind, s32 count, s32 points, s32 xac) {
    Prim* prim = PrimMake(kind, count, points, xac);

    if (prim != NULL) {
        PrimShow(prim);
    }
    return prim;
}

void PrimDelete(Prim* prim) {
    if (prim != NULL) {
        PrimHide(prim);
        PrimFree(prim);
    }
}

void PrimFree(Prim* prim) {
    if (prim != NULL) {
        if (prim->mPieces[0] != NULL && prim->mPieces[0]->mCorners != NULL
            && (prim->mKind == kPrimSpritesTurned || prim->mKind == kPrimSprites)) {
            s32 copies = 2;
            s32 cornerSize, texCoordSize;

            if (prim->mFlags & kPrimSingle) {
                copies = 1;
            }
            cornerSize = prim->mPointCount * (prim->mPieceCount * 16) * 4;
            texCoordSize = prim->mPointCount * (prim->mPieceCount * 4) * 4;
            gPrimMemoryUsed -= (s32)(copies * cornerSize) + (s32)(copies * texCoordSize);
            MemoryFreeLater(prim->mPieces[0]->mCorners);
        }
        MemoryFreeLater(prim);
    }
}

typedef struct TextureRegisters {
    u32 mWords[24];
} TextureRegisters;

void PrimSetTexture(Prim* prim, Texture* texture) {
    if (prim == NULL) {
        return;
    }
    *(TextureRegisters*)&prim->mAlpha = *(TextureRegisters*)texture->x20_;
    prim->mTpl = gFoundTpl;
    prim->mTplIndex = texture->mIndex;
}

void PrimSetBuffers(Prim* prim, Vec4* points0, Vec4* points1, void* vertices0, void* vertices1) {
    s32 vertexSize = sizeof(PrimSprite);
    s32 i, k, count;

    prim->mPoints[0] = points0;
    prim->mPoints[1] = points1;
    prim->mVertices[0] = vertices0;
    prim->mVertices[1] = vertices1;
    count = prim->mPointCount;
    if ((prim->mFlags & kPrimKind) < kPrimSprites) {
        vertexSize = sizeof(PrimVertex);
    }
    for (i = 0; i < 2; i++) {
        u8* vertex;
        Vec4* point;
        PrimPiece* piece;

        piece = prim->mPieces[i];
        point = prim->mPoints[i];
        vertex = prim->mVertices[i];
        for (k = 0; k < prim->mPieceCount; k++) {
            piece->mPrim = prim;
            piece->mKind = prim->mKind;
            piece->mFlags = prim->mFlags;
            piece->mCount = count;
            piece->mPoints = point;
            point += count;
            piece->mVertices = vertex;
            vertex += vertexSize * count;
            piece++;
        }
    }
}

static void PrimMakeTurnedCorners(PrimPiece* piece) {
    f32 (*view)[4] = piece->mPrim->mView;
    Vec4* point = piece->mPoints;
    PrimSprite* sprite = piece->mVertices;
    s32 count = piece->mCount;
    u16* texCoord = piece->mCornerTexCoords;
    Vec4* corner = piece->mCorners;
    Vec at;

    while (count != 0) {
        PSMTXMultVec(view, (Vec*)point, &at);
        corner[0].z = corner[1].z = corner[2].z = corner[3].z = at.z;
        corner[0].x = at.x - sprite->mWidth;
        corner[0].y = at.y - sprite->mHeight;
        corner[1].x = at.x + sprite->mHeight;
        corner[1].y = at.y - sprite->mWidth;
        corner[2].x = at.x + sprite->mWidth;
        corner[2].y = at.y + sprite->mHeight;
        corner[3].x = at.x - sprite->mHeight;
        corner[3].y = at.y + sprite->mWidth;
        texCoord[0] = texCoord[6] = sprite->u0;
        texCoord[1] = texCoord[3] = sprite->v1;
        texCoord[2] = texCoord[4] = sprite->u1;
        texCoord[5] = texCoord[7] = sprite->v0;
        point++;
        sprite++;
        corner += 4;
        texCoord += 8;
        count--;
    }
}

static void PrimMakeCorners(PrimPiece* piece) {
    f32 (*view)[4] = piece->mPrim->mView;
    Vec4* point = piece->mPoints;
    PrimSprite* sprite = piece->mVertices;
    s32 count = piece->mCount;
    u16* texCoord = piece->mCornerTexCoords;
    Vec4* corner = piece->mCorners;
    Vec at;

    while (count != 0) {
        PSMTXMultVec(view, (Vec*)point, &at);
        corner[0].x = corner[3].x = at.x - sprite->mWidth;
        corner[1].x = corner[2].x = at.x + sprite->mWidth;
        corner[0].y = corner[1].y = at.y - sprite->mHeight;
        corner[2].y = corner[3].y = at.y + sprite->mHeight;
        corner[0].z = corner[1].z = corner[2].z = corner[3].z = at.z;
        texCoord[0] = texCoord[6] = sprite->u0;
        texCoord[2] = texCoord[4] = sprite->u1;
        texCoord[1] = texCoord[3] = sprite->v1;
        texCoord[5] = texCoord[7] = sprite->v0;
        point++;
        sprite++;
        corner += 4;
        texCoord += 8;
        count--;
    }
}

enum { kPrimMemory = 200 << 10 };

/* A command of the stage's script: option s sets how much memory sprites' corners may take. Returns what it was. */
s32 PrimMemoryFromScript(void) {
    s32 limit = kPrimMemory;
    s32 before = gPrimMemoryLimit;

    if (ScriptFind('s')) {
        limit = ScriptNextNumber();
    }
    gPrimMemoryLimit = limit;
    return before;
}

void PrimMemoryReset(void) {
    gPrimMemoryLimit = kPrimMemory;
}

void PrimDrawEnd(void) {
    GXSetAlphaCompare(7, 0, 0, 7, 0);
    GXSetZCompLoc(1);
}
