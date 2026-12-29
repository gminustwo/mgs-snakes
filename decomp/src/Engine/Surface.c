#include "Engine/Math.h"
#include "Engine/Surface.h"
#include "Engine/DrawHook.h"
#include "Engine/Matrix.h"
#include "Engine/Memory.h"
#include "Engine/ObjectDraw.h"
#include "Engine/Scratchpad.h"
#include "Engine/View.h"
#include "Engine/gcn_dgd.h"
#include "Sdk/GX.h"
#include "Sdk/GXVert.h"
#include "Sdk/MTX.h"

/* Curved surfaces: each quad is a cubic patch, drawn as strips. */

#define MIN(a, b) ((a) < (b) ? (a) : (b))
#define MAX(a, b) ((a) > (b) ? (a) : (b))

enum { kSteps = 16 };               /* the finest a side is divided into */

typedef struct SurfaceVertex {
    Vec mPlace;                     /* 0x00 */
    Vec mNormal;                    /* 0x0C */
    u32 mColor;                     /* 0x18 */
    f32 u, v;                       /* 0x1C */
} SurfaceVertex;
CHECK_SIZEOF(SurfaceVertex, 0x24);

/* The scratchpad while surfaces are drawn. */
typedef struct SurfacePad {
    Matrix mWorldToScreen;          /* 0x000 */
    Matrix mView;                   /* 0x040  the camera, turned back so only its place is left */
    Matrix mTurn;                   /* 0x080 */
    Matrix mMatrix;                 /* 0x0C0  the surface's */
    Matrix mToScreen;               /* 0x100 */
    u8 x140_[0x80];
    Vec4 mScreen;                   /* 0x1C0  half the width, half the height, 1 / the projection's x; w: BoxOutside */
    u8 x1d0_[0x610];
    s32 x7e0_;                      /* 0x7E0 */
    s32 mKind;                      /* 0x7E4 */
    f32 mZoom;                      /* 0x7E8 */
    f32 mZoomInverse;               /* 0x7EC */
} SurfacePad;
CHECK_OFFSETOF(SurfacePad, mScreen, 0x1C0);
CHECK_OFFSETOF(SurfacePad, mKind, 0x7E4);

static s32 sReady;
static Vec sOffset;                 /* these are only written */
static Vec sScale;
static Matrix sTexMatrix;
static Mtx sReflection;
static Mtx sCamera;
static Mtx sToCamera;
static Mtx sToEye;        /* what reflections are worked out with */
static Mtx sWorld;
static Mtx sTexMtx;
static DrawHook sHook;



