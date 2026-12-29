#include "Engine/Actor.h"
#include "Engine/Channel.h"
#include "Engine/Light.h"
#include "Engine/Prim.h"
#include "Engine/Scratchpad.h"
#include "Engine/Transform.h"
#include "Engine/Vector.h"
#include "Game/Effects.h"
#include "Game/ElectricArc.h"
#include "Game/Ground.h"
#include "Game/Map.h"
#include "Game/Walls.h"
#include "Runtime/String.h"

/* An electric arc that starts at one place and feels its way around another: a jagged line of 64 pieces, drawn three times as strips that
 * are turned against each other. It takes a new way every few frames, or when it meets no wall. */

enum { kStrips = 4, kStripQuads = 16, kPieces = kStrips * kStripQuads };

typedef struct ElectricArc {
    Actor mActor;                   /* 0x000 */
    Vec4* mFrom;                    /* 0x030  somebody else's */
    Vec4* mTo;                      /* 0x034 */
    Vec4 mEnd;                      /* 0x038 */
    Vec4 mSpeed;                    /* 0x048  the end's */
    f32 mReach;                     /* 0x058  so far from mTo it ends */
    f32 mWidth;                     /* 0x05C  0: a hundredth of its length */
    s32 mSpreads;                   /* 0x060  the second and the third strip part from the first */
    s32 mFrames;                    /* 0x064 */
    s32 mMeetsWall;                 /* 0x068 */
    s32 mTime;                      /* 0x06C  until its shape is a new one */
    s32 mIsNew;                     /* 0x070  its way is new in this frame: it is brighter */
    s16 mTurn;                      /* 0x074  about itself */
    Vec4 mPoints[kPieces + 1];      /* 0x078  along z; w is used up in between */
    Prim* mPrims[3];                /* 0x488 */
    s32 mSecondStart;               /* 0x494  where the second strip leaves the first */
    s32 mThirdStart;                /* 0x498 */
    s32 mNumber;                    /* 0x49C */
} ElectricArc;
CHECK_SIZEOF(ElectricArc, 0x4A0);

#define PI 3.1415937f
#define ANGLE(radians) ((s32)(4096.0f * (radians) / (2.0f * PI)) & 0xFFF)
#define RADIANS(angle) (2.0f * PI * (angle) / 4096.0f)

static s32 sCount;                  /* 80573020  of the arcs made: only the last one gives light */

static void ElectricArcChoose(ElectricArc* self) {
    self->mSecondStart = (u32)Random() % 64 / 4 + 48;
    self->mThirdStart = (u32)Random() % 64 * 3 / 4 + 16;
}

/* Puts the point in the middle beside the line between two others, then does the same with both halves. */
static void ElectricArcBend(Vec4* points, s32 from, s32 to) {
    s32 count = to - from;

    if (count > 1) {
        s32 between = from + count / 2;
        Vec4* first = &points[from];
        Vec4* last = &points[to];
        Vec4* middle = &points[between];
        f32 angle;

        first->w = last->y - first->y;
        last->w = last->z - first->z;
        middle->w = 0.25f * last->w * RandomBothWays();
        angle = asinf(first->w / last->w);
        angle = RADIANS(ANGLE(angle));
        middle->x = first->x + 0.5f * (last->x - first->x) + middle->w * RandomBothWays();
        middle->y = first->y + 0.5f * first->w + middle->w * cosf(angle);
        middle->z = first->z + 0.5f * last->w - middle->w * sinf(angle);
        ElectricArcBend(points, from, between);
        ElectricArcBend(points, between, to);
    }
}

static void ElectricArcShake(Vec4* points, s32 from, s32 to) {
    s32 count = to - from;

    if (count > 1) {
        s32 between = from + count / 2;
        Vec4* middle = &points[between];

        middle->x += 0.01f * middle->x * Random01();
        middle->y += 0.05f * middle->y * Random01();
        ElectricArcShake(points, from, between);
        ElectricArcShake(points, between, to);
    }
}

static void ElectricArcSmooth(Vec4* points, s32 count) {
    Vec4* before;
    Vec4* point;
    Vec4* after;

    before = after = point = points;
    after += 2;
    point++;
    count -= 2;
    while (--count > 0) {
        point->x = (before->x + after->x) * 0.5f;
        point->y = (before->y + after->y) * 0.5f;
        before++;
        after++;
        point++;
    }
}

