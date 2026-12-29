#include "Engine/Actor.h"
#include "Engine/Channel.h"
#include "Engine/Prim.h"
#include "Engine/Texture.h"
#include "Engine/Transform.h"
#include "Engine/Vector.h"
#include "Game/Situation.h"
#include "Game/WaterSplash.h"
#include "Runtime/String.h"
#include "Sdk/MTX.h"

/* Water that splashes up where something hits its surface: two pictures of a splash each time. One actor draws them all. Game/SplashDrops.c
   is nearly the same. */

#define PI 3.1415937f                       /* the game's */

enum {
    kSplashes = 512,
    kQuads = 2,                     /* of a splash */
    kCorners = 4,
    kPieces = 64, kPiecePoints = 64,
    kMost = 16                      /* new ones in a frame */
};

typedef struct SplashBurst {
    Actor mActor;                   /* 0x00000 */
    s32 mName;                      /* 0x00030  always 1 */
    s32 mMap;                       /* 0x00034  the same (both names are a guess) */
    s32 mNext;                      /* 0x00038  the splash that is used next */
    Vec4 mSpeeds[kSplashes * kQuads * kCorners];    /* 0x3C  w: 1: it is seen, -1: not any more */
    Prim* mPrim;                    /* 0x1003C */
    f32 mGround;                    /* 0x10040  how high the water stands */
} SplashBurst;
CHECK_OFFSETOF(SplashBurst, mPrim, 0x1003C);
CHECK_SIZEOF(SplashBurst, 0x10044);

static s32 sIsOn = 1;               /* 0: it ends (nothing here sets it to 0) */
static SplashBurst* sBurst;
static s32 sNewCount;               /* in this frame */

static void SplashBurstUpdate(SplashBurst* self) {
    Vec4* speeds;
    Vec4* points;
    Vec4* lastPoints;
    PrimVertex* vertices;
    PrimVertex* lastVertices;
    s32 i;
    Prim* prim;
    Vec4* point;
    s32 k;

    if (sIsOn == 0) {
        sIsOn = 1;
        ActorEnd(self);
        self->mPrim->mFlags |= 0x3000;
        return;
    }
    self->mPrim->mFlags &= ~0x3000;
    sNewCount = 0;
    prim = self->mPrim;
    PrimUseTexture(prim, gTextureSet);
    prim->mBuffer ^= 1;
    points = prim->mPoints[prim->mBuffer];
    lastPoints = prim->mPoints[1 - prim->mBuffer];
    vertices = prim->mVertices[prim->mBuffer];
    lastVertices = prim->mVertices[1 - prim->mBuffer];
    speeds = self->mSpeeds;
    for (i = 0; i < kSplashes; i++) {
        if (speeds->w > 0.0f) {
            memcpy(points, lastPoints, kQuads * kCorners * sizeof(Vec4));
            point = points;
            for (k = 0; k < kQuads; k++) {
                if (lastVertices->a < 7) {
                    vertices[0].a = 0;
                    vertices[1].a = 0;
                    vertices[2].a = 0;
                    vertices += 3;
                    vertices->a = 0;
                    vertices++;
                    lastVertices += 4;
                    speeds->w = -1.0f;
                } else {
                    u8 alpha = lastVertices->a - 7;

                    vertices[0].a = alpha;
                    vertices[1].a = alpha;
                    vertices[2].a = alpha;
                    vertices[3].a = alpha;
                    vertices += 4;
                    lastVertices += 4;
                }
                /* The sum should go to the points: the arguments are in the PlayStation 2's order. So the splash stays where it is. */
                PSVECAdd(&point[0], &point[0], &speeds[0]);
                speeds[0].y += kGravity;
                PSVECAdd(&point[1], &point[2], &speeds[1]);
                speeds[1].y += kGravity;
                PSVECAdd(&point[2], &point[2], &speeds[2]);
                speeds[2].y += kGravity;
                PSVECAdd(&point[3], &point[3], &speeds[3]);
                speeds[3].y += kGravity;
                if (point[0].y <= self->mGround) {
                    point[0].y = self->mGround;
                }
                if (point[1].y <= self->mGround) {
                    point[1].y = self->mGround;
                }
                if (point[2].y <= self->mGround) {
                    point[2].y = self->mGround;
                }
                if (point[3].y <= self->mGround) {
                    point[3].y = self->mGround;
                }
                point += 4;
                speeds += 4;
            }
            points += 8;
            lastPoints += 8;
        } else {
            for (k = 0; k < kQuads; k++) {
                points[1] = points[0];
                points[2] = points[1];
                points[3] = points[2];
                points += 4;
            }
            vertices += 8;
            lastVertices += 8;
            lastPoints += 8;
            speeds += 8;
        }
    }
}

