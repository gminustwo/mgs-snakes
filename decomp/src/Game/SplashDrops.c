#include "Engine/Actor.h"
#include "Engine/Channel.h"
#include "Engine/Prim.h"
#include "Engine/Texture.h"
#include "Game/Situation.h"
#include "Game/Status.h"
#include "Game/WaterSplash.h"
#include "Runtime/String.h"
#include "Sdk/MTX.h"

/* Nearly the same as Game/SplashBurst.c: a splash is one picture and slows down on the water, and the actor ends once nothing is seen any
   more, unless the game's status has the bit 0x10000000. */

enum {
    kDrops = 1024,
    kQuads = 1,                     /* of a drop */
    kCorners = 4,
    kPieces = 64, kPiecePoints = 64,
    kMost = 15                      /* new ones in a frame */
};

typedef struct SplashDrops {
    Actor mActor;                   /* 0x00000 */
    s32 mName;                      /* 0x00030  always 1 */
    s32 mMap;                       /* 0x00034  the same (both names are a guess) */
    s32 mNext;                      /* 0x00038  the drop that is used next */
    Vec4 mSpeeds[kDrops * kQuads * kCorners];               /* 0x3C  the first one's w: above 0: it is seen */
    u8 x1003c_[0x10];
    Prim* mPrim;                    /* 0x1004C */
} SplashDrops;
CHECK_OFFSETOF(SplashDrops, mPrim, 0x1004C);
CHECK_SIZEOF(SplashDrops, 0x10050);

static SplashDrops* sDrops;
static s32 sNewCount;               /* in this frame */

static void SplashDropsUpdate(SplashDrops* self) {
    Vec4* speeds;
    Vec4* points;
    Vec4* lastPoints;
    PrimVertex* vertices;
    PrimVertex* lastVertices;
    s32 i;
    s32 isSeen;
    Prim* prim;
    s32 k;

    sNewCount = 0;
    prim = self->mPrim;
    PrimUseTexture(prim, gTextureSet);
    prim->mBuffer ^= 1;
    points = prim->mPoints[prim->mBuffer];
    lastPoints = prim->mPoints[1 - prim->mBuffer];
    vertices = prim->mVertices[prim->mBuffer];
    lastVertices = prim->mVertices[1 - prim->mBuffer];
    speeds = self->mSpeeds;
    isSeen = 0;
    for (i = 0; i < kDrops; i++) {
        if (speeds->w > 0.0f) {
            isSeen = 1;
            memcpy(points, lastPoints, kQuads * kCorners * sizeof(Vec4));
            for (k = 0; k < kQuads; k++) {
                s32 isDown;

                /* As in Game/SplashBurst.c: the sum should go to the points, and the drop stays where it is. */
                PSVECAdd(&points[0], &points[0], &speeds[0]);
                speeds[0].y += kGravity;
                PSVECAdd(&points[1], &points[1], &speeds[1]);
                speeds[1].y += kGravity;
                PSVECAdd(&points[2], &points[2], &speeds[2]);
                speeds[2].y += kGravity;
                PSVECAdd(&points[3], &points[3], &speeds[3]);
                speeds[3].y += kGravity;
                isDown = 0;
                if (points[0].y <= lbl_80556DEC) {
                    points[0].y = lbl_80556DEC;
                    isDown = 1;
                }
                if (points[1].y <= lbl_80556DEC) {
                    points[1].y = lbl_80556DEC;
                    isDown = 1;
                }
                if (points[2].y <= lbl_80556DEC) {
                    points[2].y = lbl_80556DEC;
                    isDown = 1;
                }
                if (points[3].y <= lbl_80556DEC) {
                    points[3].y = lbl_80556DEC;
                    isDown = 1;
                }
                if (isDown) {
                    if (lastVertices->a < 8) {
                        vertices[0].a = 0;
                        vertices[1].a = 0;
                        vertices[2].a = 0;
                        vertices[3].a = 0;
                        vertices += 4;
                        lastVertices += 4;
                        speeds->w = -1.0f;
                    } else {
                        u8 alpha = lastVertices->a - 8;

                        vertices[0].a = alpha;
                        vertices[1].a = alpha;
                        vertices[2].a = alpha;
                        vertices[3].a = alpha;
                        vertices += 4;
                        lastVertices += 4;
                    }
                    PSVEC4Scale(&speeds[0], &speeds[0], 0.95f);
                    PSVEC4Scale(&speeds[1], &speeds[1], 0.95f);
                    PSVEC4Scale(&speeds[2], &speeds[2], 0.95f);
                    PSVEC4Scale(&speeds[3], &speeds[3], 0.95f);
                    speeds += 4;
                } else {
                    if (lastVertices->a < 4) {
                        vertices[0].a = 0;
                        vertices[1].a = 0;
                        vertices[2].a = 0;
                        vertices[3].a = 0;
                        vertices += 4;
                        lastVertices += 4;
                        speeds->w = -1.0f;
                    } else {
                        u8 alpha = lastVertices->a - 4;

                        vertices[0].a = alpha;
                        vertices[1].a = alpha;
                        vertices[2].a = alpha;
                        vertices[3].a = alpha;
                        vertices += 4;
                        lastVertices += 4;
                    }
                    speeds += 4;
                }
            }
            points += 4;
            lastPoints += 4;
        } else {
            for (k = 0; k < kQuads; k++) {
                points[1] = points[0];
                points[2] = points[1];
                points[3] = points[2];
                points += 4;
            }
            vertices += 4;
            lastVertices += 4;
            lastPoints += 4;
            speeds += 4;
        }
    }
    if (!isSeen && !GameStatus(0x10000000)) {
        ActorEnd(self);
    }
}

