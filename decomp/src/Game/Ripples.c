#include "Engine/Actor.h"
#include "Engine/Prim.h"
#include "Engine/Texture.h"
#include "Game/Ripples.h"
#include "Game/Situation.h"
#include "Game/Status.h"
#include "Runtime/String.h"

enum {
    kStrips = 32,
    kStripRipples = 16,             /* a strip has 64 points, */
    kRippleCorners = 4,
    kRipples = kStrips * kStripRipples,
    /* and both are copied and moved in four portions */
    kPortions = 4,
    kPortion = kRipples / kPortions
};

typedef struct Ripples {
    Actor mActor;                   /* 0x00 */
    s32 x30_, x34_;                 /* 0x30  as they were given */
    s32 mNext;                      /* 0x38  the ripple that begins next */
    Prim* mPrim;                    /* 0x3C */
    Prim* mDarker;                  /* 0x40  the same, 5 mm beside it, and taken from the picture behind (a guess) */
} Ripples;
CHECK_SIZEOF(Ripples, 0x44);

static Ripples* sRipples;           /* 8057EF68 */

static void RipplesUpdate(Ripples* self) {
    s32 buffer;
    Prim* prim = self->mPrim;
    Prim* darker = self->mDarker;

    PrimUseTexture(prim, gTextureSet);
    PrimUseTexture(darker, gTextureSet);
    prim->mBuffer ^= 1;
    darker->mBuffer ^= 1;
    buffer = prim->mBuffer;
    if (gPause) {
        Vec4* points;
        Vec4* from;
        PrimVertex* vertices;
        PrimVertex* fromVertices;
        s32 i;

        points = prim->mPoints[buffer];
        from = prim->mPoints[1 - buffer];
        vertices = prim->mVertices[buffer];
        fromVertices = prim->mVertices[1 - buffer];
        for (i = 0; i < kPortions; i++) {
            memcpy(points, from, sizeof(Vec4) * kPortion * kRippleCorners);
            memcpy(vertices, fromVertices, sizeof(PrimVertex) * kPortion * kRippleCorners);
            points += kPortion * kRippleCorners;
            from += kPortion * kRippleCorners;
            vertices += kPortion * kRippleCorners;
            fromVertices += kPortion * kRippleCorners;
        }
        points = darker->mPoints[buffer];
        from = darker->mPoints[1 - buffer];
        vertices = darker->mVertices[buffer];
        fromVertices = darker->mVertices[1 - buffer];
        for (i = 0; i < kPortions; i++) {
            memcpy(points, from, sizeof(Vec4) * kPortion * kRippleCorners);
            memcpy(vertices, fromVertices, sizeof(PrimVertex) * kPortion * kRippleCorners);
            points += kPortion * kRippleCorners;
            from += kPortion * kRippleCorners;
            vertices += kPortion * kRippleCorners;
            fromVertices += kPortion * kRippleCorners;
        }
    } else {
        Vec4* points;
        s32 k;
        PrimVertex* darkerVertices;     /* nobody reads it, but the code comes out the same only with it */
        Vec4* from;
        PrimVertex* vertices;
        s32 isAny = 0;
        PrimVertex* fromVertices;
        s32 i;
        Vec4* point;
        s32 j;
        PrimVertex* vertex;
        Vec4* darkerPoints;
        Vec4* to;
        Vec4* start;

        points = prim->mPoints[buffer];
        darkerPoints = darker->mPoints[buffer];
        from = prim->mPoints[1 - buffer];
        vertices = prim->mVertices[buffer];
        fromVertices = prim->mVertices[1 - buffer];
        darkerVertices = darker->mVertices[buffer];
        for (i = 0; i < kPortions; i++) {
            point = points;
            vertex = vertices;
            for (k = 0; k < kPortion; k++) {
                if (fromVertices->a != 0) {
                    vertex[0].a = fromVertices[0].a - 4;
                    vertex[1].a = fromVertices[1].a - 4;
                    vertex[2].a = fromVertices[2].a - 4;
                    vertex[3].a = fromVertices[3].a - 4;
                    fromVertices += kRippleCorners;
                    vertex += kRippleCorners;
                    point[0].x = 5.0f + from[0].x;
                    point[0].y = lbl_80556DEC;
                    point[0].z = from[0].z;
                    point[1].x = from[1].x;
                    point[1].z = 5.0f + from[1].z;
                    point[1].y = lbl_80556DEC;
                    point[2].z = from[2].z - 5.0f;
                    point[2].y = lbl_80556DEC;
                    point[2].x = from[2].x;
                    point[3].x = from[3].x - 5.0f;
                    point[3].y = lbl_80556DEC;
                    point[3].z = from[3].z;
                    from += kRippleCorners;
                    point += kRippleCorners;
                    isAny = 1;
                } else {
                    *point++ = *from++;
                    *point++ = *from++;
                    *point++ = *from++;
                    *point++ = *from++;
                    *vertex++ = *fromVertices++;
                    *vertex++ = *fromVertices++;
                    *vertex++ = *fromVertices++;
                    *vertex++ = *fromVertices++;
                }
            }
            start = points;
            to = darkerPoints;
            for (j = 0; j < kPortion; j++) {
                to[0] = start[0];
                to[0].x = 5.0f + start[0].x;
                to[1] = start[1];
                to[1].x = 5.0f + start[1].x;
                to[2] = start[2];
                to[2].x = 5.0f + start[2].x;
                to[3] = start[3];
                to[3].x = 5.0f + start[3].x;
                start += kRippleCorners;
                to += kRippleCorners;
            }
            points += kPortion * kRippleCorners;
            darkerVertices += kPortion * kRippleCorners;
            darkerPoints += kPortion * kRippleCorners;
            vertices += kPortion * kRippleCorners;
        }
        memcpy(darker->mVertices[buffer], prim->mVertices[buffer], sizeof(PrimVertex) * kRipples * kRippleCorners);
        if (!isAny && !GameStatus(0x10000000)) {
            ActorEnd(self);
        }
    }
}

