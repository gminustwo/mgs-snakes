#ifndef ENGINE_SURFACE_H
#define ENGINE_SURFACE_H

#include "Engine/Channel.h"
#include "Engine/Texture.h"

/* A curved surface of quads between points that know their slopes: water uses it. Every quad is drawn as strips of smaller ones. The
   points exist twice, one set is drawn while the other is worked out. */

typedef struct SurfacePoint {
    Vec4 mPlace;                    /* 0x00 */
    Vec4 mAlongX;                   /* 0x10  how the place changes toward the next point of a row */
    Vec4 mAlongZ;                   /* 0x20  and toward the next row */
    Vec4 mTexCoord;                 /* 0x30  x and y are used */
} SurfacePoint;
CHECK_SIZEOF(SurfacePoint, 0x40);

typedef struct SurfaceBox {
    Vec4 mMost;                     /* 0x00 */
    Vec4 mLeast;                    /* 0x10 */
} SurfaceBox;

enum { kSurfaceQuadOutside = 2 };   /* SurfaceQuad.mHidden */

typedef struct SurfaceQuad {
    s32 mPoints[4];                 /* 0x00  this row's two, the next row's two */
    s32 mNext[4];                   /* 0x10  the quads beside it: x - 1, x + 1, z - 1, z + 1; -1: none */
    SurfaceBox mBox;                /* 0x20 */
    s32 mHidden;                    /* 0x40  not 0: it isn't drawn */
    s32 mLevel;                     /* 0x44  how coarse it is: 16 >> mLevel steps each way */
    s32 mEdges;                     /* 0x48  1 << n: mNext[n] is coarser */
    u8 x4c_[0x10];
} SurfaceQuad;
CHECK_SIZEOF(SurfaceQuad, 0x5C);

/* Surface.mFlags; the lowest four bits: not drawn in that channel */
enum {
    kSurfaceFixedLevel = 0x20,      /* the quads' levels stay as they are */
    kSurfaceFog = 0x40,             /* black fog */
    kSurfaceKind = 0xFF00,
    kSurfacePlain = 0,              /* any other kind reflects its picture */
    kSurfaceKind1 = 0x100,
    kSurfaceKind2 = 0x200,
    kSurfaceKind3 = 0x300,
    kSurfaceWritesDepth = 0x10000,
    kSurfaceClamps = 0x80000000     /* its picture isn't repeated */
};

typedef struct Surface {
    Matrix mMatrix;                 /* 0x00 */
    Matrix* mFollows;               /* 0x40  not NULL: copied to mMatrix when it is drawn */
    void* x44_;                     /* 0x44 */
    u32 mFlags;                     /* 0x48 */
    s32 mPointCount;                /* 0x4C */
    s32 mQuadCount;                 /* 0x50 */
    s32 mGroups;                    /* 0x54  the maps it is on */
    u8 x58_[4];
    s32 mArchive;                   /* 0x5C  its texture archive */
    f32 mDetail;                    /* 0x60  1 << mDetailBits */
    s32 mDetailBits;                /* 0x64 */
    s32 mSet;                       /* 0x68  the points that are drawn, 0 or 1 */
    Texture* mTexture;              /* 0x6C */
    SurfacePoint* mPoints[2];       /* 0x70 */
    SurfaceQuad* mQuads;            /* 0x78 */
    u8 x7c_[4];
    SurfaceBox mBox;                /* 0x80 */
    Matrix mTexMatrix;              /* 0xA0  for reflections (a guess) */
    TPLFile* mTpl;                  /* 0xE0 */
    u32 mTplIndex;                  /* 0xE4 */
    u8 mAlpha;                      /* 0xE8  seen from above */
    u8 mAlphaMore;                  /* 0xE9  more of it the more it faces the camera */
    u8 xea_[2];
} Surface;
CHECK_OFFSETOF(Surface, mBox, 0x80);
CHECK_SIZEOF(Surface, 0xEC);

void SurfacesInit(void);            /* once: the drawing hook */
void SurfaceShow(Surface* surface);
void SurfaceHide(Surface* surface);
Surface* SurfaceNew(u32 flags, s32 quads, s32 points);
void SurfaceFree(Surface* surface);
void SurfaceFindBoxes(Surface* surface);
void SurfaceSetDetail(Surface* surface, s32 bits);

#endif
