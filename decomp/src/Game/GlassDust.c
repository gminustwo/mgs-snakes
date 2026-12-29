#include "Engine/GameState.h"
#include "Engine/Memory.h"
#include "Engine/ObjectDraw.h"
#include "Engine/Prim.h"
#include "Engine/Matrix.h"
#include "Game/GlassDust.h"
#include "Game/JeepSnake.h"
#include "Game/PutTools.h"
#include "Game/SoundPlace.h"

/* The splinters of a broken pane. The game's messages call it "NewGlassDustPrim". */

#define PI 3.1415927f

enum { kShardPoints = 10, kShardShapes = 4 };

typedef struct Shard {
    Matrix mMatrix;                 /* 0x00 */
    Vec4 mPlace;                    /* 0x40 */
    Vec4 mSpeed;                    /* 0x50 */
    s16 mPitch, mYaw;               /* 0x60 */
    s16 mPitchStep, mYawStep;       /* 0x64 */
    u8 x68_[4];
    CollideBox* mBoxes;             /* 0x6C */
    s16 mMoves;                     /* 0x70  0: it lies still, more than 1: it waits so many frames */
    s16 mShape;                     /* 0x72 */
} Shard;
CHECK_SIZEOF(Shard, 0x74);

typedef struct GlassDust {
    ActorListEnd mActor;            /* 0x00  as much as an actor that has no owner needs */
    Vec4 mMiddle;                   /* 0x20 */
    Prim* mPrim;                    /* 0x30 */
    Shard* mShards;                 /* 0x34  NULL: they lie still and fade */
    s16 mCount;                     /* 0x38  and kDustLies */
    s16 mSoundLeft;                 /* 0x3A  not 0: the sound is still to come */
    s32 mSound;                     /* 0x3C */
} GlassDust;
CHECK_SIZEOF(GlassDust, 0x40);

enum { kDustLies = 0x8000 };        /* they stay until there are too many (mCount) */

typedef struct ShardPoint {
    Vec4 mPlace;                    /* 0x00 */
    f32 u, v;                       /* 0x10 */
    u32 mColor;                     /* 0x18  a, b, g, r */
} ShardPoint;
CHECK_SIZEOF(ShardPoint, 0x1C);

static s32 sSoundTime;              /* 80581498  when the last one sounded */
static s32 sShardCount;             /* 8058149C  of all of them */

extern Vec4 sBoxSize;
extern Vec4 sBounce;
extern s32 sShardStrip[kShardPoints];
extern ShardPoint sShardShapes[kShardShapes][6];

static void ShardTurn(Shard* shard) {
    s32 turn;

    turn = shard->mYaw & 0xFFF;
    MatrixTurnY(&kIdentity, &shard->mMatrix, PI * (turn - ((turn << 1) & 0x1000)) / 2048.0f);
    turn = shard->mPitch & 0xFFF;
    MatrixTurnX(&shard->mMatrix, &shard->mMatrix, PI * (turn - ((turn << 1) & 0x1000)) / 2048.0f);
}

static void GlassDustEnd(GlassDust* self) {
    if (self->mPrim != NULL) {
        PrimDelete(self->mPrim);
    }
    if (self->mShards != NULL) {
        GV_FreeMemory(self->mShards);
    }
}