/* t * t * t, t * t, t, 1 for t from 1 down to 0 */
static const Vec4 sPowers[kSteps + 1] = {
    {1.0f, 1.0f, 1.0f, 1.0f},
    {0.823974609375f, 0.87890625f, 0.9375f, 1.0f},
    {0.669921875f, 0.765625f, 0.875f, 1.0f},
    {0.536376953125f, 0.66015625f, 0.8125f, 1.0f},
    {0.421875f, 0.5625f, 0.75f, 1.0f},
    {0.324951171875f, 0.47265625f, 0.6875f, 1.0f},
    {0.244140625f, 0.390625f, 0.625f, 1.0f},
    {0.177978515625f, 0.31640625f, 0.5625f, 1.0f},
    {0.125f, 0.25f, 0.5f, 1.0f},
    {0.083740234375f, 0.19140625f, 0.4375f, 1.0f},
    {0.052734375f, 0.140625f, 0.375f, 1.0f},
    {0.030517578125f, 0.09765625f, 0.3125f, 1.0f},
    {0.015625f, 0.0625f, 0.25f, 1.0f},
    {0.006591796875f, 0.03515625f, 0.1875f, 1.0f},
    {0.001953125f, 0.015625f, 0.125f, 1.0f},
    {0.000244140625f, 0.00390625f, 0.0625f, 1.0f},
    {0.0f, 0.0f, 0.0f, 1.0f},
};
/* 3 * t * t, 2 * t, 1, 0: how those change */
static const Vec4 sSlopes[kSteps + 1] = {
    {3.0f, 2.0f, 1.0f, 0.0f},
    {2.63671875f, 1.875f, 1.0f, 0.0f},
    {2.296875f, 1.75f, 1.0f, 0.0f},
    {1.98046875f, 1.625f, 1.0f, 0.0f},
    {1.6875f, 1.5f, 1.0f, 0.0f},
    {1.41796875f, 1.375f, 1.0f, 0.0f},
    {1.171875f, 1.25f, 1.0f, 0.0f},
    {0.94921875f, 1.125f, 1.0f, 0.0f},
    {0.75f, 1.0f, 1.0f, 0.0f},
    {0.57421875f, 0.875f, 1.0f, 0.0f},
    {0.421875f, 0.75f, 1.0f, 0.0f},
    {0.29296875f, 0.625f, 1.0f, 0.0f},
    {0.1875f, 0.5f, 1.0f, 0.0f},
    {0.10546875f, 0.375f, 1.0f, 0.0f},
    {0.046875f, 0.25f, 1.0f, 0.0f},
    {0.01171875f, 0.125f, 1.0f, 0.0f},
    {0.0f, 0.0f, 1.0f, 0.0f},
};
/* from two places and their slopes to a cubic's factors */
static const Matrix sHermite = {{
    {2.0f, -2.0f, 1.0f, 1.0f},
    {-3.0f, 3.0f, -2.0f, -1.0f},
    {0.0f, 0.0f, 1.0f, 0.0f},
    {1.0f, 0.0f, 0.0f, 0.0f},
}};
static Vec sReflectionPlace = {-3800.0f, -10300.0f, -4300.0f};

static void SurfaceDrawAll(Channel* channel, s32 buffer, DrawList* list, s32 stage);

void SurfacesInit(void) {
    if (!sReady) {
        DrawHookInit(&sHook, 0x325CCF, 0xF1, 2, 0, SurfaceDrawAll, 32);
        DrawHookAdd(&sHook);
        sReady = 1;
    }
}

void SurfaceShow(Surface* surface) {
    if (sReady) {
        DrawListAddTo(sHook.mList, surface);
    }
}

void SurfaceHide(Surface* surface) {
    if (sReady) {
        DrawListRemoveFrom(sHook.mList, surface);
    }
}

/* 0: all of the box is seen, 1: some of it, 2: none. to->w: how far away its middle is */
static s32 SurfaceBoxOutside(const Matrix* matrix, const SurfaceBox* box, Vec4* to, s32 r6) {
    f32 depth = 0.0f;
    s32 all = -1;
    s32 any = 0;
    s32 i;

    for (i = 0; i < 8; i++) {
        Vec4 corner, at;
        f32 w;
        s32 sides;

        corner.x = i & 1 ? box->mMost.x : box->mLeast.x;
        corner.y = i & 2 ? box->mMost.y : box->mLeast.y;
        corner.z = i & 4 ? box->mMost.z : box->mLeast.z;
        corner.w = 1.0f;
        MatrixApply(matrix, &corner, &at);
        depth += at.w;
        w = AbsF(at.w);
        sides = 0;
        if (at.x > w) {
            sides |= 1;
        }
        if (at.x < -w) {
            sides |= 2;
        }
        if (at.y > w) {
            sides |= 4;
        }
        if (at.y < -w) {
            sides |= 8;
        }
        if (at.z <= at.w) {
            sides |= 0x10;
        }
        if (at.z > 0.0f) {
            sides |= 0x20;
        }
        all &= sides;
        any |= sides;
    }
    to->w = depth / 8.0f;
    if (all & 0x3F) {
        return 2;
    }
    return (any & 0x3F) != 0;
}

/* The factors of the cubic from one place to another. */
static void CubicMake(Matrix* to, Vec4* from, Vec4* until, Vec4* slopeFrom, Vec4* slopeUntil) {
    Matrix ends;

    ends.mRow[0] = *from;
    ends.mRow[1] = *until;
    ends.mRow[2] = *slopeFrom;
    ends.mRow[3] = *slopeUntil;
    PSMTX44Concat(&sHermite, &ends, to);
}

