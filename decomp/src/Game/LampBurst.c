#include "Engine/Actor.h"
#include "Engine/Channel.h"
#include "Engine/Matrix.h"
#include "Engine/ObjectDraw.h"
#include "Engine/Prim.h"
#include "Engine/Transform.h"
#include "Game/LampBurst.h"
#include "Game/Map.h"
#include "Game/Walls.h"

/* The glass of a lamp that was shot (Game/ShotLamps.c): lines that fly off, and splinters that turn as they fall. */

#define PI 3.1415927f

enum { kLines = 27, kSplinters = 48, kCorners = 3 };

/* Two of a line's points; the prim ignores what is in their w. */
typedef struct BurstLine {
    Vec mPlace;                     /* 0x00 */
    f32 mSpeed;                     /* 0x0C  up */
    Vec mBefore;                    /* 0x10  where it was in the frame before */
    s32 mTime;                      /* 0x1C  left; it is seen from 127 on */
} BurstLine;
CHECK_SIZEOF(BurstLine, 0x20);

typedef struct BurstSplinter {
    Vec mPlace;                     /* 0x00 */
    s32 mTime;                      /* 0x0C  left */
    Vec4 mSpeed;                    /* 0x10 */
    u8 x20_[4];
    s16 mTurnX, mTurnY;             /* 0x24 */
    s16 mSpinX, mSpinY;             /* 0x28 */
} BurstSplinter;
CHECK_SIZEOF(BurstSplinter, 0x2C);

typedef struct LampBurst {
    ActorListEnd mActor;            /* 0x000  as much as an actor that has no owner needs */
    Matrix mMatrix;                 /* 0x020 */
    Vec4 mWay;                      /* 0x060  not used */
    Prim* mLines;                   /* 0x070 */
    Prim* mPieces;                  /* 0x074 */
    BurstSplinter mSplinters[kSplinters];       /* 0x078 */
    f32 mWallZ, mWallX;             /* 0x8B8  along the wall that is near; none of these is used */
    f32 mNormalX, mNormalZ;         /* 0x8C0  0, 0: there is no wall */
    f32 mWallWidth, mWallDepth;     /* 0x8C8 */
    f32 mWallLength;                /* 0x8D0 */
    u8 x8d4_[4];
} LampBurst;
CHECK_SIZEOF(LampBurst, 0x8D8);

static Vec4 sLargeSplinter[kCorners] = {
    { 0.0f, 20.0f, 0.0f, 1.0f },
    { -20.0f, -30.0f, 0.0f, 1.0f },
    { 5.0f, -10.0f, 0.0f, 1.0f }
};

static Vec4 sSmallSplinter[kCorners] = {
    { 0.0f, 6.0f, 0.0f, 1.0f },
    { -10.0f, -5.0f, 0.0f, 1.0f },
    { 4.0f, -8.0f, 0.0f, 1.0f }
};

static void LampBurstEnd(LampBurst* self) {
    if (self->mLines != NULL) {
        PrimDelete(self->mLines);
    }
    if (self->mPieces != NULL) {
        PrimDelete(self->mPieces);
    }
}

/* Returns 0 when all are gone. */
static s32 LampBurstMoveLines(Prim* prim) {
    PrimVertex* vertices;
    s32 i;
    s32 left = 0;
    BurstLine* line;
    BurstLine* before;

    i = kLines;
    before = (BurstLine*)prim->mPoints[prim->mBuffer];
    prim->mBuffer ^= 1;
    vertices = prim->mVertices[prim->mBuffer];
    line = (BurstLine*)prim->mPoints[prim->mBuffer];
    while (--i >= 0) {
        if ((line->mTime = before->mTime) > 0 && --line->mTime < 0x80) {
            line->mBefore = before->mPlace;
            if (i < 3) {
                line->mPlace.y = before->mPlace.y + (line->mSpeed = before->mSpeed - 1.0f);
            } else {
                line->mPlace.y = before->mPlace.y - 8.0f;
            }
            vertices[1].a = line->mTime * 2;
        }
        left |= line->mTime;
        before++;
        line++;
        vertices += 2;
    }
    return left;
}