s32 RippleAdd(Vec4* at) {
    Ripples* self;
    Prim* prim;
    Vec4 place;
    Vec4* points;
    PrimVertex* vertices;
    s32 first;

    if (sRipples == NULL) {
        if (GameStatus(0x10000000)) {
            return 0;
        }
        NewRipples(1, 1);
        if (sRipples == NULL) {
            return 0;
        }
    }
    self = sRipples;
    prim = self->mPrim;
    points = prim->mPoints[prim->mBuffer];
    vertices = prim->mVertices[prim->mBuffer];
    first = self->mNext * 4;
    points += first;
    vertices += first;
    vertices[0].a = 0x80;
    vertices[1].a = 0x80;
    vertices[2].a = 0x80;
    vertices[3].a = 0x80;
    place.x = at->x;
    place.y = lbl_80556DEC;
    place.z = at->z;
    points[0] = place;
    points[1] = place;
    points[2] = place;
    points[3] = place;
    self->mNext++;
    self->mNext = self->mNext < kRipples ? self->mNext : 0;
    return 1;
}

static void RipplesEnd(Ripples* self) {
    self->mPrim = fn_7F1C6BB4(self->mPrim);
    self->mDarker = fn_7F1C6BB4(self->mDarker);
    sRipples = NULL;
}

#define VERTEX(n, tu, tv, flags)                       \
    vertices1[n].u = vertices0[n].u = tu;              \
    vertices1[n].v = vertices0[n].v = tv;              \
    vertices1[n].q = vertices0[n].q = 0x1000;          \
    vertices1[n].mFlags = vertices0[n].mFlags = flags; \
    vertices1[n].r = vertices0[n].r = 0x40;            \
    vertices1[n].g = vertices0[n].g = 0x40;            \
    vertices1[n].b = vertices0[n].b = 0x40;            \
    vertices1[n].a = vertices0[n].a = 0

static void RipplesMakePrim(Ripples* self, Prim* prim, Texture* texture, s32 isDarker) {
    Vec4* points0;
    Vec4* points1;
    PrimVertex* vertices0;
    PrimVertex* vertices1;
    s32 i;

    PrimSetTexture(prim, texture);
    if (isDarker) {
        prim->mPriority = -1000;
        prim->mAlpha = 0x42;
    } else {
        prim->mPriority = 1000;
        prim->mAlpha = 0x48;
    }
    points0 = prim->mPoints[0];
    points1 = prim->mPoints[1];
    vertices0 = prim->mVertices[0];
    vertices1 = prim->mVertices[1];
    for (i = 0; i < kRipples; i++) {
        points0[0] = lbl_7F493220;
        points0[1] = lbl_7F493220;
        points0[2] = lbl_7F493220;
        points0[3] = lbl_7F493220;
        points0 += kRippleCorners;
        points1[0] = lbl_7F493220;
        points1[1] = lbl_7F493220;
        points1[2] = lbl_7F493220;
        points1[3] = lbl_7F493220;
        points1 += kRippleCorners;
        VERTEX(0, 0, 0, 0x8FFF);
        VERTEX(1, 0x1000, 0, 0x8FFF);
        VERTEX(2, 0, 0x1000, 0xFFF);
        VERTEX(3, 0x1000, 0x1000, 0xFFF);
        vertices0 += kRippleCorners;
        vertices1 += kRippleCorners;
    }
}

static s32 RipplesInit(Ripples* self) {
    Texture* texture = TextureFind(0x762C57);
    Prim* prim;

    prim = self->mPrim = PrimNew(0xB0002, kStrips, kStripRipples * kRippleCorners, 0);
    if (prim == NULL) {
        return -1;
    }
    RipplesMakePrim(self, prim, texture, 0);
    prim = self->mDarker = PrimNew(0xB0002, kStrips, kStripRipples * kRippleCorners, 0);
    if (prim == NULL) {
        return -1;
    }
    RipplesMakePrim(self, prim, texture, 1);
    self->mNext = 0;
    return 0;
}

void* NewRipples(s32 x30, s32 x34) {
    Ripples* self = ActorNew(4, kActorNoLowMemory, sizeof(Ripples), 0);

    if (self != NULL) {
        ActorSetFuncs(self, (ActorFunc)RipplesUpdate, (ActorFunc)RipplesEnd);
        self->mActor.mFlags |= 0x80;
        self->mActor.mSibling = NULL;
        self->mActor.mOwner = NULL;
        self->mActor.mChild = NULL;
        self->mActor.mMessage = ActorDefaultMessage;
        self->x30_ = x30;
        self->x34_ = x34;
        if (RipplesInit(self) < 0) {
            ActorEnd(self);
            return NULL;
        }
        sRipples = self;
    }
    return self;
}
