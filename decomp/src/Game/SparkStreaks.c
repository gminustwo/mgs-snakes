#include "Engine/System.h"
#include "Game/SparkStreaks.h"
#include "Engine/Matrix.h"
#include "Engine/NameHash.h"
#include "Engine/Transform.h"
#include "Runtime/String.h"

void SparkStreaksUpdate(SparkStreaks* self) {
    Vec4* to;
    s32 i;
    u8 isFrame = 0;
    s32 buffer;
    Vec4* from;
    PrimVertex* vertex;
    Vec4 step;

    self->mTime += lbl_7F47E5D0;
    if (self->mTime >= 1.0f) {
        self->mTime -= 1.0f;
        isFrame = 1;
    }
    if (isFrame) {
        self->mLife -= 5;
    }
    if (self->mLife <= 0) {
        ActorEnd(self);
        return;
    }
    self->mPrim->mBuffer ^= 1;
    buffer = self->mPrim->mBuffer;
    to = self->mPrim->mPoints[buffer];
    from = self->mPrim->mPoints[1 - buffer];
    vertex = self->mPrim->mVertices[buffer];
    for (i = 0; i < self->mCount; i++) {
        PSVEC4Scale(&self->mVelocities[i], &step, lbl_7F47E5D0);
        PSVEC4Add(from, &step, to);
        PSVEC4Scale(&self->mVelocities[i], &step, -0.4f);
        PSVEC4Add(to, &step, &to[1]);
        if (isFrame) {
            PSVEC4Scale(&self->mVelocities[i], &self->mVelocities[i], 0.998f);
            self->mVelocities[i].y -= self->mFall;
        }
        if (vertex->a > self->mLife) {
            vertex[0].a = self->mLife;
            vertex[1].a = self->mLife;
        }
        to += 2;
        from += 2;
        vertex += 2;
    }
}

void SparkStreaksEnd(SparkStreaks* self) {
    self->mPrim = fn_7F1C6BB4(self->mPrim);
}

static s32 SparkStreaksMakeVertices(Prim* prim, s32 count, Texture* texture, const Vec4* color) {
    PrimVertex* vertex = prim->mVertices[0];
    s32 i;

    for (i = 0; i < count; i++) {
        vertex->u = 0;
        vertex->v = 0;
        vertex->q = 0x1000;
        vertex->mFlags = 0x8FFF;
        vertex->r = color->x;
        vertex->g = color->y;
        vertex->b = color->z;
        vertex->a = 0x80;
        vertex++;
        vertex->u = 0x1000;
        vertex->v = 0x1000;
        vertex->q = 0x1000;
        vertex->mFlags = 0xFFF;
        vertex->r = color->x;
        vertex->g = color->y;
        vertex->b = color->z;
        vertex->a = 0x80;
        vertex++;
    }
    memcpy(prim->mVertices[1], prim->mVertices[0], count * (2 * sizeof(PrimVertex)));
    return 1;
}

static void SparkStreaksStart(SparkStreaks* self, Matrix* at, Angles* spread) {
    Vec4* point;
    s32 count;
    s32 i;
    f32 one;
    f32 speed;
    Matrix matrix;
    Vec4 place;
    Vec4 velocity;
    s32 start[4];
    Vec4 along = {0.0f, 0.0f, 1.0f, 1.0f};
    Angles angles;
    s16 x, y, z;

    count = self->mCount;
    *(Vec4*)start = *(Vec4*)&along;
    x = spread->x;
    y = spread->y;
    z = spread->z;
    if (x == 0) {
        x = 1;
    }
    if (y == 0) {
        y = 1;
    }
    if (z == 0) {
        z = 1;
    }
    point = self->mPrim->mPoints[0];
    matrix = *at;
    place = at->mRow[3];
    matrix.mRow[3].x = 0.0f;
    matrix.mRow[3].y = 0.0f;
    matrix.mRow[3].z = 0.0f;
    matrix.mRow[3].w = 1.0f;
    for (i = 0; i < count; i++) {
        angles.x = (u32)Random() % x - x / 2;
        angles.y = (u32)Random() % y - y / 2;
        angles.z = (u32)Random() % z - z / 2;
        TransformMake(&lbl_7F493220, &angles);
        velocity = along;
        TransformDirections(&velocity, &velocity, 1);
        MatrixApply(&matrix, &velocity, &velocity);
        one = AbsF(1.0f);
        speed = self->mSpeed * (0.8f * Random01() + 0.2f);
        PSVEC4Scale(&velocity, &velocity, speed * one);
        self->mVelocities[i] = velocity;
        self->mVelocities[i].w = 1.0f;
        point[0] = place;
        point[1] = place;
        point += 2;
    }
    memcpy(self->mPrim->mPoints[1], self->mPrim->mPoints[0], count * (2 * sizeof(Vec4)));
}

static s32 SparkStreaksInit(SparkStreaks* self, Matrix* at, Angles* spread, const Vec4* color) {
    Prim* prim;
    Texture* texture;

    prim = self->mPrim = PrimNew(kPrimLines | 0x10000 | kPrimTextured | kPrimBlended | kPrimBlended2, self->mCount, 2, 0);
    if (prim == NULL) {
        return -1;
    }
    texture = TextureFind(NameHash("col128_add"));
    PrimSetTexture(prim, texture);
    prim->mAlpha = 0x48;
    prim->mFlags |= 0xE000;
    prim->mPriority = 0;
    SparkStreaksMakeVertices(prim, self->mCount, texture, color);
    SparkStreaksStart(self, at, spread);
    return 0;
}

SparkStreaks* NewSparkStreaks(s32 count, Matrix* at, Angles* spread, const Vec4* color, s32 life, f32 fall, f32 speed) {
    SparkStreaks* self = ActorNew(9, kActorNoLowMemory, count * sizeof(Vec4) + sizeof(SparkStreaks) - sizeof(Vec4), 0);

    if (self != NULL) {
        self->mCount = count;
        self->mSpeed = speed;
        self->mLife = life;
        self->mFall = fall;
        self->mTime = 0.0f;
        ActorSetFuncs(self, (ActorFunc)SparkStreaksUpdate, (ActorFunc)SparkStreaksEnd);
        self->mActor.mFlags |= 0x80;
        self->mActor.mSibling = NULL;
        self->mActor.mOwner = NULL;
        self->mActor.mChild = NULL;
        self->mActor.mMessage = ActorDefaultMessage;
        if (SparkStreaksInit(self, at, spread, color) < 0) {
            ActorEnd(self);
            return NULL;
        }
    }
    return self;
}