/* The same. */
static s32 LampBurstMoveSplinters(BurstSplinter* splinter, Prim* prim) {
    Matrix matrix;
    s32 i;
    s32 left = 0;
    Vec4* points;
    PrimVertex* vertices;
    f32 light;
    s32 isSmall;

    i = kSplinters;
    prim->mBuffer ^= 1;
    vertices = prim->mVertices[prim->mBuffer];
    points = prim->mPoints[prim->mBuffer];
    while (--i >= 0) {
        vertices[0].a = vertices[1].a = vertices[2].a = 0;
        if (splinter->mTime > 0 && --splinter->mTime < 0x80) {
            splinter->mTurnX = (splinter->mTurnX + splinter->mSpinX) & 0xFFF;
            splinter->mTurnY = (splinter->mTurnY + splinter->mSpinY) & 0xFFF;
            MatrixTurnX(&kIdentity, &matrix, 2.0f * PI / 4096.0f * splinter->mTurnX);
            MatrixTurnY(&matrix, &matrix, 2.0f * PI / 4096.0f * splinter->mTurnY);
            isSmall = i & 3;
            splinter->mSpeed.y -= isSmall ? 0.66f : 2.0f;
            matrix.mRow[3].x = splinter->mPlace.x += splinter->mSpeed.x;
            matrix.mRow[3].y = splinter->mPlace.y += splinter->mSpeed.y;
            matrix.mRow[3].z = splinter->mPlace.z += splinter->mSpeed.z;
            TransformSet(&matrix);
            TransformPoints(isSmall ? sSmallSplinter : sLargeSplinter, points, kCorners);
            PSMTX44Concat(&matrix, &gChannels[0].mCamera, &matrix);
            light = matrix.mRow[1].y;
            vertices[0].r = vertices[0].g = vertices[0].b = vertices[1].r = vertices[1].g = vertices[1].b = vertices[2].r =
                vertices[2].g = vertices[2].b = 128.0f * light * light;
            vertices[0].a = vertices[1].a = vertices[2].a = vertices[0].g + splinter->mTime / 2;
        }
        left |= splinter->mTime;
        splinter++;
        points += kCorners;
        vertices += kCorners;
    }
    return left;
}

static void LampBurstUpdate(LampBurst* self) {
    s32 left = LampBurstMoveLines(self->mLines);

    if ((left | LampBurstMoveSplinters(self->mSplinters, self->mPieces)) == 0) {
        ActorEnd(self);
    }
}

/* The first ones of each piece's points only start it. */
static void LampBurstColor(PrimVertex* vertex, s32 pieces, s32 points, u32 color, s32 first) {
    s32 r = color & 0xFF;
    s32 g = color >> 8 & 0xFF;
    s32 b = color >> 16 & 0xFF;
    s32 a = color >> 24;
    s32 i;

    while (--pieces >= 0) {
        for (i = 0; i < points; i++, vertex++) {
            vertex->mFlags = i < first ? 0x8FFF : 0xFFF;
            vertex->r = r;
            vertex->g = g;
            vertex->b = b;
            vertex->a = a;
        }
    }
}

