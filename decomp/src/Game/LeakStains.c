#include "Engine/Actor.h"
#include "Engine/Prim.h"
#include "Game/Effects.h"
#include "Game/Map.h"
#include "Game/Walls.h"
#include "Runtime/String.h"
#include "Sdk/MTX.h"

/* Drops that fall out of the hole in a thing that leaks: each becomes a stain on the ground, which grows with its distance and fades in. */

#define PI 3.1415937f

enum { kDrops = 12, kCorners = 4 };

enum {                              /* mFlags */
    kOverGround = 1,
    kOverGround2 = 2,               /* nobody sets it */
    kFalls = 4,
    kLanded = 8
};

typedef struct LeakStains {
    Actor mActor;                   /* 0x000 */
    s32 mMaps;                      /* 0x030 */
    s32 mName;                      /* 0x034 */
    s32 mTime;                      /* 0x038 */
    Vec4 mStart;                    /* 0x03C */
    Prim* mPrim;                    /* 0x04C */
    Vec4 mPosition;                 /* 0x050  flies as the drops do */
    Vec4 mVelocity;                 /* 0x060 */
    Vec4 mPositions[kDrops];        /* 0x070 */
    Vec4 mVelocities[kDrops];       /* 0x130 */
    f32 mGrounds[kDrops];           /* 0x1F0  how high the ground below is */
    s32 mFlags[kDrops];             /* 0x220 */
    f32 mAlphas[kDrops];            /* 0x250  the goal */
    s32 mMapGrounds;                /* 0x280 */
} LeakStains;
CHECK_SIZEOF(LeakStains, 0x284);

/* A square on the ground, turned any way. */
static void LeakStainPlace(Vec4* points, Vec4* last, Vec4* at, LeakStains* self, f32* alpha, f32 ground) {
    s32 time = self->mTime;
    Vec4 way2;
    Vec4 way = {0.0f, 0.0f, 0.0f, 0.0f};
    f32 size, angle, x, y, z;

    way.x = at->x - self->mPosition.x;
    way.z = at->z - self->mPosition.z;
    way2 = way;
    *alpha = PSVECDotProduct(&way2, &way2);
    *alpha = sqrtf(*alpha);
    if (*alpha < 256.0f) {
        size = 8.0f;
    } else {
        size = *alpha / 32.0f;
    }
    angle = PI * Random01();
    x = size * time * cosf(angle);
    z = size * time * sinf(angle);
    y = 10.0f + ground;
    points[0].x = at->x + x;
    points[0].y = y;
    points[0].z = at->z + z;
    points[1].x = at->x - z;
    points[1].y = y;
    points[1].z = at->z + x;
    points[2].x = at->x + z;
    points[2].y = y;
    points[2].z = at->z - x;
    points[3].x = at->x - x;
    points[3].y = y;
    points[3].z = at->z - z;
    if (*alpha < 16.0f) {
        *alpha = 128.0f;
    } else if (*alpha > 210.0f) {
        *alpha = 12.0f;
    } else {
        *alpha = (246.0f - *alpha) / 4.0f;
    }
    memcpy(last, points, kCorners * sizeof(Vec4));
}

static void LeakStainsUpdate(LeakStains* self) {
    s32 kinds[2];
    ControlWall floors[2];
    f32 heights[2];
    Vec4* position;
    s32 i;
    Vec4* points;
    Vec4 at;
    Vec4* last;
    PrimVertex* vertex;
    s32 k;

    self->mPrim->mBuffer ^= 1;
    points = self->mPrim->mPoints[self->mPrim->mBuffer];
    last = self->mPrim->mPoints[1 - self->mPrim->mBuffer];
    vertex = self->mPrim->mVertices[self->mPrim->mBuffer];
    for (i = 0; i < kDrops; i++) {
        if (self->mFlags[i] & kFalls) {
            if (i == 0) {
                PSVEC4Add(&self->mPosition, &self->mVelocity, &self->mPosition);
                self->mVelocity.y += -1.0f;
            }
            position = &self->mPositions[i];
            PSVEC4Add(position, &self->mVelocities[i], &at);
            self->mVelocities[i].y += -1.0f;
            if (fn_7F106A30(self->mMapGrounds, &at, 1, 0x10) & 1) {
                fn_7F106DDC(floors, kinds);
                fn_7F106FC0(heights);
                self->mGrounds[i] = heights[0];
                self->mFlags[i] |= kOverGround;
                *position = at;
            } else {
                if (!(self->mFlags[i] & (kOverGround | kOverGround2))) {
                    self->mPrim->mFlags |= 0x3000;
                    ActorEnd(self);
                    return;
                }
                self->mFlags[i] |= kLanded;
                self->mFlags[i] &= ~kFalls;
                LeakStainPlace(points, last, position, self, &self->mAlphas[i], self->mGrounds[i]);
            }
            points += kCorners;
            last += kCorners;
            vertex += kCorners;
        } else {
            for (k = 0; k < kCorners; k++) {
                if (vertex->a - (s32)self->mAlphas[i] != 0) {
                    vertex->a++;
                }
                vertex++;
            }
            points += kCorners;
            last += kCorners;
        }
    }
    self->mTime++;
}

