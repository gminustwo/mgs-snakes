#include "Engine/System.h"
#include "Game/SparkDots.h"
#include "Engine/Matrix.h"
#include "Engine/NameHash.h"
#include "Engine/Transform.h"
#include "Runtime/String.h"

enum { kPiecePoints = 64 };


void SparkDotsUpdate(SparkDots* self) {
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
    if (self->mFrames == 2) {
        self->mPrim->mFlags &= ~0x3000;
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
        if (isFrame) {
            PSVEC4Scale(&self->mVelocities[i], &self->mVelocities[i], 0.998f);
            self->mVelocities[i].y -= self->mFall;
        }
        if (vertex->a > self->mLife) {
            vertex->a = self->mLife;
        }
        to++;
        from++;
        vertex++;
    }
    if (isFrame) {
        self->mFrames++;
    }
}

void SparkDotsEnd(SparkDots* self) {
    self->mPrim = fn_7F1C6BB4(self->mPrim);
}

static s32 SparkDotsMakeVertices(Prim* prim, s32 count, Texture* texture, const Vec4* color) {
    PrimVertex* vertex = prim->mVertices[0];
    s32 i, k;

    for (i = 0; i < count; i++) {
        for (k = 0; k < 1; k++) {
            vertex->u = 0;
            vertex->v = 0;
            vertex->q = 0x1000;
            vertex->mFlags = 0xFFFF;
            vertex->r = color->x;
            vertex->g = color->y;
            vertex->b = color->z;
            vertex->a = 0x80;
            vertex++;
        }
    }
    memcpy(prim->mVertices[1], prim->mVertices[0], count * sizeof(PrimVertex));
    prim->mFlags |= 0x3000;
    return 1;
}

static void SparkDotsStart(SparkDots* self, Matrix* at, Angles* spread) {
    Vec4* point;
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
    for (i = 0; i < self->mCount; i++) {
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
        *point = place;
        point++;
    }
    memcpy(self->mPrim->mPoints[1], self->mPrim->mPoints[0], self->mCount * sizeof(Vec4));
}

static s32 SparkDotsInit(SparkDots* self, Matrix* at, Angles* spread, const Vec4* color) {
    Prim* prim;
    Texture* texture;

    prim = self->mPrim = PrimNew(kPrimDots | 0x10000 | kPrimTextured | kPrimBlended | kPrimBlended2, self->mPieces, kPiecePoints, 0);
    if (prim == NULL) {
        return -1;
    }
    texture = TextureFind(NameHash("col128_add"));
    PrimSetTexture(prim, texture);
    prim->mAlpha = 0x48;
    prim->mFlags |= 0xE000;
    prim->mPriority = 0;
    SparkDotsMakeVertices(prim, self->mCount, texture, color);
    SparkDotsStart(self, at, spread);
    return 0;
}

SparkDots* NewSparkDots(s32 count, Matrix* at, Angles* spread, const Vec4* color, s32 life, f32 fall, f32 speed) {
    SparkDots* self;
    s32 total;

    count = count / kPiecePoints + 1;       /* pieces from here on */
    total = count * kPiecePoints;
    self = ActorNew(9, kActorNoLowMemory, count * (kPiecePoints * sizeof(Vec4)) + sizeof(SparkDots) - sizeof(Vec4), 0);
    if (self != NULL) {
        self->mCount = total;
        self->mPieces = count / kPiecePoints + 1;       /* the game's mistake: 1 up to 4031 dots, however many pieces they need */
        self->mSpeed = speed;
        self->mLife = life;
        self->mFall = fall;
        self->mTime = 0.0f;
        ActorSetFuncs(self, (ActorFunc)SparkDotsUpdate, (ActorFunc)SparkDotsEnd);
        self->mActor.mFlags |= 0x80;
        self->mActor.mSibling = NULL;
        self->mActor.mOwner = NULL;
        self->mActor.mChild = NULL;
        self->mActor.mMessage = ActorDefaultMessage;
        if (SparkDotsInit(self, at, spread, color) < 0) {
            ActorEnd(self);
            return NULL;
        }
    }
    return self;
}
