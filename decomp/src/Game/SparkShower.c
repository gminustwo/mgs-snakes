#include "Game/SparkShower.h"
#include "Engine/Actor.h"
#include "Engine/Math.h"
#include "Engine/Prim.h"
#include "Engine/Texture.h"
#include "Engine/Transform.h"
#include "Game/Map.h"
#include "Game/Walls.h"

enum {
    kLines = 16, kSparks = 32,      /* 32 sparks in a line, two points each: where it was and where it is */
    kFrames = 60,
    kBounceFrames = 15              /* later they fly through everything */
};
enum { kNoWall = 0, kWallAbove = 1, kWallBelow = 2 };       /* on which side of the place, along the axis */

typedef struct SparkShower {
    Actor mActor;                   /* 0x0000 */
    s32 mTime;                      /* 0x0030 */
    s32 mHasFloor;                  /* 0x0034 */
    f32 mFloor;                     /* 0x0038 */
    s32 mWallX;                     /* 0x003C  one that lies square to x: kNoWall ... */
    f32 mWallXAt;                   /* 0x0040 */
    s32 mWallZ;                     /* 0x0044 */
    f32 mWallZAt;                   /* 0x0048 */
    Vec4 mSpeeds[kLines * kSparks]; /* 0x004C  w: an angle, that of the first in each line pushes the whole line */
    Prim* mPrim;                    /* 0x204C */
} SparkShower;
CHECK_SIZEOF(SparkShower, 0x2050);

static void AddTo(Vec4* to, const Vec4* a, const Vec4* b);
static void MultiplyBy(Vec4* a, const Vec4* b);

#define PUSH_TURN(i)                    \
    if (i < kLines / 2) {               \
        speed->w += 0.0006283187f;      \
    } else {                            \
        speed->w -= 0.0006283187f;      \
    }                                   \
    push.x = 20.0f * cosf(speed->w);    \
    push.y = 20.0f * sinf(speed->w);    \
    push.z = 20.0f * sinf(speed->w)

#define SPARK_MOVE()                    \
    *point++ = *last;                   \
    MultiplyBy(speed, &slower);         \
    speed->y += kGravity / 8.0f;        \
    AddTo(point, last, speed);          \
    AddTo(point, point, &push)

#define SPARK_NEXT()                    \
    vertex[0].a = alpha;                \
    vertex[1].a = alpha;                \
    point++;                            \
    last += 2;                          \
    speed++;                            \
    vertex += 2

static void SparkShowerUpdate(SparkShower* self) {
    s32 buffer;
    Vec4 slower;
    s32 i;
    Vec4 push;
    s32 k, alpha;
    Vec4* speed;
    Vec4* point;
    Vec4* last;
    PrimVertex* vertex;

    MapsGrounds(gTextureSet);
    slower.x = 0.96f;
    slower.y = 0.96f;
    slower.z = 0.96f;
    speed = self->mSpeeds;
    self->mPrim->mBuffer ^= 1;
    buffer = self->mPrim->mBuffer;
    point = self->mPrim->mPoints[buffer];
    last = self->mPrim->mPoints[1 - buffer];
    vertex = self->mPrim->mVertices[buffer];
    last++;
    alpha = self->mTime * 255 / kFrames;
    if (alpha < 0) {
        alpha = 0;
    }
    if (kFrames - self->mTime < kBounceFrames) {
        for (i = 0; i < kLines; i++) {
            PUSH_TURN(i);
            for (k = 0; k < kSparks; k++) {
                SPARK_MOVE();
                if (self->mWallX == kWallAbove) {
                    if (point->x > self->mWallXAt) {
                        point->x = self->mWallXAt - 10.0f;
                        speed->x = -speed->x;
                    }
                } else if (self->mWallX == kWallBelow) {
                    if (point->x < self->mWallXAt) {
                        point->x = 10.0f + self->mWallXAt;
                        speed->x = -speed->x;
                    }
                }
                if (self->mWallZ == kWallAbove) {
                    if (point->z > self->mWallZAt) {
                        point->z = self->mWallZAt - 10.0f;
                        speed->z = -speed->z;
                    }
                } else if (self->mWallZ == kWallBelow) {
                    if (point->z < self->mWallZAt) {
                        point->z = 10.0f + self->mWallZAt;
                        speed->z = -speed->z;
                    }
                }
                if (speed->y < 0.0f && self->mHasFloor && self->mFloor >= point->y) {
                    point->y = 10.0f + self->mFloor;
                    speed->y = -speed->y;
                }
                SPARK_NEXT();
            }
        }
    } else {
        for (i = 0; i < kLines; i++) {
            PUSH_TURN(i);
            push.x = 0.0f;
            push.y = 0.0f;
            push.z = 0.0f;
            for (k = 0; k < kSparks; k++) {
                SPARK_MOVE();
                SPARK_NEXT();
            }
        }
    }
    self->mTime--;
    if (self->mTime < -1) {
        ActorEnd(self);
    }
}

static void AddTo(Vec4* to, const Vec4* a, const Vec4* b) {
    to->x = a->x + b->x;
    to->y = a->y + b->y;
    to->z = a->z + b->z;
}

static void MultiplyBy(Vec4* a, const Vec4* b) {
    a->x *= b->x;
    a->y *= b->y;
    a->z *= b->z;
}

static void SparkShowerEnd(SparkShower* self) {
    self->mPrim = fn_7F1C6BB4(self->mPrim);
}

#define SET(n, field, value) vertices[n].field = vertices2[n].field = value     /* in both buffers */