#ifdef __MWERKS__
static asm void Vec4Between(register Vec4* to, register const Vec4* from, register const Vec4* until, register f32 share) {
    nofralloc
    psq_l f2, 0(from), 0, 0
    psq_l f3, 0(until), 0, 0
    ps_sub f3, f3, f2
    ps_madds0 f3, f3, share, f2
    psq_st f3, 0(to), 0, 0
    psq_l f2, 8(from), 0, 0
    psq_l f3, 8(until), 0, 0
    ps_sub f3, f3, f2
    ps_madds0 f3, f3, share, f2
    psq_st f3, 8(to), 0, 0
    blr
}
#else
static void Vec4Between(Vec4* to, const Vec4* from, const Vec4* until, f32 share) {
    f32 x = __builtin_fmaf(until->x - from->x, share, from->x);
    f32 y = __builtin_fmaf(until->y - from->y, share, from->y);
    f32 z, w;

    to->x = x;
    to->y = y;
    z = __builtin_fmaf(until->z - from->z, share, from->z);
    w = __builtin_fmaf(until->w - from->w, share, from->w);
    to->z = z;
    to->w = w;
}
#endif

/* The two sides of a strip take turns in the array. Next to a coarser quad every second point has to lie on that one's edge. */

/* A picture on it as if it mirrored that. The height isn't used. */
static void SurfaceDrawShiny(s32 level, s32 edges, SurfacePoint* p0, SurfacePoint* p1, SurfacePoint* p2, SurfacePoint* p3, u8 alpha,
                             u8 alphaMore) {
    s32 n;
    SurfaceVertex* row;
    SurfaceVertex* vertex;
    s32 i, k;
    s32 steps = 1 << (4 - level);
    s32 count = steps * 2 + 2;
    Matrix left, right, across;
    SurfacePoint a, b;
    SurfaceVertex vertices[(kSteps + 1) * 2];
    Mtx turn;
    Vec4 at;
    Vec way;
    Vec normal;
    Vec4 alongX, alongZ;
    const Vec4* powers;
    const Vec4* slopes;
    const Vec4* power;
    const Vec4* slope;
    s32 step;

    CubicMake(&left, &p0->mPlace, &p2->mPlace, &p0->mAlongZ, &p2->mAlongZ);
    CubicMake(&right, &p1->mPlace, &p3->mPlace, &p1->mAlongZ, &p3->mAlongZ);
    step = kSteps / steps;
    powers = sPowers;
    slopes = sSlopes;
    for (i = 0; i <= steps; i++) {
        MatrixApply(&left, powers, &a.mPlace);
        MatrixApply(&left, slopes, &a.mAlongZ);
        Vec4Between(&a.mAlongX, &p0->mAlongX, &p2->mAlongX, powers->z);
        Vec4Between(&a.mTexCoord, &p0->mTexCoord, &p2->mTexCoord, powers->z);
        MatrixApply(&right, powers, &b.mPlace);
        MatrixApply(&right, slopes, &b.mAlongZ);
        Vec4Between(&b.mAlongX, &p1->mAlongX, &p3->mAlongX, powers->z);
        Vec4Between(&b.mTexCoord, &p1->mTexCoord, &p3->mTexCoord, powers->z);
        CubicMake(&across, &a.mPlace, &b.mPlace, &a.mAlongX, &b.mAlongX);
        row = &vertices[i & 1];
        power = sPowers;
        slope = sSlopes;
        vertex = row;
        for (k = 0; k <= steps; k++) {
            MatrixApply(&across, power, &at);
            vertex->mPlace.x = at.x;
            vertex->mPlace.y = at.y;
            vertex->mPlace.z = at.z;
            MatrixApply(&across, slope, &alongX);
            Vec4Between(&alongZ, &a.mAlongZ, &b.mAlongZ, power->z);
            fn_7F1156FC(&at, &alongX, &alongZ);
            vertex->mNormal.x = -at.x;
            vertex->mNormal.y = -at.y;
            vertex->mNormal.z = -at.z;
            vertex->mColor = 0x80808080;
            Vec4Between(&at, &a.mTexCoord, &b.mTexCoord, power->z);
            vertex->u = at.x;
            vertex->v = at.y;
            power += step;
            slope += step;
            vertex += 2;
        }
        if (((edges & 8) && i == 0) || ((edges & 4) && i == steps)) {
            for (k = 0; k < steps; k += 2) {
                row[2] = row[0];
                row += 4;
            }
        }
        if (i & 1) {
            if (edges & 2) {
                vertices[1] = vertices[0];
            }
            if (edges & 1) {
                vertices[count - 1] = vertices[count - 2];
            }
        }
        if (i != 0) {
            GXBegin(kGXTriangleStrip, 2, count);
            PSMTXCopy(sToEye, turn);
            turn[0][3] = 0.0f;
            turn[1][3] = 0.0f;
            turn[2][3] = 0.0f;
            for (n = 0; n < count; n++) {
                f32 facing, u, v;
                s32 now;

                vertex = &vertices[n];
                PSMTXMultVec(sToEye, &vertex->mPlace, &way);
                PSVECNormalize(&way, &way);
                PSMTXMultVec(turn, &vertex->mNormal, &normal);
                PSVECNormalize(&normal, &normal);
                facing = PSVECDotProduct(&way, &normal);
                u = way.x - 2.0f * facing * normal.x;
                v = way.y - 2.0f * facing * normal.y;
                u = u * 0.5f + 0.5f;
                v = v * 0.5f + 0.5f;
                now = alpha + fn_7F030A40(facing * alphaMore);
                now = MIN(now, 255) < 0 ? 0 : MIN(now, 255);
                GXPosition3f32(vertex->mPlace.x, 0.0f, vertex->mPlace.z);
                GXColor4u8(255, 255, 255, now);
                GXTexCoord2f32(u, v);
            }
            GXEnd();
        }
        powers += step;
        slopes += step;
    }
}