static s32 LampBurstInit(LampBurst* self, Vec4* at, Vec4* way, s32 map) {
    s32 i;
    BurstLine* line;
    Vec4* point2;
    BurstSplinter* splinter;
    s32 k;
    BurstLine* line2;
    Vec4* point;
    s32 j;
    ControlWall walls[2];
    s32 flags[2];
    f32 x, z, length;

    gCurrentMap = map;
    if (way == NULL) {
        return -1;
    }
    self->mWay = *way;
    if ((self->mLines = PrimNew(kPrimLines | kPrimBlended, kLines, 2, 0)) == NULL) {
        return -1;
    }
    LampBurstColor(self->mLines->mVertices[0], kLines, 2, 0x807040, 1);
    LampBurstColor(self->mLines->mVertices[1], kLines, 2, 0x807040, 1);
    self->mLines->mAlpha = 0x48;
    self->mLines->mParent = &self->mMatrix;
    if ((self->mPieces = PrimNew(kPrimStrip | kPrimBlended, kSplinters, kCorners, 0)) == NULL) {
        return -1;
    }
    LampBurstColor(self->mPieces->mVertices[0], kSplinters, kCorners, 0x80807040, 2);
    LampBurstColor(self->mPieces->mVertices[1], kSplinters, kCorners, 0x80807040, 2);
    self->mPieces->mAlpha = 0x48;
    self->mPieces->mParent = &self->mMatrix;
    self->mMatrix = kIdentity;
    self->mMatrix.mRow[3].x = at->x;
    self->mMatrix.mRow[3].y = at->y;
    self->mMatrix.mRow[3].z = at->z;
    line = (BurstLine*)self->mLines->mPoints[0];
    line2 = (BurstLine*)self->mLines->mPoints[1];
    i = kLines;
    while (--i >= 0) {
        line->mPlace.x = line->mBefore.x = line2->mPlace.x = line2->mBefore.x = 60.0f * RandomBothWays();
        line->mPlace.z = line->mBefore.z = line2->mPlace.z = line2->mBefore.z = 60.0f * RandomBothWays();
        line->mPlace.y = line->mBefore.y = line2->mPlace.y = line2->mBefore.y = 60.0f * RandomBothWays();
        line->mSpeed = line2->mSpeed = 0.0f;
        line->mTime = line2->mTime = i * 10 + 20;
        line++;
        line2++;
    }
    point = self->mPieces->mPoints[0];
    point2 = self->mPieces->mPoints[1];
    j = kSplinters;
    while (--j >= 0) {
        k = kCorners;
        while (--k >= 0) {
            point2->x = point2->y = point2->z = 0.0f;
            point2++;
            point->x = point->y = point->z = 0.0f;
            point++;
        }
    }
    splinter = self->mSplinters;
    i = kSplinters;
    while (--i >= 0) {
        splinter->mPlace.x = 15.0f * RandomBothWays();
        splinter->mPlace.y = 15.0f * RandomBothWays();
        splinter->mPlace.z = 15.0f * RandomBothWays();
        splinter->mTime = 0x80;
        splinter->mSpeed.x = 0.5f * splinter->mPlace.x;
        splinter->mSpeed.y = 0.5f * splinter->mPlace.y;
        splinter->mSpeed.z = 0.5f * splinter->mPlace.z;
        splinter->mSpeed.w = 0.0f;
        splinter->mTurnX = Random() & 0xFFF;
        splinter->mTurnY = Random() & 0xFFF;
        splinter->mSpinX = (Random() & 0x1FF) - 0x100;
        splinter->mSpinY = (Random() & 0x1FF) - 0x100;
        splinter++;
    }
    if (fn_7F1081A8(MapsGrounds(map), at, 2000, 15, 0, 2000)) {
        fn_7F108634(walls, flags);
        self->mWallWidth = x = walls[0].x1 - walls[0].x0;
        self->mWallDepth = z = walls[0].z1 - walls[0].z0;
        length = SqrtAbs(x * x + z * z);
        self->mWallLength = length;
        self->mWallX = x / length;
        self->mWallZ = z / length;
        if (at->x * z > at->z * x) {
            self->mNormalX = x;
            self->mNormalZ = z;
        } else {
            self->mNormalX = -x;
            self->mNormalZ = -z;
        }
    } else {
        self->mNormalX = self->mNormalZ = 0.0f;
    }
    return 0;
}

void* NewLampBurst(Vec4* at, Vec4* way, s32 map) {
    LampBurst* self = ActorNew(9, 0x2000, sizeof(LampBurst), 0);

    if (self != NULL) {
        ActorSetFuncs(self, (ActorFunc)LampBurstUpdate, (ActorFunc)LampBurstEnd);
        if (LampBurstInit(self, at, way, map) < 0) {
            ActorEnd(self);
            return NULL;
        }
    }
    return self;
}