/* A new one. way: its height, too. It is only seen if something sets its alpha: here it is 0. */
static void SplashDropsAdd(SplashDrops* self, Vec4* at, Vec4* way) {
    f32 x2;
    Vec4* point;
    f32 z2;
    Vec4* speed;
    s32 first, k;
    f32 x1, y1, z1, y2;
    PrimVertex* vertex;

    first = self->mNext * (kQuads * kCorners);
    speed = self->mSpeeds;
    speed += first;
    point = self->mPrim->mPoints[self->mPrim->mBuffer];
    point += first;
    vertex = self->mPrim->mVertices[self->mPrim->mBuffer];
    vertex += first;
    x2 = 0.25f * way->z;
    z2 = 0.25f * way->x;
    for (k = 0; k < kQuads; k++) {
        speed->x = x1 = way->x - x2;
        speed->y = y1 = way->y;
        speed->z = z1 = way->z + z2;
        speed->w = 64.0f;
        PSVEC4Add(at, speed++, point++);
        speed->x = x2 = way->x + x2;
        speed->y = y2 = way->y;
        speed->z = z2 = way->z - z2;
        PSVEC4Add(at, speed++, point++);
        speed->x = 0.75f * x1;
        speed->y = 0.75f * y1;
        speed->z = 0.75f * z1;
        PSVEC4Add(at, speed++, point++);
        speed->x = 0.75f * x2;
        speed->y = 0.75f * y2;
        speed->z = 0.75f * z2;
        PSVEC4Add(at, speed++, point++);
        vertex[0].a = 0;
        vertex[1].a = 0;
        vertex[2].a = 0;
        vertex[3].a = 0;
        vertex += 4;
    }
    self->mNext++;
    self->mNext = self->mNext < kDrops ? self->mNext : 0;
}

s32 SplashDropAt(Vec4* at, Vec4* way) {
    if (sDrops == NULL) {
        if (GameStatus(0x10000000)) {
            return 0;
        }
        NewSplashDrops(1, 1);
        if (sDrops == NULL) {
            return 0;
        }
    }
    if (sNewCount >= kMost) {
        return 0;
    }
    sNewCount++;
    SplashDropsAdd(sDrops, at, way);
    return 1;
}

static void SplashDropsEnd(SplashDrops* self) {
    self->mPrim = fn_7F1C6BB4(self->mPrim);
    sNewCount = 0;
    sDrops = NULL;
}

#define SET(n, field, value) vertices2[n].field = vertices[n].field = value     /* in both buffers */

#define CORNER(n, tu, tv, flags) \
    SET(n, u, tu);               \
    SET(n, v, tv);               \
    SET(n, q, 0x1000);           \
    SET(n, mFlags, flags);       \
    SET(n, r, 0x80);             \
    SET(n, g, 0x80);             \
    SET(n, b, 0x80);             \
    SET(n, a, 0)

static void SplashDropsMakePrim(SplashDrops* self, Prim* prim, Texture* texture) {
    Vec4* points; Vec4* points2; PrimVertex* vertices; PrimVertex* vertices2;
    s32 i, k;

    PrimSetTexture(prim, texture);
    prim->mAlpha = 0x48;
    points = prim->mPoints[0];
    points2 = prim->mPoints[1];
    vertices = prim->mVertices[0];
    vertices2 = prim->mVertices[1];
    for (i = 0; i < kDrops; i++) {
        for (k = 0; k < kQuads; k++) {
            points[0] = lbl_7F493220;
            points[1] = lbl_7F493220;
            points[2] = lbl_7F493220;
            points[3] = lbl_7F493220;
            points += 4;
            points2[0] = lbl_7F493220;
            points2[1] = lbl_7F493220;
            points2[2] = lbl_7F493220;
            points2[3] = lbl_7F493220;
            points2 += 4;
            CORNER(0, 0, 0, 0x8FFF);
            CORNER(1, 0x1000, 0, 0x8FFF);
            CORNER(2, 0, 0x1000, 0xFFF);
            CORNER(3, 0x1000, 0x1000, 0xFFF);
            vertices += 4;
            vertices2 += 4;
        }
    }
}

static s32 SplashDropsInit(SplashDrops* self) {
    Texture* texture = TextureFind(0x85FFA1);           /* "splash07_alp" (found by its hash) */
    Prim* prim = self->mPrim = PrimNew(kPrimStrip | kPrimTextured | kPrimBlended | 0x10000, kPieces, kPiecePoints, 0);

    if (prim == NULL) {
        return -1;
    }
    SplashDropsMakePrim(self, prim, texture);
    self->mNext = 0;
    return 0;
}

void* NewSplashDrops(s32 name, s32 map) {
    SplashDrops* self = ActorNew(4, kActorNoLowMemory, sizeof(SplashDrops), 0);

    if (self != NULL) {
        ActorSetFuncs(self, (ActorFunc)SplashDropsUpdate, (ActorFunc)SplashDropsEnd);
        self->mActor.mFlags |= 0x80;
        self->mActor.mSibling = NULL;
        self->mActor.mOwner = NULL;
        self->mActor.mChild = NULL;
        self->mActor.mMessage = ActorDefaultMessage;
        self->mName = name;
        self->mMap = map;
        if (SplashDropsInit(self) < 0) {
            ActorEnd(self);
            return NULL;
        }
        sDrops = self;
    }
    return self;
}