static void SurfaceDrawPlain(s32 level, s32 edges, SurfacePoint* p0, SurfacePoint* p1, SurfacePoint* p2, SurfacePoint* p3) {
    s32 n;
    SurfaceVertex* row;
    SurfaceVertex* vertex;
    s32 i, k;
    s32 steps = 1 << (4 - level);
    s32 count = steps * 2 + 2;
    Matrix left, right, across;
    SurfacePoint a, b;
    SurfaceVertex vertices[(kSteps + 1) * 2];
    const Vec4* powers;
    const Vec4* slopes;
    const Vec4* power;
    const Vec4* slope;
    s32 step;

    CubicMake(&left, &p0->mPlace, &p2->mPlace, &p0->mAlongZ, &p2->mAlongZ);
    CubicMake(&right, &p1->mPlace, &p3->mPlace, &p1->mAlongZ, &p3->mAlongZ);
    step = kSteps / steps;
    powers = sPowers;
    slopes = sSlopes;
    for (i = 0; i <= steps; i++) {
        MatrixApply(&left, powers, &a.mPlace);
        MatrixApply(&left, slopes, &a.mAlongZ);
        Vec4Between(&a.mAlongX, &p0->mAlongX, &p2->mAlongX, powers->z);
        Vec4Between(&a.mTexCoord, &p0->mTexCoord, &p2->mTexCoord, powers->z);
        MatrixApply(&right, powers, &b.mPlace);
        MatrixApply(&right, slopes, &b.mAlongZ);
        Vec4Between(&b.mAlongX, &p1->mAlongX, &p3->mAlongX, powers->z);
        Vec4Between(&b.mTexCoord, &p1->mTexCoord, &p3->mTexCoord, powers->z);
        CubicMake(&across, &a.mPlace, &b.mPlace, &a.mAlongX, &b.mAlongX);
        row = &vertices[i & 1];
        power = sPowers;
        slope = sSlopes;
        vertex = row;
        for (k = 0; k <= steps; k++) {
            Vec4 at, alongX, alongZ;

            MatrixApply(&across, power, &at);
            vertex->mPlace.x = at.x;
            vertex->mPlace.y = at.y;
            vertex->mPlace.z = at.z;
            MatrixApply(&across, slope, &alongX);
            Vec4Between(&alongZ, &a.mAlongZ, &b.mAlongZ, power->z);
            fn_7F1156FC(&at, &alongX, &alongZ);
            vertex->mNormal.x = -at.x;
            vertex->mNormal.y = -at.y;
            vertex->mNormal.z = -at.z;
            vertex->mColor = 0x80808080;
            Vec4Between(&at, &a.mTexCoord, &b.mTexCoord, power->z);
            vertex->u = at.x;
            vertex->v = at.y;
            power += step;
            slope += step;
            vertex += 2;
        }
        if (((edges & 8) && i == 0) || ((edges & 4) && i == steps)) {
            for (k = 0; k < steps; k += 2) {
                row[2] = row[0];
                row += 4;
            }
        }
        if (i & 1) {
            if (edges & 2) {
                vertices[1] = vertices[0];
            }
            if (edges & 1) {
                vertices[count - 1] = vertices[count - 2];
            }
        }
        if (i != 0) {
            GXBegin(kGXTriangleStrip, 2, count);
            for (n = 0; n < count; n++) {
                vertex = &vertices[n];
                GXPosition3f32(vertex->mPlace.x, vertex->mPlace.y, vertex->mPlace.z);
                GXColor4u8(255, 255, 255, 255);
                GXTexCoord2f32(vertex->u / 3.75f, vertex->v / 3.75f);
            }
            GXEnd();
        }
        powers += step;
        slopes += step;
    }
}

