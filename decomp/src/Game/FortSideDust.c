#include "Engine/Actor.h"
#include "Engine/Prim.h"
#include "Game/FortSideDust.h"
#include "Game/PrimMake.h"
#include "Game/PutTools.h"
#include "Sdk/MTX.h"

/* Puffs of dust that sink and spread to the sides (Game/FortSideDust.h). */

#define PI 3.1415927f

enum { kPuffs = 8, kCorners = 4 };

typedef struct FortSideDust {
    Actor mActor;                   /* 0x00 */
    Vec4 mMoves[kPuffs];            /* 0x30  x, z: half of its width; w: frames until it begins */
    f32 mFalls[kPuffs];             /* 0xB0  added to its speed downwards each frame */
    s16 mAges[kPuffs];              /* 0xD0 */
    f32 xe0_;                       /* 0xE0  500, not used */
    Prim* mPrim;                    /* 0xE4 */
    s32 mCount;                     /* 0xE8 */
    s32 mWait;                      /* 0xEC */
} FortSideDust;
CHECK_SIZEOF(FortSideDust, 0xF0);

static void DustUpdate(FortSideDust* self) {
    s32 left = 0;
    Vec4* points;
    Vec4* oldPoints;
    PrimVertex* vertices;
    PrimVertex* old;
    Vec4* move;
    f32* fall;
    s32 i;
    s16* age;
    s32 wait;
    u8 alpha;
    Prim* prim;

    if (self->mWait > 0) {
        self->mWait--;
        return;
    }
    prim = self->mPrim;
    move = self->mMoves;
    fall = self->mFalls;
    age = self->mAges;
    oldPoints = prim->mPoints[prim->mBuffer];
    old = prim->mVertices[prim->mBuffer];
    prim->mBuffer ^= 1;
    points = prim->mPoints[prim->mBuffer];
    vertices = prim->mVertices[prim->mBuffer];
    i = self->mCount;
    while (--i >= 0) {
        if (move->w > 0.0f) {
            move->w -= 1.0f;
        } else if ((vertices[0].a = old[0].a) != 0) {
            if (++*age > 40 && (*age & 7) == 0) {
                vertices[0].a--;
            }
            move->y -= *fall;
            if (move->y < -50.0f) {
                move->y = -50.0f;
            }
            points[1].x = points[0].x = 0.1f * move->x + oldPoints[0].x;
            points[1].z = points[0].z = 0.1f * move->z + oldPoints[0].z;
            points[3].x = points[2].x = oldPoints[2].x - 0.1f * move->x;
            points[3].z = points[2].z = oldPoints[2].z - 0.1f * move->z;
            points[2].y = points[0].y = oldPoints[0].y + move->y;
            points[3].y = points[1].y = 0.01f * move->y + oldPoints[1].y;
        }
        wait = move->w;
        vertices[1].a = vertices[2].a = vertices[3].a = alpha = vertices[0].a;
        left = wait + left;
        left = alpha + left;
        points += kCorners;
        oldPoints += kCorners;
        old += kCorners;
        vertices += kCorners;
        move++;
        age++;
        fall++;
    }
    if (left == 0) {
        ActorEnd(self);
    }
}

static void DustEnd(FortSideDust* self) {
    if (self->mPrim != NULL) {
        PrimDelete(self->mPrim);
    }
}

static s32 DustInit(FortSideDust* self, Vec4* from, s32 count, s32 r6, s32 wait, f32 f1, f32 speed) {
    s32 i;

    self->xe0_ = f1;
    self->mWait = wait;
    self->mCount = count > kPuffs ? kPuffs : count;
    if ((self->mPrim = fn_7F33BF18(self->mCount, 0x6695E3, 0x48, 0x107F7F7F)) == NULL) {
        return Complain("No Prim(no memory) : NewFortSideDust\n");
    }
    i = self->mCount;
    while (--i >= 0) {
        f32 angle = PI * RandomBothWays();
        Vec4 at;

        at.x = 8.0f * RandomBothWays() + from->x;
        at.y = from->y;
        at.z = 8.0f * RandomBothWays() + from->z;
        at.w = 1.0f;
        self->mMoves[i].x = 100.0f * cosf(angle);
        self->mMoves[i].y = 0.0f;
        self->mMoves[i].z = 100.0f * sinf(angle);
        self->mMoves[i].w = 0.0f;
        self->mFalls[i] = 0.1f * RandomBothWays() + speed;
        PSVEC4Add(&at, &self->mMoves[i], &self->mPrim->mPoints[0][i * kCorners]);
        PSVEC4Add(&at, &self->mMoves[i], &self->mPrim->mPoints[1][i * kCorners]);
        PSVEC4Add(&at, &self->mMoves[i], &self->mPrim->mPoints[0][i * kCorners + 1]);
        PSVEC4Add(&at, &self->mMoves[i], &self->mPrim->mPoints[1][i * kCorners + 1]);
        PSVEC4Subtract(&at, &self->mMoves[i], &self->mPrim->mPoints[0][i * kCorners + 2]);
        PSVEC4Subtract(&at, &self->mMoves[i], &self->mPrim->mPoints[1][i * kCorners + 2]);
        PSVEC4Subtract(&at, &self->mMoves[i], &self->mPrim->mPoints[0][i * kCorners + 3]);
        PSVEC4Subtract(&at, &self->mMoves[i], &self->mPrim->mPoints[1][i * kCorners + 3]);
        self->mMoves[i].w = (u32)Random() & 7;
        self->mAges[i] = 0;
    }
    return 0;
}

void* NewFortSideDust(Vec4* at, s32 count, s32 wait, f32 speed) {
    FortSideDust* self = ActorNew(6, 0x2000, sizeof(FortSideDust), 0);

    if (self != NULL) {
        ActorSetFuncs(self, (ActorFunc)DustUpdate, (ActorFunc)DustEnd);
        self->mActor.mFlags |= 0x80;
        self->mActor.mSibling = NULL;
        self->mActor.mOwner = NULL;
        self->mActor.mChild = NULL;
        self->mActor.mMessage = ActorDefaultMessage;
        if (DustInit(self, at, count, 16, wait, 500.0f, speed) < 0) {
            ActorEnd(self);
            return NULL;
        }
    }
    return self;
}
