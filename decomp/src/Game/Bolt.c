#include "Engine/Actor.h"
#include "Engine/Channel.h"
#include "Engine/Matrix.h"
#include "Engine/Prim.h"
#include "Engine/System.h"
#include "Engine/Texture.h"
#include "Game/PairEffects.h"
#include "Game/PairMath.h"
#include "Game/PairSine.h"
#include "Runtime/String.h"

/* A bolt of lightning from one place to another: a ribbon that turns its side to the camera, bent up in an arch and jagged. It stands
   for a while, then its corners drift apart and it fades. */

#ifndef __MWERKS__
#define fmaf __builtin_fmaf
#endif

#define PI PAIR_PI

enum { kParts = 5 };                        /* pairs of corners between two bends */

/* two corners, one on each side */
typedef struct BoltPair {
    Vec4 mSpeed;                    /* 0x00 */
    f32 mAlpha;                     /* 0x10  at the start */
    f32 mWidth;                     /* 0x14 */
} BoltPair;
CHECK_SIZEOF(BoltPair, 0x18);

typedef struct Bolt {
    Actor mActor;                   /* 0x00 */
    Prim* mPrim;                    /* 0x30 */
    s32 mCorners;                   /* 0x34  how many */
    f32 mTime;                      /* 0x38 */
    f32 mWait;                      /* 0x3C  before it fades */
    f32 mLife;                      /* 0x40  from then on */
    s32 mPhase;                     /* 0x44 */
    BoltPair mPairs[1];             /* 0x48  as many as it takes */
} Bolt;
CHECK_SIZEOF(Bolt, 0x60);

enum { kBoltStands, kBoltFades, kBoltOver };

/* across a way and the camera's: a vector of this length to the side */
static void SideOf(register Vec4* to, const register Vec4* way, register f32 length) {
#ifdef __MWERKS__
    register f32 swapped;
    const register Vec4* camera = &gChannels[0].mCamera.mRow[2];
    register f32 half = 0.5f, three = 3.0f;

    asm {
        psq_l f2, 0(way), 0, 0
        psq_l f4, 0(camera), 0, 0
        lfs f3, 8(way)
        ps_merge10 swapped, f4, f4
        lfs f5, 8(camera)
        ps_muls0 f7, f4, f2
        ps_mul f6, f3, f4
        ps_msub f7, f2, swapped, f7
        ps_msub f6, f2, f5, f6
        ps_merge01 f7, f6, f7
        ps_merge10 f6, f6, f6
        ps_neg f7, f7
        ps_mul f2, f6, f6
        ps_mul f3, f7, f7
        ps_sum0 f2, f2, f2, f2
        ps_sum0 f2, f2, f2, f3
        frsqrte f3, f2
        fmuls f4, f3, f3
        fmuls f5, f3, half
        fnmsubs f4, f2, f4, three
        fmuls f3, f4, f5
        fmuls f3, f3, length
        ps_muls0 f6, f6, f3
        ps_muls0 f7, f7, f3
        psq_st f6, 0(to), 1, 0
        psq_st f7, 4(to), 0, 0
    }
#else
    const Vec4* camera = &gChannels[0].mCamera.mRow[2];
    f32 x = fmaf(way->y, camera->z, -(way->z * camera->y));
    f32 y = fmaf(way->x, camera->z, -(way->z * camera->x));
    f32 z = fmaf(way->y, camera->x, -(camera->y * way->x));
    f32 xx = x * x, yy = y * y, zz = z * z;
    f32 square = xx + yy + zz;
    f64 guess = __builtin_ppc_frsqrte(square);
    f32 part = -fmaf(square, (f32)(guess * guess), -3.0f);
    f32 root = part * (f32)(guess * 0.5f) * length;

    to->x = x * root;
    to->y = y * -root;
    to->z = z * -root;
#endif
    to->w = 0.0f;
}

static void BoltUpdate(Bolt* self) {
    Prim* prim = self->mPrim;
    BoltPair* pair = self->mPairs;
    s32 i, k;
    Vec4* point;
    Vec4* before;
    PrimVertex* vertex;

    prim->mBuffer ^= 1;
    point = prim->mPoints[prim->mBuffer];
    before = prim->mPoints[1 - prim->mBuffer];
    vertex = prim->mVertices[prim->mBuffer];
    self->mTime += 5.0f * lbl_7F47E5D0;
    switch (self->mPhase) {
    case kBoltStands:
        if (self->mWait < self->mTime) {
            self->mPhase = kBoltFades;
            self->mTime = 0.0f;
        }
        break;
    case kBoltFades:
        for (i = 0; i < self->mCorners / 2; i++) {
            Vec4 step;
            s32 alpha = pair->mAlpha * (1.0f - self->mTime / self->mLife);

            if ((s16)alpha < 0) {
                alpha = 0;
            }
            PairScale(&step, &pair->mSpeed, lbl_7F47E5D0);
            for (k = 0; k < 2; k++) {
                PairAdd(point, before, &step);
                vertex->a = alpha;
                point++;
                before++;
                vertex++;
            }
            pair++;
        }
        if (self->mLife < self->mTime) {
            self->mPhase = kBoltOver;
        }
        break;
    case kBoltOver:
        ActorEnd(self);
        break;
    }
}

static void BoltEnd(Bolt* self) {
    if (self->mPrim != NULL) {
        PrimDelete(self->mPrim);
    }
}

