#include "Game/GullDrop.h"
#include "Engine/Actor.h"
#include "Engine/Matrix.h"
#include "Engine/Texture.h"
#include "Engine/Transform.h"
#include "Game/Effects.h"
#include "Game/Map.h"
#include "Game/PrimTools.h"
#include "Game/SoundPlace.h"
#include "Game/Walls.h"
#include "Runtime/String.h"
#include "Sdk/MTX.h"

/* A gull's dropping on the ground (a guess): two round fans of triangles that lie on the floor, the upper one creeps downhill for a
   moment, and both fade. */

enum { kRim = 8, kPoints = kRim * 2 + 2 };

typedef struct GullDropOnGround {
    Actor mActor;                   /* 0x000 */
    s32 mMaps;                      /* 0x030 */
    Vec4 mPlace;                    /* 0x034 */
    Vec4 mSpeed;                    /* 0x044 */
    Vec4 mBounds;                   /* 0x054  least x, least z, greatest x, greatest z */
    Angles mAngles;                 /* 0x064  the floor's */
    s32 mLeft;                      /* 0x06C  frames */
    s32 mLength;                    /* 0x070 */
    f32 mSize;                      /* 0x074 */
    f32 x78_;                       /* 0x078  random, -10 to 40; not used */
    s32 mAlpha;                     /* 0x07C */
    s32 mUnderAlpha;                /* 0x080 */
    s32 mTime;                      /* 0x084  up to 20 */
    Vec4 x88_[kPoints];             /* 0x088  not used */
    Prim* mPrim;                    /* 0x1A8 */
    Vec4 x1ac_[kPoints];            /* 0x1AC */
    Prim* mUnder;                   /* 0x2CC */
} GullDropOnGround;
CHECK_SIZEOF(GullDropOnGround, 0x2D0);

/* the angles of the direction from one point to another */
static void AnglesTo(Vec4* from, Vec4* to, Angles* angles) {
    Vec4 way;
    Angles back;
    f32 angle;

    PSVEC4Subtract(to, from, &way);
    angle = Atan2F(way.x, way.z);
    angles->y = (s32)(0.5f + 2048.0f * angle / 3.1415937f) & 0xFFF;
    back.x = 0;
    back.y = -angles->y;
    back.z = 0;
    TransformMake(&lbl_7F493220, &back);
    TransformPoints(&way, &way, 1);
    angle = -Atan2F(way.y, way.z);
    angles->x = (s32)(0.5f + 2048.0f * angle / 3.1415937f) & 0xFFF;
    angles->z = 0;
}

static void GullDropOnGroundLie(GullDropOnGround* self, ControlWall* floor, Vec4* speed, Angles* angles) {
    Vec4 normal;
    Matrix matrix;
    f32 length;

    normal.x = floor->mNormalX;
    normal.y = floor->mNormalY;
    normal.z = floor->mNormalZ;
    AnglesTo(&lbl_7F493220, &normal, angles);
    TransformMake(&self->mPlace, angles);
    TransformGet2(&matrix);
    if (matrix.mRow[2].x != 0.0f && matrix.mRow[2].z != 0.0f) {
        length = SqrtAbs(matrix.mRow[2].x * matrix.mRow[2].x + matrix.mRow[2].z * matrix.mRow[2].z);
    } else {
        length = 0.0f;
    }
    PSVEC4Scale(&matrix.mRow[1], speed, 10.0f * -length);
}

#define KEEP_IN(point, bounds)               \
    if ((point)->x < (bounds)->x) {          \
        (point)->x = (bounds)->x;            \
    } else if ((point)->x > (bounds)->z) {   \
        (point)->x = (bounds)->z;            \
    }                                        \
    if ((point)->z < (bounds)->y) {          \
        (point)->z = (bounds)->y;            \
    } else if ((point)->z > (bounds)->w) {   \
        (point)->z = (bounds)->w;            \
    }

/* Some of its points go faster than the others. */
static void GullDropOnGroundMove(Prim* prim, Vec4* place, Vec4* speed, Vec4* bounds, Angles* angles, f32 size, s32 alpha) {
    s32 i;
    Vec4* point;
    PrimVertex* vertex;
    Vec4* speedNow = speed;
    Vec4* limits = bounds;
    Vec4* last;
    PrimVertex* lastVertex;
    s32 buffer;
    Vec4 step;

    buffer = prim->mBuffer;
    point = prim->mPoints[buffer];
    vertex = prim->mVertices[buffer];
    buffer = (buffer + 1) % 2;
    last = prim->mPoints[buffer];
    lastVertex = prim->mVertices[buffer];
    for (i = 0; i < kPoints; i++) {
        if (i >= 9 && i < 13) {
            step = *speedNow;
            vertex->a = lastVertex->a;
        } else {
            PSVEC4Scale(speedNow, &step, 0.1f);
            if (vertex->a > 30) {
                vertex->a = lastVertex->a - 1;
            }
        }
        PSVEC4Add(last, &step, point);
        KEEP_IN(point, limits)
        last++;
        point++;
        vertex++;
        lastVertex++;
    }
}