static void ElectricArcUpdate(ElectricArc* self) {
    Angles turn;
    Vec4 way;
    PrimVertex* first;
    Vec4* points;
    PrimVertex* second;
    Vec4* at;
    Vec4* to;
    PrimVertex* third;
    s32 buffer, i, j, count;
    f32 width, length, spread;

    PrimUseTexture(self->mPrims[0], gTextureSet);
    PrimUseTexture(self->mPrims[1], gTextureSet);
    PrimUseTexture(self->mPrims[2], gTextureSet);
    self->mPrims[0]->mBuffer ^= 1;
    self->mPrims[1]->mBuffer ^= 1;
    self->mPrims[2]->mBuffer ^= 1;
    buffer = self->mPrims[0]->mBuffer;
    points = self->mPoints;
    points[0].x = 0.0f;
    points[0].y = 0.0f;
    points[0].z = 0.0f;
    points[kPieces].x = 0.0f;
    points[kPieces].y = 0.0f;
    self->mEnd.x += self->mSpeed.x;
    self->mEnd.y += self->mSpeed.y;
    self->mEnd.z += self->mSpeed.z;
    way.x = self->mEnd.x - self->mTo->x;
    way.y = self->mEnd.y - self->mTo->y;
    way.z = self->mEnd.z - self->mTo->z;
    length = VecLength(&way);
    if ((Random() & 0x1F) == 0 || length > 0.5f * self->mReach || self->mMeetsWall == 0) {
        self->mIsNew = 1;
        self->mTime = (Random() & 0xF) + 16;
        self->mTurn = Random() & 0xFFF;
        self->mSpeed.x = 0.005f * (length * RandomBothWays());
        self->mSpeed.y = 0.005f * (length * RandomBothWays());
        self->mSpeed.z = 0.005f * (length * RandomBothWays());
        turn.x = Random() & 0xFFF;
        turn.y = Random() & 0x7FF;
        turn.z = 0;
        way.x = 0.0f;
        way.y = 0.0f;
        way.z = self->mReach;
        TransformMake(self->mTo, &turn);
        TransformPoints(&way, &self->mEnd, 1);
        self->mMeetsWall = fn_7F10B744(MapsGrounds(gTextureSet), self->mFrom, &self->mEnd, 5, 16, 16);
        if (self->mMeetsWall) {
            fn_7F10B7C4(&self->mEnd);
        }
        way.x = self->mEnd.x - self->mFrom->x;
        way.y = self->mEnd.y - self->mFrom->y;
        way.z = self->mEnd.z - self->mFrom->z;
        width = VecLength(&way);
        if (width < 10.0f) {
            width = 10.0f;
        }
        points[kPieces].z = width;
        ElectricArcBend(points, 0, kPieces);
        ElectricArcChoose(self);
    } else {
        self->mIsNew = 0;
        self->mMeetsWall = fn_7F10B744(MapsGrounds(gTextureSet), self->mFrom, &self->mEnd, 5, 16, 16);
        if (self->mMeetsWall) {
            fn_7F10B7C4(&self->mEnd);
        }
        way.x = self->mEnd.x - self->mFrom->x;
        way.y = self->mEnd.y - self->mFrom->y;
        way.z = self->mEnd.z - self->mFrom->z;
        width = VecLength(&way);
        if (width < 10.0f) {
            width = 10.0f;
        }
        points[kPieces].z = width;
        if ((Random() & 0x1F) == 0 || self->mTime < 0) {
            self->mTime = (Random() & 0xF) + 16;
            ElectricArcBend(points, 0, kPieces);
            ElectricArcChoose(self);
        } else {
            self->mTime--;
            ElectricArcShake(points, 0, kPieces);
            ElectricArcSmooth(points, kPieces);
        }
    }
    fn_7F1C6BF4(self->mFrom, &self->mEnd, &turn);
    self->mTurn += 4;
    turn.z = self->mTurn;
    spread = 0.25f * width;
    if (self->mWidth <= 0.0f) {
        width *= 0.01f;
    } else {
        width = self->mWidth;
    }
    width *= 0.5f;
    way.z = way.y = way.x = width;

    /* the game's mistake: one byte of the last point, not all of it */
    points = (Vec4*)&gScratchpad[0x2000];
    memcpy(points, self->mPoints, kPieces * sizeof(Vec4) + 1);
    TransformMake(self->mFrom, &turn);
    TransformPoints(points, points, kPieces + 1);
    at = points;
    to = self->mPrims[0]->mPoints[buffer];
    for (i = kStrips; i > 0; i--) {
        for (j = kStripQuads; j > 0; j--) {
            to[0].x = at[0].x;
            to[0].y = at[0].y;
            to[0].z = at[0].z;
            to[1].x = at[0].x + width;
            to[1].y = at[0].y;
            to[1].z = at[0].z;
            to[2].x = at[1].x;
            to[2].y = at[1].y;
            to[2].z = at[1].z;
            to[3].x = at[1].x + width;
            to[3].y = at[1].y;
            to[3].z = at[1].z;
            to += 4;
            at++;
        }
    }

    if (self->mSpreads) {
        memcpy(points, self->mPoints, kPieces * sizeof(Vec4) + 1);
        at = &points[self->mSecondStart];
        count = kPieces + 1 - self->mSecondStart;
        for (i = 0; i < count; i++) {
            at->x += spread * i / count;
            at++;
        }
        TransformMake(self->mFrom, &turn);
        TransformPoints(points, points, kPieces + 1);
    }
    at = points;
    to = self->mPrims[1]->mPoints[buffer];
    for (i = kStrips; i > 0; i--) {
        for (j = kStripQuads; j > 0; j--) {
            to[0].x = at[0].x;
            to[0].y = at[0].y;
            to[0].z = at[0].z;
            to[1].x = at[0].x;
            to[1].y = at[0].y + width;
            to[1].z = at[0].z;
            to[2].x = at[1].x;
            to[2].y = at[1].y;
            to[2].z = at[1].z;
            to[3].x = at[1].x;
            to[3].y = at[1].y + width;
            to[3].z = at[1].z;
            to += 4;
            at++;
        }
    }

    if (self->mSpreads) {
        spread *= 0.5f;
        memcpy(points, self->mPoints, kPieces * sizeof(Vec4) + 1);
        at = &points[self->mThirdStart];
        count = kPieces + 1 - self->mThirdStart;
        for (i = 0; i < count; i++) {
            at->y += spread * i / count;
            at++;
        }
        TransformMake(self->mFrom, &turn);
        TransformPoints(points, points, kPieces + 1);
    }
    to = self->mPrims[2]->mPoints[buffer];
    for (i = kStrips; i > 0; i--) {
        for (j = kStripQuads; j > 0; j--) {
            to[0].x = points[0].x + width;
            to[0].y = points[0].y;
            to[0].z = points[0].z;
            to[1].x = points[0].x;
            to[1].y = points[0].y + width;
            to[1].z = points[0].z + width;
            to[2].x = points[1].x + width;
            to[2].y = points[1].y;
            to[2].z = points[1].z;
            to[3].x = points[1].x;
            to[3].y = points[1].y + width;
            to[3].z = points[1].z + width;
            to += 4;
            points++;
        }
    }

    first = self->mPrims[0]->mVertices[buffer];
    second = self->mPrims[1]->mVertices[buffer];
    third = self->mPrims[2]->mVertices[buffer];
    if (self->mIsNew) {
        if (self->mNumber == sCount) {
            LightAddPoint(&self->mEnd, 500.0f, 1000.0f, 0x60C030, 0x300);
        }
        for (i = kPieces; i > 0; i--) {
            s32 alpha = i * 128 / kPieces;

            first[0].a = second[0].a = third[0].a = alpha;
            first[1].a = second[1].a = third[1].a = alpha;
            first[2].a = second[2].a = third[2].a = alpha;
            first[3].a = second[3].a = third[3].a = alpha;
            third += 4;
            second += 4;
            first += 4;
        }
    } else if (self->mTime > 16) {
        for (i = 0; i < kPieces; i++) {
            first[0].a = second[0].a = third[0].a = 128;
            first[1].a = second[1].a = third[1].a = 128;
            first[2].a = second[2].a = third[2].a = 128;
            first[3].a = second[3].a = third[3].a = 128;
            third += 4;
            second += 4;
            first += 4;
        }
    } else {
        s32 alpha = self->mTime * 128 / 16;

        for (i = 0; i < kPieces; i++) {
            first[0].a = second[0].a = third[0].a = alpha;
            first[1].a = second[1].a = third[1].a = alpha;
            first[2].a = second[2].a = third[2].a = alpha;
            first[3].a = second[3].a = third[3].a = alpha;
            third += 4;
            second += 4;
            first += 4;
        }
    }
    if (self->mFrames > 0) {
        self->mFrames--;
    } else {
        ActorEnd(self);
    }
}