static void SurfaceDraw(Channel* channel, Surface* surface) {
    Matrix projection, view;
    Mtx toCamera, normals;
    Matrix texMatrix;
    GXTexObj texture;
    s32 levels[5] = {0, 0, 0, 0, 0};    /* how many quads there are of each */
    SurfacePad* pad = (SurfacePad*)gScratchpad;
    GXTlutObj palette;
    s32 fogR, fogG, fogB;
    SurfaceQuad* quad;
    SurfacePoint* points;
    s32 i;

    pad->mMatrix = surface->mMatrix;
    if (surface->mFollows != NULL) {
        pad->mMatrix = *surface->mFollows;
        surface->mMatrix = pad->mMatrix;
    }
    PSMTX44Concat(&pad->mMatrix, &channel->mWorldToScreen, &pad->mToScreen);
    MTX44Transpose(&channel->mProjection, &projection);
    GXSetProjection((f32 (*)[4])&projection, 0);
    if (SurfaceBoxOutside(&pad->mToScreen, &surface->mBox, &pad->mScreen, 1) == 2) {
        return;
    }
    PSMTX44Concat(&pad->mMatrix, &channel->mView, &view);
    MatrixToMtx(&view, toCamera);
    DrawGetTexture(surface->mTpl, surface->mTplIndex, &texture, &palette, 0);
    if (surface->mFlags & kSurfaceClamps) {
        GXInitTexObjWrapMode(&texture, 0, 0);
    } else {
        GXInitTexObjWrapMode(&texture, 1, 1);
    }
    GXLoadTexObj(&texture, 0);
    GXSetTevOrder(0, 0, 0, 4);
    GXSetTevAlphaIn(0, 7, 4, 5, 7);
    GXSetTevAlphaOp(0, 0, 0, 0, 1, 0);
    GXSetTevColorIn(0, 15, 8, 10, 15);
    GXSetTevColorOp(0, 0, 0, 0, 1, 0);
    GXSetNumTevStages(1);
    GXSetNumTexGens(1);
    GXSetNumIndStages(0);
    GXSetChanCtrl(4, 1, 1, 1, 0, 2, 0);
    GXSetNumChans(1);
    DrawSetBlend(((u32*)surface->mTexture->x20_)[1]);
    sScale.x = surface->mTexture->mTurnedScale.x;
    sScale.y = surface->mTexture->mTurnedScale.y;
    sScale.z = surface->mTexture->mTurnedScale.z;
    sOffset.x = surface->mTexture->mTurnedOffset.x;
    sOffset.y = surface->mTexture->mTurnedOffset.y;
    sOffset.z = surface->mTexture->mTurnedOffset.z;
    PSMTX44Concat(&pad->mView, &surface->mTexMatrix, &texMatrix);
    MatrixToMtx(&texMatrix, sTexMtx);
    sTexMatrix = texMatrix;
    MatrixToMtx(&channel->mCamera, sCamera);
    PSMTXConcat(sWorld, sCamera, sReflection);
    PSMTXCopy(sCamera, sReflection);
    sReflection[0][3] = sReflectionPlace.x;
    sReflection[1][3] = sReflectionPlace.y;
    sReflection[2][3] = sReflectionPlace.z;
    GXClearVtxDesc();
    GXSetVtxDesc(9, 1);
    GXSetVtxDesc(11, 1);
    GXSetVtxDesc(13, 1);
    DrawSetCull(0, 0);
    GXSetZMode(1, 3, 0);
    if (surface->mFlags & kSurfaceWritesDepth) {
        GXSetZMode(1, 3, 1);
    }
    MatrixToMtx(&surface->mMatrix, sWorld);
    PSMTXConcat(sTexMtx, sWorld, sToEye);
    PSMTXInvXpose(toCamera, normals);
    GXLoadPosMtxImm(toCamera, 0);
    PSMTXCopy(toCamera, sToCamera);
    GXLoadNrmMtxImm(normals, 0);
    GXSetCurrentMtx(0);
    GXSetTexCoordGen(0, 1, 4, kGXIdentity);
    pad->mKind = surface->mFlags & kSurfaceKind;
    switch (pad->mKind) {
    case kSurfacePlain:
        break;
    case kSurfaceKind1:
        sScale.x = -0.4999f * surface->mTexture->mScaleU;
        sScale.y = -0.4999f * surface->mTexture->mScaleV;
        sScale.z = 1.0f;
        sOffset.x = surface->mTexture->mU + -0.5f * surface->mTexture->mScaleU;
        sOffset.y = surface->mTexture->mV + -0.5f * surface->mTexture->mScaleV;
        sOffset.z = 1.0f;
        break;
    case kSurfaceKind2:
        break;
    case kSurfaceKind3:
        sScale.x = -0.4999f * surface->mTexture->mScaleU;
        sScale.y = -0.4999f * surface->mTexture->mScaleV;
        sScale.z = 1.0f;
        sOffset.x = surface->mTexture->mU + -0.5f * surface->mTexture->mScaleU;
        sOffset.y = surface->mTexture->mV + -0.5f * surface->mTexture->mScaleV;
        sOffset.z = 0.0f;
        break;
    }
    if (surface->mFlags & kSurfaceFog) {
        FogGetColor(&fogR, &fogG, &fogB);
        FogSetColor(0, 0, 0);
        fn_7F1DED48(1);
    }
    if (!(surface->mFlags & kSurfaceFixedLevel)) {
        quad = surface->mQuads;
        for (i = surface->mQuadCount; i > 0; i--, quad++) {
            f32 size;
            s32 level, bits;

            quad->mHidden &= ~0xF;
            if (SurfaceBoxOutside(&pad->mToScreen, &quad->mBox, &pad->mScreen, 1) == 2) {
                quad->mHidden |= kSurfaceQuadOutside;
            }
            /* below 0, so every quad gets level 2 */
            size = -(pad->mScreen.w * pad->mScreen.z + surface->mDetail);
            size = MAX(size, 0.0f);
            level = (s32)MIN(size, 999999.0f);
            bits = level;
            if (!(level & 0x80000000)) {
                bits = ~level;
            }
            for (level = 0; (bits & 0x40000000) && level < 32; level++) {
                bits <<= 1;
            }
            level = 31 - level;
            level -= surface->mDetailBits;
            if (level > 4) {
                level = 4;
            }
            if (level < 2) {
                level = 2;
            }
            quad->mLevel = level;
            levels[level]++;
        }
        i = surface->mQuadCount;
        quad = surface->mQuads;
        for (; i > 0; i--) {
            quad->mEdges = 0;
            if (quad->mNext[0] != -1 && quad->mLevel < surface->mQuads[quad->mNext[0]].mLevel) {
                quad->mEdges |= 1;
            }
            if (quad->mNext[1] != -1 && quad->mLevel < surface->mQuads[quad->mNext[1]].mLevel) {
                quad->mEdges |= 2;
            }
            if (quad->mNext[2] != -1 && quad->mLevel < surface->mQuads[quad->mNext[2]].mLevel) {
                quad->mEdges |= 4;
            }
            if (quad->mNext[3] != -1 && quad->mLevel < surface->mQuads[quad->mNext[3]].mLevel) {
                quad->mEdges |= 8;
            }
            quad++;
        }
    }
    points = surface->mPoints[surface->mSet];
    quad = surface->mQuads;
    for (i = surface->mQuadCount; i > 0; i--) {
        if (quad->mHidden == 0) {
            if (pad->mKind == kSurfacePlain) {
                SurfaceDrawPlain(quad->mLevel, quad->mEdges, &points[quad->mPoints[0]], &points[quad->mPoints[1]],
                                 &points[quad->mPoints[2]], &points[quad->mPoints[3]]);
            } else {
                SurfaceDrawShiny(quad->mLevel, quad->mEdges, &points[quad->mPoints[0]], &points[quad->mPoints[1]],
                                 &points[quad->mPoints[2]], &points[quad->mPoints[3]], surface->mAlpha, surface->mAlphaMore);
            }
        }
        quad++;
    }
    if (surface->mFlags & kSurfaceFog) {
        FogSetColor(fogR, fogG, fogB);
    }
    GXSetZMode(1, 3, 0);
}