static void GlassDustUpdate(GlassDust* self) {
    s32 moves = 0;
    s32 i, count;
    Vec4 slow;

    if (!(self->mCount & kDustLies)) {
        self->mPrim->mBuffer ^= 1;
        if (self->mShards == NULL) {
            PrimVertex* to = self->mPrim->mVertices[self->mPrim->mBuffer];
            PrimVertex* from = self->mPrim->mVertices[self->mPrim->mBuffer ^ 1];

            if (from->a == 0) {
                ActorEnd(self);
                return;
            }
            for (count = self->mCount * kShardPoints; --count >= 0; to++) {       /* all as the first one, which is not stepped */
                to->a = from->a - 1;
            }
        } else {
            Shard* shard;
            Vec4* point;

            point = self->mPrim->mPoints[self->mPrim->mBuffer];
            shard = self->mShards;

            for (count = self->mCount; --count >= 0; shard++) {
                if (shard->mMoves > 1) {
                    shard->mMoves--;
                } else if (shard->mMoves != 0) {
                    shard->mSpeed.y -= 4.0f;
                    shard->mPitch = (shard->mPitch + shard->mPitchStep) & 0xFFF;
                    shard->mYaw = (shard->mYaw + shard->mYawStep) & 0xFFF;
                    ShardTurn(shard);
                    switch (fn_7F32A51C(shard->mBoxes, &shard->mPlace, &shard->mSpeed, &sBounce, &sBoxSize)) {
                    case 1:
                    case 3:
                        if (self->mSoundLeft != 0 && self->mSound != 0) {
                            self->mSoundLeft = 0;
                            SoundPlayAt(self->mSound, &shard->mPlace, 1);
                        }
                        PSVEC4Scale(&shard->mSpeed, &shard->mSpeed, 0.88f);
                        PSVEC4Scale(&shard->mSpeed, &slow, 0.125f);
                        if ((s32)slow.x == 0 && (s32)slow.y == 0 && (s32)slow.z == 0) {
                            shard->mSpeed.x = shard->mSpeed.y = shard->mSpeed.z = 0.0f;
                            shard->mYawStep = shard->mYawStep * 15 / 16;
                            if (shard->mPitchStep == 0 && shard->mYawStep == 0) {
                                shard->mMoves = 0;
                            } else {
                                shard->mPitchStep = ((shard->mPitch > 0xC00 ? 0x1000 : shard->mPitch > 0x400 ? 0x800 : 0) - shard->mPitch) / 2;
                            }
                        }
                        break;
                    case 2:
                        shard->mSpeed.x += 15.0f * RandomBothWays();
                        shard->mSpeed.z += 15.0f * RandomBothWays();
                        break;
                    case 0:
                        PSVEC4Add(&shard->mPlace, &shard->mSpeed, &shard->mPlace);
                        if (JeepSnakeIsThere() && shard->mPlace.y < 0.0f) {
                            shard->mMoves = 0;
                        }
                        break;
                    }
                    *(Vec*)&shard->mMatrix.mRow[3] = *(Vec*)&shard->mPlace;
                }
                for (i = 0; i < kShardPoints; i++) {
                    MatrixApply(&shard->mMatrix, &sShardShapes[shard->mShape][sShardStrip[i]].mPlace, point++);
                }
                moves |= shard->mMoves;
            }
            if (moves == 0) {
                if (!JeepSnakeIsThere()) {
                    self->mCount |= kDustLies;
                } else {
                    sShardCount -= self->mCount;
                }
                GV_FreeMemory(self->mShards);
                self->mShards = NULL;
            }
        }
    } else if (sShardCount > 150) {
        self->mCount &= ~kDustLies;
        sShardCount -= self->mCount;
    }
}

static s32 GlassDustInit(GlassDust* self, CollideBox* boxes, Matrix* matrix, Vec4* a, Vec4* b, Vec4* c, Vec4* at, Vec4* way, s32 count,
                         s32 texture, s32 sound) {
    Vec4 corners[3];
    Vec4 off, side1, side2;
    Prim* prim;
    s32 j, i;
    Vec4 *point0, *point1;
    PrimVertex *vertex0, *vertex1;
    Shard* shard;
    f32 part, square;

    if ((self->mShards = GV_AllocMemory(count * sizeof(Shard))) == NULL) {
        return Complain("No memory (work->piece) : NewGlassDustPrim\n");
    }
    prim = PrimNew(0xB0002, count, kShardPoints, 0);
    if (prim == NULL) {
        return Complain("No memory (work->prim) : NewGlassDustPrim\n");
    }
    PrimSetTexture(prim, TextureFind(texture));
    prim->mAlpha = 0x44;
    prim->mHidden |= 0x2000;
    MatrixApply(matrix, a, &corners[0]);
    MatrixApply(matrix, b, &corners[1]);
    MatrixApply(matrix, c, &corners[2]);
    PSVEC4Subtract(&corners[0], &corners[1], &side1);
    PSVEC4Subtract(&corners[2], &corners[1], &side2);
    PSVEC4Add(&side2, &side1, &self->mMiddle);
    PSVEC4Scale(&self->mMiddle, &self->mMiddle, 0.5f);
    PSVEC4Add(&self->mMiddle, &corners[1], &self->mMiddle);
    self->mPrim = prim;
    self->mCount = count;
    shard = self->mShards;
    point0 = prim->mPoints[0];
    point1 = prim->mPoints[1];
    vertex0 = prim->mVertices[0];
    vertex1 = prim->mVertices[1];
    for (i = count; --i >= 0; shard++) {
        shard->mBoxes = boxes;
        shard->mPitch = 0x400;
        shard->mYaw = Random() & 0x7FF;
        shard->mPitchStep = Random() & 0x1FF;
        shard->mYawStep = Random() & 0x1FF;
        part = Random01();
        PSVEC4Scale(&side1, &shard->mPlace, part);
        PSVEC4Scale(&side2, &off, (1.0f - part) * Random01());
        PSVEC4Add(&shard->mPlace, &off, &shard->mPlace);
        PSVEC4Add(&shard->mPlace, &corners[1], &shard->mPlace);
        PSVEC4Subtract(&shard->mPlace, at, &off);
        square = PSVECDotProduct(&off, &off);
        PSVEC4Scale(&off, &off, 2500.0f / square * Random01());
        sqrtf(square);
        shard->mMoves = 1;
        part = 0.5f + Random01();
        PSVEC4Scale(&matrix->mRow[2], &shard->mSpeed, 2.0f * (30.0f * (way->z > 0.0f ? 1.0f : -1.0f)) * (part > 0.0f ? part : 0.0f));
        shard->mSpeed.x += 5.0f * RandomBothWays();
        shard->mSpeed.y += 5.0f * RandomBothWays();
        shard->mSpeed.z += 5.0f * RandomBothWays();
        PSVEC4Add(&shard->mSpeed, &off, &shard->mSpeed);
        shard->mShape = i & 3;
        ShardTurn(shard);
        *(Vec*)&shard->mMatrix.mRow[3] = *(Vec*)&shard->mPlace;
        for (j = 0; j < kShardPoints; j++) {
            ShardPoint* from = &sShardShapes[shard->mShape][sShardStrip[j]];

            vertex0->q = vertex1->q = 0x1000;
            vertex0->mFlags = vertex1->mFlags = j > 1 ? 0xFFF : 0x8FFF;
            vertex0->r = vertex1->r = from->mColor & 0xFF;
            vertex0->g = vertex1->g = (from->mColor >> 8) & 0xFF;
            vertex0->b = vertex1->b = (from->mColor >> 16) & 0xFF;
            vertex0->a = vertex1->a = (from->mColor >> 24) & 0xFF;
            vertex0->u = vertex1->u = (s32)(4096.0f * from->u);
            vertex0->v = vertex1->v = (s32)(4096.0f * from->v);
            vertex0++;
            vertex1++;
            MatrixApply(&shard->mMatrix, &from->mPlace, point0);
            *point1 = *point0;
            point0++;
            point1++;
        }
    }
    sShardCount += self->mCount;
    self->mSound = sound > 0 ? sound : 0;
    if (sSoundTime == 0 || gState->x108_ - sSoundTime > 15) {
        sSoundTime = gState->x108_;
        self->mSoundLeft = 30;
    } else {
        self->mSoundLeft = 0;
    }
    return 0;
}