static void ElectricArcEnd(ElectricArc* self) {
    self->mPrims[0] = fn_7F1C6BB4(self->mPrims[0]);
    self->mPrims[1] = fn_7F1C6BB4(self->mPrims[1]);
    self->mPrims[2] = fn_7F1C6BB4(self->mPrims[2]);
}

#define SET_VERTEX(n, U, V, FLAGS)                                                                                                      \
    vertex0[n].u = U;                                                                                                                   \
    vertex1[n].u = U;                                                                                                                   \
    vertex0[n].v = V;                                                                                                                   \
    vertex1[n].v = V;                                                                                                                   \
    vertex0[n].q = 0x1000;                                                                                                              \
    vertex1[n].q = 0x1000;                                                                                                              \
    vertex0[n].mFlags = FLAGS;                                                                                                          \
    vertex1[n].mFlags = FLAGS;                                                                                                          \
    vertex0[n].r = 0x30;                                                                                                                \
    vertex1[n].r = 0x30;                                                                                                                \
    vertex0[n].g = 0xC0;                                                                                                                \
    vertex1[n].g = 0xC0;                                                                                                                \
    vertex0[n].b = 0x60;                                                                                                                \
    vertex1[n].b = 0x60;                                                                                                                \
    vertex0[n].a = 0x80;                                                                                                                \
    vertex1[n].a = 0x80