static s32 BoltInit(Bolt* self, const Matrix* at, const Vec4* to, f32 bend, f32 width, u32 color) {
    Vec4 way;                               /* also the side of the pair before */
    Vec4 last;                              /* the bend before a part */
    f32 length;
    Vec4 place;                             /* and the one behind it */
    Vec4 lastOff;                           /* how far the two are out of the arch */
    Vec4 off;
    Vec4 side;
    f32 step;
    f32 part;
    f32 jitter;
    s32 i;
    Prim* prim;
    s32 k;
    s32 n;
    Vec4 middle;
    s32 bends;
    Vec4* point;
    PrimVertex* vertex;
    BoltPair* pair;
    s16 u;
    Texture* texture;

    texture = TextureFind(0x606825);
    prim = PrimNew(0xA0002, self->mCorners / (2 * kParts), 2 * kParts, 0);
    self->mPrim = prim;
    if (texture == NULL || prim == NULL) {
        return -1;
    }
    prim->mFlags |= 0xE000;
    PrimSetTexture(prim, texture);
    prim->mAlpha = 0x48;
    PairSubtract(&way, to, &at->mRow[3]);
    length = sqrtf(PSVECDotProduct(&way, &way));
    last = at->mRow[3];
    point = prim->mPoints[0];
    lastOff = lbl_7F493220;
    vertex = prim->mVertices[0];
    jitter = 0.015f * length;
    pair = self->mPairs;
    bends = self->mCorners / (2 * kParts);
    for (i = 0; i < bends; i++) {
        part = (f32)(i + 1) / (f32)bends;
        PairSubtract(&place, to, &at->mRow[3]);
        PairScale(&place, &place, part);
        PairAdd(&place, &place, &at->mRow[3]);
        PairScale(&way, &at->mRow[2], length * bend * sinf(PI * part));
        PairAdd(&place, &place, &way);
        if (i != bends - 1) {
            PairRandomOnBall(&off, jitter);
            PairAdd(&place, &place, &off);
        } else {
            off = lbl_7F493220;
        }
        place.w = 1.0f;
        for (k = 0; k < kParts; k++) {
            u = 4096.0f * (0.1f * PairRandom01() + 0.4f);
            step = k / 4.0f;
            PairSubtract(&middle, &place, &last);
            PairScale(&middle, &middle, step);
            PairAdd(&middle, &middle, &last);
            if (k == 0 && i != 0) {
                /* the same place as the last pair's: both now stand between the two sides */
                pair->mSpeed = pair[-1].mSpeed;
                pair->mAlpha = pair[-1].mAlpha;
                pair->mWidth = pair[-1].mWidth;
                PairSubtract(&way, &place, &last);
                SideOf(&way, &way, pair->mWidth);
                if (way.y < 0.0f) {
                    PairScale(&way, &way, -1.0f);
                }
                PairAdd(&side, &side, &way);
                PairSubtract(&point[-2], &middle, &side);
                PairAdd(&point[-1], &middle, &side);
            } else {
                PairScale(&pair->mSpeed, &lastOff, 1.0f - step);
                PairScale(&way, &off, step);
                PairAdd(&pair->mSpeed, &pair->mSpeed, &way);
                PairScale(&pair->mSpeed, &pair->mSpeed, 0.03f * PairRandom01() + 0.01f);
                if (PairRandom() % 5 == 0) {
                    PairScale(&pair->mSpeed, &pair->mSpeed, -1.0f);
                }
                pair->mAlpha = (f32)(color >> 24) * (0.3f * PairRandom01() + 0.7f);
                pair->mWidth = width * (0.6f * PairRandom01() + 0.4f);
                PairSubtract(&way, &place, &last);
                SideOf(&side, &way, pair->mWidth);
                if (side.y < 0.0f) {
                    PairScale(&side, &side, -1.0f);
                }
            }
            for (n = 0; n < 2; n++) {
                if (n != 0) {
                    PairAdd(point, &middle, &side);
                } else {
                    PairSubtract(point, &middle, &side);
                }
                vertex->r = (s16)(color & 0xFF);
                vertex->g = (s16)(color >> 8 & 0xFF);
                vertex->b = (s16)(color >> 16 & 0xFF);
                vertex->a = (s32)pair->mAlpha;
                vertex->u = u;
                if (n != 0) {
                    vertex->v = 0xCCC;
                } else {
                    vertex->v = 0x333;
                }
                vertex->q = 0x1000;
                if (i != 0 || k != 0) {
                    vertex->mFlags = 0xFFF;
                } else {
                    vertex->mFlags = 0x8FFF;
                }
                point++;
                vertex++;
            }
            pair++;
        }
        last = place;
        lastOff = off;
    }
    memcpy(prim->mPoints[1], prim->mPoints[0], self->mCorners * sizeof(Vec4));
    memcpy(prim->mVertices[1], prim->mVertices[0], self->mCorners * sizeof(PrimVertex));
    return 0;
}

void* NewBolt(const Matrix* at, const Vec4* to, s32 count, f32 bend, f32 width, f32 wait, f32 life, u32 color) {
    Bolt* self = ActorNew(6, kActorNoLowMemory, count * (kParts * sizeof(BoltPair)) + (sizeof(Bolt) - sizeof(BoltPair)), 0);

    if (self != NULL) {
        ActorSetFuncs(self, (ActorFunc)BoltUpdate, (ActorFunc)BoltEnd);
        self->mActor.mFlags |= 0x80;
        self->mActor.mSibling = NULL;
        self->mActor.mOwner = NULL;
        self->mActor.mChild = NULL;
        self->mActor.mMessage = ActorDefaultMessage;
        self->mCorners = count * (2 * kParts);
        self->mTime = 0.0f;
        self->mWait = wait;
        self->mLife = life;
        self->mPhase = kBoltStands;
        if (BoltInit(self, at, to, bend, width, color) < 0) {
            ActorEnd(self);
            return NULL;
        }
    }
    return self;
}