static void GullDropOnGroundKeep(Prim* prim, Vec4* place, Vec4* speed, Vec4* bounds, Angles* angles, f32 size, s32 alpha) {
    Vec4* point = prim->mPoints[prim->mBuffer];
    s32 i;

    for (i = 0; i < kPoints; i++) {
        KEEP_IN(point, bounds)
        point++;
    }
}

static void GullDropOnGroundSetAlpha(Prim* prim, s32 alpha) {
    PrimVertex* vertex = prim->mVertices[prim->mBuffer];
    s32 i;

    for (i = 0; i < kPoints; i++) {
        vertex->a = alpha;
        vertex++;
    }
}

static void GullDropOnGroundUpdate(GullDropOnGround* self) {
    self->mPrim->mHidden &= ~0x3000;
    self->mUnder->mHidden &= ~0x3000;
    self->mPrim->mBuffer ^= 1;
    self->mUnder->mBuffer ^= 1;
    self->mLeft--;
    if (self->mLeft < self->mAlpha) {
        self->mAlpha = self->mLeft;
    }
    if (self->mLeft < self->mUnderAlpha) {
        self->mUnderAlpha = self->mLeft;
    }
    if (self->mLeft == 0) {
        ActorEnd(self);
    }
    if (self->mTime < 20) {
        self->mTime++;
        PSVEC4Add(&self->mPlace, &self->mSpeed, &self->mPlace);
        PSVEC4Scale(&self->mSpeed, &self->mSpeed, 0.9f);
        GullDropOnGroundMove(self->mPrim, &self->mPlace, &self->mSpeed, &self->mBounds, &self->mAngles, self->mSize, self->mAlpha);
        GullDropOnGroundKeep(self->mUnder, &self->mPlace, &self->mSpeed, &self->mBounds, &self->mAngles, self->mSize,
                             self->mUnderAlpha);
    }
    GullDropOnGroundSetAlpha(self->mPrim, self->mAlpha);
    GullDropOnGroundSetAlpha(self->mUnder, self->mUnderAlpha);
}

static void GullDropOnGroundEnd(GullDropOnGround* self) {
    self->mPrim = PrimEnd(self->mPrim);
    self->mUnder = PrimEnd(self->mUnder);
}

static s32 GullDropOnGroundMakePrim(Prim* prim, Texture* texture, u64 alpha, u32 color, Vec4* place, Vec4* points, Angles* angles,
                                    f32 size, f32 scale, s32 priority) {
    u8 a, b, g, r;
    s32 i, k;
    Vec4* point;
    PrimVertex* vertex;
    f32 radius;
    s32 angle;
    f32 s, c;

    prim->mPriority = priority;
    PrimSetTexture(prim, texture);
    prim->mAlpha = alpha;
    r = (color & 0xFF000000) >> 24;
    g = (color & 0xFF0000) >> 16;
    b = (color & 0xFF00) >> 8;
    a = color & 0xFF;
    point = prim->mPoints[0];
    vertex = prim->mVertices[0];
    fn_7F174330(angles->z);
    for (i = 0; i < 1; i++) {
        fn_7F174330((angles->z + i * (rand() % 385 + 128)) & 0xFFF);
        for (k = 0; k < kPoints; k++) {
            angle = k / 2 % kRim * (4096 / kRim);
            s = fn_7F22F6C4(angle);
            c = fn_7F22F6C4(angle + 0x400);
            if (k % 2 == 0) {
                radius = size + rand() % 20;
                point->x = s * radius;
                point->y = c * radius;
                point->z = 0.0f;
                point->w = 1.0f;
                vertex->u = (s32)(2048.0f * s) + 0x800;
                vertex->v = (s32)(2048.0f * c) + 0x800;
            } else {
                point->x = 0.0f;
                point->y = 0.0f;
                point->z = 0.0f;
                point->w = 1.0f;
                vertex->u = 0x800;
                vertex->v = 0x800;
            }
            vertex->q = 0x1000;
            vertex->mFlags = 0xFFF;
            vertex->r = r;
            vertex->g = g;
            vertex->b = b;
            vertex->a = a;
            vertex++;
            point++;
        }
    }
    TransformMake(place, angles);
    TransformPoints(prim->mPoints[0], prim->mPoints[0], kPoints);
    memcpy(prim->mPoints[1], prim->mPoints[0], kPoints * sizeof(Vec4));
    memcpy(prim->mVertices[1], prim->mVertices[0], kPoints * sizeof(PrimVertex));
    return 1;
}

