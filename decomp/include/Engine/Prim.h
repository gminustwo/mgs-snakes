#ifndef ENGINE_PRIM_H
#define ENGINE_PRIM_H

#include "Engine/Math.h"
#include "Engine/Texture.h"

struct Prim;

/* What is sorted and drawn: one of a prim's pieces (a strip, a line, a group of sprites or dots). */
typedef struct PrimPiece {
    s32 mDepth;                     /* 0x00  first the distance, then the sorting key made of it: the greater, the farther */
    struct PrimPiece* mNext;        /* 0x04  in the same slot of the sorting table */
    struct Prim* mPrim;             /* 0x08 */
    s16 mKind;                      /* 0x0C  kPrimLines ... */
    u16 mFlags;                     /* 0x0E  the lower half of the prim's; 0x1000 << channel: not drawn there */
    u8 x10_[2];
    u8 mCount;                      /* 0x12  points */
    u8 mDotSize;                    /* 0x13  sixths of a pixel, for prims with kPrimSize */
    Vec4* mPoints;                  /* 0x14 */
    void* mVertices;                /* 0x18 */
    Vec4* mCorners;                 /* 0x1C  sprites: four a point, made when it is drawn; or NULL */
    u16* mCornerTexCoords;          /* 0x20  and their u, v */
} PrimPiece;
CHECK_SIZEOF(PrimPiece, 0x24);

/* The vertices of all kinds but the sprites. */
typedef struct PrimVertex {
    union {
        struct {
            u8 r, g, b, a;          /* 0x0 */
        };
        u32 mColor;                 /*      all four */
    };
    u16 u, v;                       /* 0x4  4096 = the whole picture */
    s16 q;                          /* 0x8  0x1000 */
    u16 mFlags;                     /* 0xA  0x8000: no triangle (line) ends here */
} PrimVertex;
CHECK_SIZEOF(PrimVertex, 0xC);

typedef struct PrimSprite {
    union {
        struct {
            u8 r, g, b, a;          /* 0x0 */
        };
        u32 mColor;                 /*      all four */
    };
    u16 u0, v0;                     /* 0x4 */
    s16 mWidth, mHeight;            /* 0x8  from the middle to the edge */
    u16 u1, v1;                     /* 0xC */
} PrimSprite;
CHECK_SIZEOF(PrimSprite, 0x10);

/* PrimNew's first parameter: a kind and flags. */
enum {
    kPrimLines = 1,
    kPrimStrip = 2,
    kPrimStrip3 = 3,                /* drawn as kPrimStrip is */
    kPrimSprites = 4,
    kPrimSpritesTurned = 5,         /* corners up, down and to the sides */
    kPrimDots = 12,
    kPrimKind = 0xF,

    kPrimSize = 0x10,               /* thick lines; dots of mDotSize */
    kPrimOnTop = 0x20,              /* whatever is in front of it */
    kPrimWritesDepth = 0x40,
    kPrimPlain = 0x80,              /* its matrix isn't looked at: drawn with the first one, not culled */
    kPrimNoBuffers = 0x100,         /* PrimSetBuffers gives it points and vertices */
    kPrimSingle = 0x200,            /* one copy of them, not two */
    kPrimInView = 0x400,            /* its points are relative to the camera */
    kPrimNoCull = 0x800,
    kPrimHidden = 0x1000,           /* << channel (4 bits) */
    kPrimTextured = 0x20000,
    kPrimFog = 0x40000,
    kPrimBlended = 0x80000,
    kPrimBlended2 = 0x100000,       /* handled as kPrimBlended is */
    kPrimBroken = 0x400000,         /* triangles (lines) one by one, by their vertices' flags */
    kPrimFrontOnly = 0x1000000,     /* one of the two: which side of its triangles is seen */
    kPrimBackOnly = 0x2000000,
    kPrimAlphaTest = 0x4000000,
    kPrimFixedBox = 0x40000000      /* mMin and mMax are its owner's work */
};

/* A list of points drawn as one piece: strips, sprites or lines. It has two copies of its points and vertices, one shown while the
   other is written (mBuffer). */