static void ElectricArcSetPrim(ElectricArc* self, Prim* prim, Texture* texture) {
    Vec4* point0;
    Vec4* point1;
    PrimVertex* vertex0;
    PrimVertex* vertex1;
    s32 i, j;

    PrimSetTexture(prim, texture);
    prim->mAlpha = 0x48;
    point0 = prim->mPoints[0];
    point1 = prim->mPoints[1];
    for (i = 0; i < kStrips; i++) {
        for (j = 0; j < kStripQuads * 4; j++) {
            *point0++ = *self->mFrom;
            *point1++ = *self->mFrom;
        }
    }
    vertex0 = prim->mVertices[0];
    vertex1 = prim->mVertices[1];
    for (i = 0; i < kStrips; i++) {
        for (j = 0; j < kStripQuads; j++) {
            SET_VERTEX(0, 0, 0, 0x8FFF);
            SET_VERTEX(1, 0x1000, 0, 0x8FFF);
            SET_VERTEX(2, 0, 0x1000, 0xFFF);
            SET_VERTEX(3, 0x1000, 0x1000, 0xFFF);
            vertex0 += 4;
            vertex1 += 4;
        }
    }
}

static s32 ElectricArcInit(ElectricArc* self, Vec4* from, Vec4* to, s32 reach, s32 width, s32 spreads, s32 frames) {
    Vec4 way;
    Prim* prim;
    Texture* texture;
    f32 length;
    Vec4* points;

    self->mWidth = width;
    self->mSpreads = spreads;
    self->mFrom = from;
    self->mTo = to;
    self->mReach = reach;
    self->mFrames = frames;
    self->mEnd = *self->mTo;
    self->mMeetsWall = 0;
    self->mTime = 0;
    texture = TextureFind(0x6FFBF1);
    if ((prim = self->mPrims[0] = PrimNew(kPrimStrip | kPrimTextured | kPrimBlended, kStrips, kStripQuads * 4, 0)) == NULL) {
        return -1;
    }
    ElectricArcSetPrim(self, prim, texture);
    self->mPrims[0]->mFlags &= ~0x3000;
    if ((prim = self->mPrims[1] = PrimNew(kPrimStrip | kPrimTextured | kPrimBlended, kStrips, kStripQuads * 4, 0)) == NULL) {
        return -1;
    }
    ElectricArcSetPrim(self, prim, texture);
    self->mPrims[1]->mFlags &= ~0x3000;
    if ((prim = self->mPrims[2] = PrimNew(kPrimStrip | kPrimTextured | kPrimBlended, kStrips, kStripQuads * 4, 0)) == NULL) {
        return -1;
    }
    ElectricArcSetPrim(self, prim, texture);
    self->mPrims[2]->mFlags &= ~0x3000;
    way.x = self->mTo->x - self->mFrom->x;
    way.y = self->mTo->y - self->mFrom->y;
    way.z = self->mTo->z - self->mFrom->z;
    length = VecLength(&way);
    points = self->mPoints;
    points[0].x = 0.0f;
    points[0].y = 0.0f;
    points[0].z = 0.0f;
    points[kPieces].x = 0.0f;
    points[kPieces].y = 0.0f;
    points[kPieces].z = length;
    ElectricArcBend(points, 0, kPieces);
    ElectricArcChoose(self);
    self->mNumber = ++sCount;
    return 0;
}

void* fn_7F209DA0(Vec4* from, Vec4* to, s32 reach, s32 width, s32 spreads, s32 frames) {
    ElectricArc* self = ActorNew(8, kActorNoLowMemory, sizeof(ElectricArc), 0);

    if (self != NULL) {
        ActorSetFuncs(self, (ActorFunc)ElectricArcUpdate, (ActorFunc)ElectricArcEnd);
        self->mActor.mFlags |= 0x80;
        self->mActor.mSibling = NULL;
        self->mActor.mOwner = NULL;
        self->mActor.mChild = NULL;
        self->mActor.mMessage = ActorDefaultMessage;
        if (ElectricArcInit(self, from, to, reach, width, spreads, frames) < 0) {
            ActorEnd(self);
            return NULL;
        }
    }
    return self;
}