/* the lower one: a more ragged rim, turned at random */
static s32 GullDropOnGroundMakeUnder(Prim* prim, Texture* texture, u64 alpha, u32 color, Vec4* place, Vec4* points, Angles* angles,
                                     f32 size, f32 scale, s32 priority) {
    u8 a, b, g, r;
    s32 i, k;
    Vec4* point;
    PrimVertex* vertex;
    f32 radius;
    s32 angle;
    f32 s, c;
    Angles turn;

    prim->mPriority = priority;
    PrimSetTexture(prim, texture);
    prim->mAlpha = alpha;
    r = (color & 0xFF000000) >> 24;
    g = (color & 0xFF0000) >> 16;
    b = (color & 0xFF00) >> 8;
    a = color & 0xFF;
    point = prim->mPoints[0];
    vertex = prim->mVertices[0];
    for (i = 0; i < 1; i++) {
        fn_7F174330((angles->z + i * (rand() % 385 + 128)) & 0xFFF);
        for (k = 0; k < kPoints; k++) {
            angle = k / 2 % kRim * 4096 / kRim;
            s = fn_7F22F6C4(angle);
            c = fn_7F22F6C4(angle + 0x400);
            if (k % 2 == 0) {
                radius = size + rand() % 20 * 3;
                point->x = s * radius;
                point->y = c * radius;
                point->z = 0.0f;
                point->w = 1.0f;
                vertex->u = 4096.0f * (0.5f * s + 0.5f);
                vertex->v = 4096.0f * (0.5f * c + 0.5f);
            } else {
                point->x = 0.0f;
                point->y = 0.0f;
                point->z = 0.0f;
                point->w = 1.0f;
                vertex->u = 0x800;
                vertex->v = 0x800;
            }
            vertex->q = 0x1000;
            vertex->mFlags = 0xFFF;
            vertex->r = r;
            vertex->g = g;
            vertex->b = b;
            vertex->a = a;
            vertex++;
            point++;
        }
    }
    turn = *angles;
    turn.z = rand() % 4096;
    TransformMake(place, &turn);
    TransformPoints(prim->mPoints[0], prim->mPoints[0], kPoints);
    memcpy(prim->mPoints[1], prim->mPoints[0], kPoints * sizeof(Vec4));
    memcpy(prim->mVertices[1], prim->mVertices[0], kPoints * sizeof(PrimVertex));
    return 1;
}

static s32 GullDropOnGroundInit(GullDropOnGround* self, Vec4* at, Vec4* bounds) {
    ControlWall floors[2];
    s32 kinds[2];
    f32 heights[2];
    Texture* texture;

    self->mMaps = gTextureSet;
    self->mBounds = *bounds;
    self->mPlace = *at;
    self->mSpeed = lbl_7F493220;
    self->mLeft = self->mLength = 600;
    self->mAngles = gNoAngles;
    self->mPlace.y += 120.0f;
    if (fn_7F106A30(MapsGrounds(gTextureSet), &self->mPlace, 1, 0x10) & 1) {
        fn_7F106DDC(floors, kinds);
        GullDropOnGroundLie(self, floors, &self->mSpeed, &self->mAngles);
        fn_7F106FC0(heights);
        self->mPlace.y = 4.0f + heights[0];
    }
    self->mSize = 60.0f;
    self->x78_ = rand() % 51 - 10;
    self->mTime = 0;
    self->mPrim = PrimNew(0xB0002, 1, kPoints, 0);
    self->mAlpha = 0x80;
    if (self->mPrim == NULL) {
        return -1;
    }
    texture = TextureFind(0x87A2F4);
    GullDropOnGroundMakePrim(self->mPrim, texture, 0x44, ColorPack(0x8B, 0x96, 0x73, 0x80), &self->mPlace, self->x88_,
                             &self->mAngles, self->mSize, 1.0f, 0);
    self->mPrim->mHidden |= 0x3000;
    self->mUnder = PrimNew(0xB0002, 1, kPoints, 0);
    self->mUnderAlpha = 0x80;
    if (self->mUnder == NULL) {
        return -1;
    }
    texture = TextureFind(0x97A2F4);
    GullDropOnGroundMakeUnder(self->mUnder, texture, 0x44, ColorPack(0x8B, 0x96, 0x73, 0x80), &self->mPlace, self->x1ac_,
                              &self->mAngles, 1.8f * self->mSize, 1.0f, 10000);
    self->mUnder->mHidden |= 0x3000;
    SoundPlayAt(0x32E + rand() % 2, &self->mPlace, 0);
    return 0;
}

void* NewGullDropOnGround(Vec4* at, Vec4* bounds) {
    GullDropOnGround* self = ActorNew(6, kActorNoLowMemory, sizeof(GullDropOnGround), 0);

    if (self != NULL) {
        ActorSetFuncs(self, (ActorFunc)GullDropOnGroundUpdate, (ActorFunc)GullDropOnGroundEnd);
        self->mActor.mFlags |= 0x80;
        self->mActor.mSibling = NULL;
        self->mActor.mOwner = NULL;
        self->mActor.mChild = NULL;
        self->mActor.mMessage = ActorDefaultMessage;
        if (GullDropOnGroundInit(self, at, bounds) < 0) {
            ActorEnd(self);
            return NULL;
        }
    }
    return self;
}