#define SPARK_END(n, uv, flags) \
    SET(n, u, uv);              \
    SET(n, v, uv);              \
    SET(n, mFlags, flags);      \
    SET(n, q, 0x1000);          \
    SET(n, r, 0xFF);            \
    SET(n, g, 0x80);            \
    SET(n, b, 0x20);            \
    SET(n, a, 0xFF)

static void SparkShowerMakePrim(SparkShower* self, Prim* prim, Texture* texture, Vec4* at) {
    s32 i;
    Vec4* points;
    PrimVertex* vertices;
    Vec4* points2;
    s32 k;
    Vec4 above;
    PrimVertex* vertices2;

    prim->mFlags |= 0xE000;
    PrimSetTexture(prim, texture);
    prim->mAlpha = 0x48;
    above = *at;
    above.y += 10.0f;
    vertices = prim->mVertices[0];
    vertices2 = prim->mVertices[1];
    points = prim->mPoints[0];
    points2 = prim->mPoints[1];
    for (i = 0; i < kLines; i++) {
        for (k = 0; k < kSparks; k++) {
            points[0] = above;
            points2[0] = above;
            SPARK_END(0, 0x1000, 0x8FFF);
            points[1] = *at;
            points2[1] = *at;
            points += 2;
            points2 += 2;
            SPARK_END(1, 0, 0xFFF);
            vertices += 2;
            vertices2 += 2;
        }
    }
}

/* If a wall lies square to the axis and the place is in front of it: on which side it is. */
#define LOOK_AT_WALL(wall, a, a0, a1, b, b0, b1, side, place)                                                  \
    if (!((wall.b0 > at->b && wall.b1 > at->b) || (wall.b0 < at->b && wall.b1 < at->b))) {                     \
        if (at->a < wall.a0) {                                                                                 \
            side = kWallAbove;                                                                                 \
        } else {                                                                                               \
            side = kWallBelow;                                                                                 \
        }                                                                                                      \
        place = wall.a0;                                                                                       \
    }

static s32 SparkShowerInit(SparkShower* self, Vec4* at) {
    s32 hasFloor;
    Prim* prim;
    s32 i;
    Vec4 way;
    f32 heights[2];
    s32 k;
    s32 flags[2];
    s32 count;
    ControlWall walls[2];
    u32 grounds;
    Angles angles;
    Texture* texture = TextureFind(0xA79D6E);               /* "chi01_msk" (found by its hash) */
    Vec4* speed;

    prim = self->mPrim = PrimNew(kPrimLines | kPrimTextured | kPrimBlended | kPrimBlended2 | 0x10000, kLines, kSparks * 2, 0);
    if (prim == NULL) {
        return -1;
    }
    SparkShowerMakePrim(self, prim, texture, at);
    prim->mFlags &= ~0x3000;
    PrimUseTexture(prim, gTextureSet);
    speed = self->mSpeeds;
    way.x = 0.0f;
    way.y = 0.0f;
    angles.z = 0;
    for (i = 0; i < kLines; i++) {
        for (k = 0; k < kSparks; k++) {
            way.z = 200.0f * Random01() + 1.0f;
            angles.x = Random() & 0xFFF;
            angles.y = Random() & 0x7FF;
            TransformMake(&lbl_7F493220, &angles);
            TransformDirections(&way, speed, 1);
            speed->w = 6.2831874f * Random01();
            speed++;
        }
    }
    self->mHasFloor = 0;
    self->mWallX = kNoWall;
    self->mWallZ = kNoWall;
    grounds = MapsGrounds(gTextureSet);
    hasFloor = fn_7F106A30(grounds, at, 0xF, 0) & 1;
    if (hasFloor) {
        fn_7F106FC0(heights);
        self->mHasFloor = 1;
        self->mFloor = heights[0];
    }
    count = fn_7F1081A8(grounds, at, 1000, 0x40, 0, 1000);
    if (count != 0) {
        fn_7F108634(walls, flags);
        fn_7F108740(&way);
        if (0.0f == walls[0].x0 - walls[0].x1) {
            LOOK_AT_WALL(walls[0], x, x0, x1, z, z0, z1, self->mWallX, self->mWallXAt)
        } else if (count >= 2 && 0.0f == walls[1].x0 - walls[1].x1) {
            LOOK_AT_WALL(walls[1], x, x0, x1, z, z0, z1, self->mWallX, self->mWallXAt)
        }
        if (0.0f == walls[0].z0 - walls[0].z1) {
            LOOK_AT_WALL(walls[0], z, z0, z1, x, x0, x1, self->mWallZ, self->mWallZAt)
        } else if (count >= 2 && 0.0f == walls[1].z0 - walls[1].z1) {
            LOOK_AT_WALL(walls[1], z, z0, z1, x, x0, x1, self->mWallZ, self->mWallZAt)
        }
        /* two angles that nothing uses any more */
        Atan2F(way.x, way.z);
        if (hasFloor && at->y - heights[0] > 0.0f) {
            asinf(0.001f * (at->y - heights[0]));
        }
    }
    self->mTime = kFrames;
    return 0;
}

void* NewSparkShower(Vec4* at, const Vec4* way) {
    SparkShower* self = ActorNew(6, kActorNoLowMemory, sizeof(SparkShower), 0);

    if (self != NULL) {
        ActorSetFuncs(self, (ActorFunc)SparkShowerUpdate, (ActorFunc)SparkShowerEnd);
        self->mActor.mFlags |= 0x80;
        self->mActor.mSibling = NULL;
        self->mActor.mOwner = NULL;
        self->mActor.mChild = NULL;
        self->mActor.mMessage = ActorDefaultMessage;
        if (SparkShowerInit(self, at) < 0) {
            ActorEnd(self);
            return NULL;
        }
    }
    return self;
}