void* fn_7F329E34(CollideBox* boxes, Matrix* matrix, Vec4* a, Vec4* b, Vec4* c, Vec4* at, Vec4* way, s32 count, s32 texture, s32 sound) {
    s32 room = HeapFreeSize(kHeapMain);
    GlassDust* self = NULL;

    if (room > 0x100000) {
        self = ActorNew(6, 0x2000, sizeof(GlassDust), 0);
        if (self != NULL) {
            ActorSetFuncs(self, (ActorFunc)GlassDustUpdate, (ActorFunc)GlassDustEnd);
            if (GlassDustInit(self, boxes, matrix, a, b, c, at, way, count, texture, sound) < 0) {
                ActorEnd(self);
                return NULL;
            }
        }
    }
    return self;
}

/* A flat splinter's front (y 5) and back. */
#define SHAPE(x0, z0, x1, z1, x2, z2)                       \
    {{{x0, 5.0f, z0, 1.0f}, 0.2f, 1.0f, 0x1F53564F},        \
     {{x1, 5.0f, z1, 1.0f}, 0.5f, 0.0f, 0x1F53564F},        \
     {{x2, 5.0f, z2, 1.0f}, 0.8f, 1.0f, 0x1F53564F},        \
     {{x0, -5.0f, z0, 1.0f}, 0.2f, 1.0f, 0x1F53564F},       \
     {{x1, -5.0f, z1, 1.0f}, 0.5f, 0.0f, 0x1F53564F},       \
     {{x2, -5.0f, z2, 1.0f}, 0.8f, 1.0f, 0x1F53564F}}

ShardPoint sShardShapes[kShardShapes][6] = {
    SHAPE(35.0f, -50.0f, 5.0f, 50.0f, -35.0f, -50.0f),
    SHAPE(30.0f, -30.0f, 3.0f, 30.0f, -15.0f, -30.0f),
    SHAPE(10.0f, -10.0f, 3.0f, 20.0f, -5.0f, -15.0f),
    SHAPE(10.0f, -5.0f, 3.0f, 10.0f, -8.0f, -15.0f),
};
s32 sShardStrip[kShardPoints] = {3, 4, 0, 1, 2, 4, 5, 3, 2, 0};
Vec4 sBoxSize = {10.0f, 10.0f, 10.0f, 0.0f};
Vec4 sBounce = {1.48f, 1.48f, 1.48f, 0.0f};