static void LeakStainsEnd(LeakStains* self) {
    if (self->mPrim != NULL) {
        PrimDelete(self->mPrim);
    }
}

static void LeakStainsMake(LeakStains* self, Texture* texture, Vec4* push) {
    s32 i;
    Vec4* points;
    PrimVertex* vertex;
    s32 k;
    f32 length, radius, angle;
    Vec4 way;

    way = *push;
    way.y = 0.0f;
    length = sqrtf(PSVECDotProduct(&way, &way));
    way.x = -(5.0f * way.x) / length;
    way.z = -(5.0f * way.z) / length;
    PSVEC4Add(&self->mStart, &way, &self->mStart);
    self->mPosition = self->mStart;
    self->mVelocity = way;
    points = self->mPrim->mPoints[0];
    vertex = self->mPrim->mVertices[0];
    for (i = 0; i < kDrops; i++) {
        radius = 12.0f * Random01();
        angle = 2.0f * (PI * Random01());
        self->mVelocities[i].x = radius * cosf(angle);
        self->mVelocities[i].y = 0.0f;
        self->mVelocities[i].z = radius * sinf(angle);
        PSVEC4Add(&self->mVelocities[i], &way, &self->mVelocities[i]);
        self->mPositions[i] = self->mStart;
        vertex[0].mFlags = 0x8FFF;
        vertex[1].mFlags = 0x8FFF;
        vertex[2].mFlags = 0xFFF;
        vertex[3].mFlags = 0xFFF;
        vertex[0].u = 0;
        vertex[0].v = 0;
        vertex[1].u = 4096;
        vertex[1].v = 0;
        vertex[2].u = 0;
        vertex[2].v = 4096;
        vertex[3].u = 4096;
        vertex[3].v = 4096;
        self->mFlags[i] = kFalls;
        for (k = 0; k < kCorners; k++) {
            vertex->q = 0x1000;
            vertex->r = 0x80;
            vertex->g = 0x80;
            vertex->b = 0x80;
            vertex->a = 0;
            vertex++;
            *points++ = self->mStart;
        }
    }
    memcpy(self->mPrim->mPoints[1], self->mPrim->mPoints[0], kDrops * kCorners * sizeof(Vec4));
    memcpy(self->mPrim->mVertices[1], self->mPrim->mVertices[0], kDrops * kCorners * sizeof(PrimVertex));
}

static s32 LeakStainsInit(LeakStains* self, s32 maps, s32 name, const Vec4* at, Vec4* push) {
    Prim* prim;
    Texture* texture;

    texture = TextureFind(0x88909E);
    if (texture == NULL) {
        return -1;
    }
    prim = self->mPrim = PrimNew(0xB0002, kDrops, kCorners, 0);
    if (prim == NULL) {
        return -1;
    }
    prim->mFlags |= 0xE000;
    PrimSetTexture(prim, texture);
    prim->mAlpha = 0x44;
    self->mTime = 0;
    self->mMaps = maps;
    PrimUseTexture(prim, maps);
    self->mName = name;
    self->mStart.x = at->x;
    self->mStart.y = at->y;
    self->mStart.z = at->z;
    self->mMapGrounds = MapsGrounds(maps);
    LeakStainsMake(self, texture, push);
    return 0;
}

void* fn_7F22A570(s32 maps, s32 name, const Vec4* at, TargetDamage* damage) {
    LeakStains* self = ActorNew(6, 0x2000, sizeof(LeakStains), 0);

    if (self != NULL) {
        ActorSetFuncs(self, (ActorFunc)LeakStainsUpdate, (ActorFunc)LeakStainsEnd);
        self->mActor.mFlags |= 0x80;
        self->mActor.mSibling = NULL;
        self->mActor.mOwner = NULL;
        self->mActor.mChild = NULL;
        self->mActor.mMessage = ActorDefaultMessage;
        if (LeakStainsInit(self, maps, name, at, &damage->x00_) < 0) {
            ActorEnd(self);
            return NULL;
        }
    }
    return self;
}