/* A new one. angles: where it goes; size: its height. */
static void SplashBurstAdd(SplashBurst* self, Vec4* at, Angles* angles, f32 size) {
    Vec4* point;
    PrimVertex* vertex;
    Vec4* speed;
    s32 i;
    s32 first;
    Vec4 corners[4];
    Angles turn;
    f32 width;
    f32 length;

    first = self->mNext * (kQuads * kCorners);
    speed = self->mSpeeds;
    speed += first;
    point = self->mPrim->mPoints[self->mPrim->mBuffer];
    point += first;
    vertex = self->mPrim->mVertices[self->mPrim->mBuffer];
    vertex += first;
    turn.x = angles->x;
    turn.y = angles->y;
    for (i = 0; i < kQuads; i++) {
        length = size * (0.9f * Random01() + 0.1f);
        corners[0].x = 0.0f;
        corners[0].y = 0.0f;
        corners[0].z = length;
        width = length * (0.1f * Random01() + 0.1f);
        length *= 0.5f;
        corners[1].x = width;
        corners[1].y = 0.0f;
        corners[1].z = length;
        corners[2].x = -width;
        corners[2].y = 0.0f;
        corners[2].z = length;
        corners[3].x = 0.0f;
        corners[3].y = 0.0f;
        corners[3].z = 0.5f * length;
        turn.z = Random() >> 8 & 0xFFF;
        TransformMake(&lbl_7F493220, &turn);
        TransformDirections(corners, speed, 4);
        speed->w = 1.0f;
        PSVEC4Add(at, &speed[0], &point[0]);
        PSVEC4Add(at, &speed[1], &point[1]);
        PSVEC4Add(at, &speed[2], &point[2]);
        PSVEC4Add(at, &speed[3], &point[3]);
        vertex[0].a = 0xE0;
        vertex[1].a = 0xE0;
        vertex[2].a = 0xE0;
        vertex[3].a = 0xE0;
        vertex += 4;
        point += 4;
        speed += 4;
    }
    self->mNext++;
    self->mNext = self->mNext < kSplashes ? self->mNext : 0;
}

s32 SplashBurstAt(Vec4* at, Vec4* way) {
    SplashBurst* self;
    Vec4 ahead;
    Angles angles, turn;
    f32 angle;

    if (sNewCount++ >= kMost) {
        return 0;
    }
    if (sBurst == NULL) {
        NewSplashBurst(1, 1);
        if (sBurst == NULL) {
            return 0;
        }
    }
    self = sBurst;
    self->mGround = fn_7F0224C0(at->x);
    angle = Atan2F(way->x, way->z);
    angles.y = (s32)(0.5f + 2048.0f * angle / PI) & 0xFFF;
    turn.x = 0;
    turn.y = -angles.y;
    turn.z = 0;
    TransformMake(&lbl_7F493220, &turn);
    TransformPoints(way, &ahead, 1);
    angle = -Atan2F(ahead.y, ahead.z);
    angles.x = (s32)(0.5f + 2048.0f * angle / PI) & 0xFFF;
    angles.z = 0;
    SplashBurstAdd(self, at, &angles, VecLength(way));
    return 1;
}

static void SplashBurstEnd(SplashBurst* self) {
    self->mPrim = fn_7F1C6BB4(self->mPrim);
    sNewCount = 0;
    sBurst = NULL;
}

#define CORNER(n, tu, tv, flags) \
    vertex[n].u = tu;          \
    vertex[n].v = tv;          \
    vertex[n].q = 0x1000;      \
    vertex[n].mFlags = flags;  \
    vertex[n].r = 0xFF;        \
    vertex[n].g = 0xFF;        \
    vertex[n].b = 0xFF;        \
    vertex[n].a = 0

static void SplashBurstMakePrim(SplashBurst* self, Prim* prim, Texture* texture) {
    Vec4* points; Vec4* points2; PrimVertex* vertices; PrimVertex* vertices2;
    s32 i;

    PrimSetTexture(prim, texture);
    prim->mAlpha = 0x48;
    points = prim->mPoints[0];
    points2 = prim->mPoints[1];
    vertices = prim->mVertices[0];
    vertices2 = prim->mVertices[1];
    for (i = 0; i < 16; i++) {
        Vec4* point = points;
        PrimVertex* vertex = vertices;
        s32 k;

        for (k = 0; k < 64; k++) {
            point[0] = lbl_7F493220;
            point[1] = lbl_7F493220;
            point[2] = lbl_7F493220;
            point[3] = lbl_7F493220;
            point += 4;
            CORNER(0, 0, 0, 0x8FFF);
            CORNER(1, 0x1000, 0, 0x8FFF);
            CORNER(2, 0, 0x1000, 0xFFF);
            CORNER(3, 0x1000, 0x1000, 0xFFF);
            vertex += 4;
        }
        memcpy(points2, points, 256 * sizeof(Vec4));
        memcpy(vertices2, vertices, 256 * sizeof(PrimVertex));
        points += 256;
        points2 += 256;
        vertices += 256;
        vertices2 += 256;
    }
}

static s32 SplashBurstInit(SplashBurst* self) {
    Texture* texture = TextureFind(0x85FFA1);           /* "splash07_alp" (found by its hash) */
    Prim* prim = self->mPrim = PrimNew(kPrimStrip | kPrimTextured | kPrimBlended | 0x10000, kPieces, kPiecePoints, 0);

    if (prim == NULL) {
        return -1;
    }
    SplashBurstMakePrim(self, prim, texture);
    self->mNext = 0;
    return 0;
}

void* NewSplashBurst(s32 name, s32 map) {
    SplashBurst* self = ActorNew(6, kActorNoLowMemory, sizeof(SplashBurst), 0);

    if (self != NULL) {
        ActorSetFuncs(self, (ActorFunc)SplashBurstUpdate, (ActorFunc)SplashBurstEnd);
        self->mActor.mFlags |= 0x80;
        self->mActor.mSibling = NULL;
        self->mActor.mOwner = NULL;
        self->mActor.mChild = NULL;
        self->mActor.mMessage = ActorDefaultMessage;
        self->mName = name;
        self->mMap = map;
        if (SplashBurstInit(self) < 0) {
            ActorEnd(self);
            return NULL;
        }
        sBurst = self;
        self->mGround = lbl_80556DEC;
    }
    return self;
}