typedef struct Prim {
    Matrix mMatrix;                 /* 0x00  its place; the points are relative to it */
    f32 mView[3][4];                /* 0x40  the same as the camera sees it, for the graphics chip */
    u8 x70_[0x10];
    Vec4 mMin;                      /* 0x80  the box around its points */
    Vec4 mMax;                      /* 0x90 */
    Matrix* mParent;                /* 0xA0  mMatrix is copied from it every frame, or NULL */
    union {
        s32 mFlags;                 /* 0xA4  kPrim... */
        s32 mHidden;                /*       the same, under its first name here */
    };
    union {
        s32 mGroups;                /* 0xA8  bits of the maps it is in; 0: drawn in all */
        void* mTexture;             /*       the same, under its first name here */
    };
    s16 xac_;                       /* 0xAC  PrimNew's last parameter */
    s16 mKind;                      /* 0xAE  kPrimLines ... */
    s16 mPieceCount;                /* 0xB0 */
    s16 mPointCount;                /* 0xB2  of each piece */
    s32 mBuffer;                    /* 0xB4  0 or 1 */
    Vec4* mPoints[2];               /* 0xB8 */
    void* mVertices[2];             /* 0xC0  PrimVertex or PrimSprite */
    u64 mAlpha;                     /* 0xC8  how it blends: the PlayStation 2's ALPHA register */
    u8 xd0_[0x58];                  /* 0xD0  more of the texture's registers */
    PrimPiece* mPieces[2];          /* 0x128 */
    s32 mPriority;                  /* 0x130  this much nearer than it is */
    u8 x134_[4];
    TPLFile* mTpl;                  /* 0x138  its picture */
    u32 mTplIndex;                  /* 0x13C */
    struct Object* mObject;         /* 0x140  with kPrimPlain: drawn with its picture in the prim's place (a guess) */
    f32 (*mObjectMatrix)[4];        /* 0x144  for its texture coordinates */
    s32 mMatrixIndex;               /* 0x148  where mView is on the graphics chip, -1: not yet */
    u8 x14c_[4];
} Prim;
CHECK_OFFSETOF(Prim, mVertices, 0xC0);
CHECK_OFFSETOF(Prim, mPriority, 0x130);
CHECK_SIZEOF(Prim, 0x150);

/* making them */
Prim* PrimMake(s32 kind, s32 count, s32 points, s32 xac);       /* not drawn yet */
Prim* PrimNew(s32 kind, s32 count, s32 points, s32 xac);
void PrimDelete(Prim* prim);
void PrimFree(Prim* prim);                                      /* PrimDelete for one that isn't drawn */
void PrimSetTexture(Prim* prim, Texture* texture);
void PrimSetBuffers(Prim* prim, Vec4* points0, Vec4* points1, void* vertices0, void* vertices1);
void PrimMakeBox(Prim* prim);
extern Matrix kIdentityMatrix;                                  /* 7F49327C */
void PrimMemoryReset(void);
s32 PrimMemoryFromScript(void);

/* drawing them */
struct Channel;
extern PrimPiece* gPrimsByDepth[64];                            /* what PrimsSort leaves: lists sorted by distance */
void PrimsSort(struct Channel* channel, s32 buffer);            /* a pass of the channel */
void PrimDrawInit(void);
void PrimDrawReset(void);                                       /* nothing is known about the graphics chip's state */
void PrimFogKeep(void);
void PrimFogRestore(void);
s32 PrimPieceDraw(PrimPiece* piece, s32 r4, s32 r5, s32 direct);    /* direct 1: sprites are not made in memory */
void PrimMatricesReset(void);
void PrimMatricesLoad(void);
s32 PrimPieceMatrix(PrimPiece* piece);          /* gives it a place on the chip; how many are taken, -1: full */
void PrimDrawEnd(void);

void* CurrentTexture(s32 maps);     /* really a number: the bits of these maps (Prim.mGroups) */

extern s32 gTextureSet;             /* the current map: gCurrentMap for drawings */
Prim* fn_7F1C6BB4(Prim* prim);                  /* hides it and frees it; returns NULL */

INLINE void PrimUseTexture(Prim* prim, s32 set) {
    prim->mTexture = CurrentTexture(set);
}

#endif
