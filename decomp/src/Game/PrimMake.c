#include "Engine/Math.h"
#include "Game/PrimMake.h"

/* Makes prims that are ready but for their points. */

static void PrimFillSprites(Prim* prim, s32 count, u32 color, f32 size, Texture* texture) {
    PrimSprite* sprite0 = prim->mVertices[0];
    PrimSprite* sprite1 = prim->mVertices[1];
    Vec4* point0 = prim->mPoints[0];
    Vec4* point1 = prim->mPoints[1];
    u8 r = color;
    u8 g = color >> 8;
    u8 b = color >> 16;
    u32 a = color >> 24;

    while (--count >= 0) {
        sprite0->u0 = sprite1->u0 = 0;
        sprite0->v0 = sprite1->v0 = 0;
        sprite0->u1 = sprite1->u1 = 0x1000;
        sprite0->v1 = sprite1->v1 = 0x1000;
        sprite0->mWidth = sprite1->mWidth = sprite0->mHeight = sprite1->mHeight = size;
        sprite0->r = sprite1->r = r;
        sprite0->g = sprite1->g = g;
        sprite0->b = sprite1->b = b;
        sprite0->a = sprite1->a = a;
        sprite0++;
        sprite1++;
        *point0++ = lbl_7F493220;
        *point1++ = lbl_7F493220;
    }
}

Prim* fn_7F33B934(s32 count, s32 texture, u64 alpha, f32 size, u32 color) {
    Prim* prim = PrimNew(0xA0004, count, 1, 0);
    Texture* found;

    if (prim == NULL) {
        return NULL;
    }
    found = TextureFind(texture);
    PrimSetTexture(prim, found);
    if (alpha != 0) {
        prim->mAlpha = alpha;
    }
    PrimFillSprites(prim, count, color, size, found);
    return prim;
}

#define ALL_FOUR(field, value) \
    vertex0[0].field = vertex0[1].field = vertex0[2].field = vertex0[3].field = \
        vertex1[0].field = vertex1[1].field = vertex1[2].field = vertex1[3].field = value
#define PAIR(field, i, k, value) vertex0[i].field = vertex0[k].field = vertex1[i].field = vertex1[k].field = value

static void PrimFillSquares(Prim* prim, s32 count, u32 color, Texture* texture) {
    PrimVertex* vertex0 = prim->mVertices[0];
    PrimVertex* vertex1 = prim->mVertices[1];
    Vec4* point0 = prim->mPoints[0];
    Vec4* point1 = prim->mPoints[1];
    u8 r = color;
    u8 g = color >> 8;
    u8 b = color >> 16;
    u8 a = color >> 24;

    while (--count >= 0) {
        if (texture != NULL) {
            PAIR(u, 0, 2, 0);
            PAIR(u, 1, 3, 0x1000);
            PAIR(v, 0, 1, 0);
            PAIR(v, 2, 3, 0x1000);
        }
        ALL_FOUR(q, 0x1000);
        PAIR(mFlags, 0, 1, 0x8FFF);
        PAIR(mFlags, 2, 3, 0xFFF);
        ALL_FOUR(r, r);
        ALL_FOUR(g, g);
        ALL_FOUR(b, b);
        ALL_FOUR(a, a);
        point0[0] = lbl_7F493220;
        point1[0] = lbl_7F493220;
        point0[1] = lbl_7F493220;
        point1[1] = lbl_7F493220;
        point0[2] = lbl_7F493220;
        point1[2] = lbl_7F493220;
        point0[3] = lbl_7F493220;
        point1[3] = lbl_7F493220;
        vertex0 += 4;
        vertex1 += 4;
        point0 += 4;
        point1 += 4;
    }
}

Prim* fn_7F33BE50(s32 count, s32 kind, s32 texture, u64 alpha, u32 color) {
    Prim* prim;
    Texture* found;

    if (texture != 0) {
        found = TextureFind(texture);
    } else {
        found = NULL;
    }
    if (found != NULL) {
        kind |= 0x20000;
    }
    prim = PrimNew(kind, count, 4, 0);
    if (prim == NULL) {
        return NULL;
    }
    if (found != NULL) {
        PrimSetTexture(prim, found);
    }
    if (alpha != 0) {
        prim->mAlpha = alpha;
    }
    PrimFillSquares(prim, count, color, found);
    return prim;
}

Prim* fn_7F33BF18(s32 count, s32 texture, u64 alpha, u32 color) {
    return fn_7F33BE50(count, 0x90002, texture, alpha, color);
}