/* The hook's: all surfaces, one texture archive after the other. */
static void SurfaceDrawAll(Channel* channel, s32 buffer, DrawList* list, s32 stage) {
    SurfacePad* pad = (SurfacePad*)gScratchpad;
    Surface** item;
    s32 i, archives, used;
    s32 notIn = 1 << channel->mNumber;
    TextureArchive* archive;
    TextureArchive** at;

    if (list->mCount == 0) {
        return;
    }
    pad->x7e0_ = 0;
    pad->mWorldToScreen = channel->mWorldToScreen;
    pad->mView = channel->mView;
    PSMTX44Identity(&pad->mTurn);
    pad->mTurn.mRow[0].x = -channel->mCamera.mRow[0].x;
    pad->mTurn.mRow[0].y = -channel->mCamera.mRow[0].z;
    pad->mTurn.mRow[0].z = channel->mCamera.mRow[0].y;
    pad->mTurn.mRow[1].x = -channel->mCamera.mRow[1].x;
    pad->mTurn.mRow[1].y = -channel->mCamera.mRow[1].z;
    pad->mTurn.mRow[1].z = channel->mCamera.mRow[1].y;
    pad->mTurn.mRow[2].x = -channel->mCamera.mRow[2].x;
    pad->mTurn.mRow[2].y = -channel->mCamera.mRow[2].z;
    pad->mTurn.mRow[2].z = channel->mCamera.mRow[2].y;
    PSMTX44Concat(&pad->mView, &pad->mTurn, &pad->mView);
    pad->mScreen.x = channel->mWidth / 2;
    pad->mScreen.y = channel->mHeight / 2;
    pad->mScreen.z = 1.0f / channel->mProjection.mRow[0].x;
    pad->mZoom = channel->mZoom;
    pad->mKind = 0;
    pad->mZoomInverse = 1.0f / channel->mZoom;
    at = gTextureArchives;
    for (archives = gTextureArchiveCount; archives > 0; archives--) {
        archive = *at;
        if (!(archive->mFile->mFlags & kTextureFileShared)) {
            item = (Surface**)list->mItems;
            used = -1;
            for (i = list->mCount; i > 0; i--, item++) {
                Surface* surface = *item;

                if (!(surface->mFlags & notIn) && surface->mArchive == (s32)archive->mName && (surface->mGroups & gShownGroups)) {
                    if (used == -1) {
                        used = archive->mName;
                        archive->x348 = 1;
                    }
                    SurfaceDraw(channel, surface);
                }
            }
        }
        at++;
    }
}

Surface* SurfaceNew(u32 flags, s32 quads, s32 points) {
    s32 pointSize = points * (2 * sizeof(SurfacePoint));
    Surface* surface;
    SurfacePoint* first;
    s32 size;

    size = (quads * sizeof(SurfaceQuad) + sizeof(Surface)) + pointSize;
    surface = GV_AllocMemory(size);
    if (surface == NULL) {
        return NULL;
    }
    MemClear(surface, size);
    surface->mFlags = flags | 0xC;
    surface->mPointCount = points;
    surface->mQuadCount = quads;
    surface->mArchive = 0;
    surface->mDetail = 4096.0f;
    surface->mDetailBits = 12;
    PSMTX44Identity(&surface->mMatrix);
    surface->x44_ = &gDefaultLight;
    surface->mTexMatrix = kIdentity;
    first = (SurfacePoint*)(surface + 1);
    surface->mPoints[0] = first;
    surface->mPoints[1] = first + points;
    surface->mQuads = (SurfaceQuad*)((u8*)first + pointSize);
    surface->mAlpha = 32;
    surface->mAlphaMore = 128;
    return surface;
}

void SurfaceFree(Surface* surface) {
    MemoryFreeLater(surface);
}

/* The quads' and the whole one's. A quad's reaches twice as far from its middle as its corners do, for the curves. */
void SurfaceFindBoxes(Surface* surface) {
    static const Vec4 kLeast = {3.40282002e+38f, 3.40282002e+38f, 3.40282002e+38f, 1.0f};
    static const Vec4 kMost = {-3.40282002e+38f, -3.40282002e+38f, -3.40282002e+38f, 1.0f};
    Vec4 quadMost, quadLeast, middle;
    SurfaceQuad* quad = surface->mQuads;
    SurfacePoint* points = surface->mPoints[surface->mSet];
    Vec4 most = kMost;
    Vec4 least = kLeast;
    s32 i, k;

    for (i = surface->mQuadCount; i > 0; i--) {
        quadMost = kMost;
        quadLeast = kLeast;
        middle = lbl_7F493220;
        for (k = 0; k < 4; k++) {
            SurfacePoint* point = &points[quad->mPoints[k]];

            quadMost.x = MAX(quadMost.x, point->mPlace.x);
            quadMost.y = MAX(quadMost.y, point->mPlace.y);
            quadMost.z = MAX(quadMost.z, point->mPlace.z);
            quadLeast.x = MIN(quadLeast.x, point->mPlace.x);
            quadLeast.y = MIN(quadLeast.y, point->mPlace.y);
            quadLeast.z = MIN(quadLeast.z, point->mPlace.z);
            middle.x += point->mPlace.x;
            middle.y += point->mPlace.y;
            middle.z += point->mPlace.z;
        }
        middle.x *= 0.25f;
        middle.y *= 0.25f;
        middle.z *= 0.25f;
        quadMost.x = quadMost.x + (quadMost.x - middle.x);
        quadMost.y = quadMost.y + (quadMost.y - middle.y);
        quadMost.z = quadMost.z + (quadMost.z - middle.z);
        quadLeast.x = quadLeast.x + (quadLeast.x - middle.x);
        quadLeast.y = quadLeast.y + (quadLeast.y - middle.y);
        quadLeast.z = quadLeast.z + (quadLeast.z - middle.z);
        most.x = MAX(most.x, quadMost.x);
        most.y = MAX(most.y, quadMost.y);
        most.z = MAX(most.z, quadMost.z);
        least.x = MIN(least.x, quadLeast.x);
        least.y = MIN(least.y, quadLeast.y);
        least.z = MIN(least.z, quadLeast.z);
        quad->mBox.mMost = quadMost;
        quad->mBox.mLeast = quadLeast;
        quad++;
    }
    surface->mBox.mMost = most;
    surface->mBox.mLeast = least;
}

void SurfaceSetDetail(Surface* surface, s32 bits) {
    surface->mDetail = 1 << bits;
    surface->mDetailBits = bits;
}
