#include "Engine/Actor.h"
#include "Engine/Matrix.h"
#include "Engine/Prim.h"
#include "Engine/System.h"
#include "Engine/Texture.h"
#include "Engine/Vector.h"
#include "Game/PointWake.h"
#include "Game/Situation.h"
#include "Game/Status.h"
#include "Game/Wake.h"
#include "Runtime/String.h"
#include "Sdk/MTX.h"

/* Waves on the water behind a point that somebody else moves. Game/Wake.c with fixed numbers and without a script. */

enum {
    kTrail = 32,
    kPieces = 4,
    kPieceWaves = 16,
    kWaveCorners = 4,
    kPieceCorners = kPieceWaves * kWaveCorners,
    kPortions = 4,                  /* the prims are gone through in four portions of kPieces pieces */
    kPortionWaves = kPieces * kPieceWaves,
    kPortionCorners = kPieces * kPieceCorners
};

typedef struct PointWake {
    Actor mActor;                   /* 0x00 */
    s32 mName;                      /* 0x30  nobody reads it */
    s32 mNumber;                    /* 0x34  how many wakes there were before it */
    f32 mAbove;                     /* 0x38  waves are made when it is at most this much above the water */
    f32 mBelow;                     /* 0x3C  or below it */
    s32 mFrame;                     /* 0x40 */
    s32 mNext;                      /* 0x44  the next wave to be used */
    Vec4* mAt;                      /* 0x48  the point */
    Vec4 mTrail[kTrail];            /* 0x4C  where it was, the newest first */
    Vec4 mSteps[kPortions * kPortionCorners];   /* 0x24C  what the corners move in a frame */
    Prim* mPrim;                    /* 0x424C */
    Prim* mDarker;                  /* 0x4250  the same, a little beside it */
} PointWake;
CHECK_OFFSETOF(PointWake, mSteps, 0x24C);
CHECK_SIZEOF(PointWake, 0x4254);

static void PointWakeAdd(PointWake* self, Vec4* at, Vec4* way, s32 buffer, f32 speed) {
    Vec4 step;
    Vec4 across;
    Vec4 side;
    Vec4 left;
    Vec4 right;
    Vec4 place = *at;
    Prim* prim;
    Prim* darker;
    Vec4* points;
    Vec4* darkerPoints;
    Vec4* steps;
    PrimVertex* vertices;
    PrimVertex* darkerVertices;
    f32 random;
    s32 next;
    s32 alpha;

    if (place.y < lbl_80556DEC - self->mBelow || place.y > lbl_80556DEC + self->mAbove || ((gFrames & 1) && gWakeCount != 0)) {
        if (gWakeEverywhere != 0 && self->mNumber == gFrames % gWakeCount) {
            place = gWakePlace;
            step = *way;
        } else {
            return;
        }
    } else if (place.y < lbl_80556DEC) {
        PSVEC4Scale(way, &step, (lbl_80556DEC - place.y) / self->mBelow);
    } else {
        PSVEC4Scale(way, &step, (place.y - lbl_80556DEC) / self->mAbove);
    }
    if (speed > 200.0f) {
        speed = 200.0f;
    }
    prim = self->mPrim;
    darker = self->mDarker;
    random = RandomBothWays();
    across.x = step.x - random * step.z;
    across.y = 0.0f;
    across.z = step.z + random * step.x;
    across.w = 1.0f;
    VecNormalize(&across, &across);
    PSVEC4Scale(&across, &across, 0.75f * speed);
    side.x = 0.5f * -across.z;
    side.y = 0.0f;
    side.z = 0.5f * across.x;
    left.x = across.x + side.x;
    left.y = 0.0f;
    left.z = across.z + side.z;
    right.x = across.x - side.x;
    right.y = 0.0f;
    right.z = across.z - side.z;
    PSVEC4Scale(&side, &side, 0.25f);
    points = prim->mPoints[buffer];
    darkerPoints = darker->mPoints[buffer];
    vertices = prim->mVertices[buffer];
    darkerVertices = darker->mVertices[buffer];
    steps = self->mSteps;
    next = self->mNext * kWaveCorners;
    self->mNext++;
    self->mNext = self->mNext < kPortions * kPortionWaves ? self->mNext : 0;
    steps += next;
    points += next;
    darkerPoints += next;
    vertices += next;
    darkerVertices += next;
    PSVEC4Scale(&left, steps++, 0.06f);
    PSVEC4Scale(&left, steps++, 0.1f);
    PSVEC4Scale(&right, steps++, 0.06f);
    PSVEC4Scale(&right, steps, 0.1f);
    alpha = 32.0f * (0.5f + 0.5f * speed / 200.0f);
    vertices[0].a = alpha;
    vertices[1].a = alpha;
    vertices[2].a = alpha;
    vertices[3].a = alpha;
    darkerVertices[0].a = alpha;
    darkerVertices[1].a = alpha;
    darkerVertices[2].a = alpha;
    darkerVertices[3].a = alpha;
    across.x = place.x;
    across.y = lbl_80556DEC;
    across.z = place.z;
    PSVEC4Add(&across, &side, points);
    PSVEC4Add(points, &left, points);
    *darkerPoints++ = *points++;
    PSVEC4Add(&across, &side, points);
    PSVEC4Add(points, &left, points);
    *darkerPoints++ = *points++;
    PSVEC4Subtract(&across, &side, points);
    PSVEC4Add(points, &right, points);
    *darkerPoints++ = *points++;
    PSVEC4Subtract(&across, &side, points);
    PSVEC4Add(points, &right, points);
    *darkerPoints++ = *points++;
}

#define MOVE(n)                                     \
    point->x = point->x + step[n].x;                \
    point->y = lbl_80556DEC;                        \
    point->z = point->z + step[n].z;                \
    PSVEC4Add(point++, &way, darkerPoint++)

static void PointWakeUpdate(PointWake* self) {
    Vec4* step;
    Vec4* darkerPoint;
    Vec4* newer;
    Vec4* point;
    Vec4* older;
    Prim* prim;
    Prim* darker;
    s32 j;
    Vec4* points;
    Vec4* darkerPoints;
    Vec4* from;
    PrimVertex* vertex;
    PrimVertex* vertices;
    PrimVertex* darkerVertices;
    PrimVertex* fromVertices;
    s32 i, k, frame, buffer;
    Vec4 way;

    prim = self->mPrim;
    darker = self->mDarker;
    PrimUseTexture(prim, gTextureSet);
    PrimUseTexture(darker, gTextureSet);
    prim->mHidden &= ~0x3000;
    darker->mHidden &= ~0x3000;
    prim->mBuffer ^= 1;
    darker->mBuffer ^= 1;
    buffer = prim->mBuffer;
    frame = self->mFrame;
    points = prim->mPoints[buffer];
    darkerPoints = darker->mPoints[buffer];
    from = prim->mPoints[1 - buffer];
    vertices = prim->mVertices[buffer];
    darkerVertices = darker->mVertices[buffer];
    fromVertices = prim->mVertices[1 - buffer];
    step = self->mSteps;
    for (i = 0; i < kPortions; i++) {
        memcpy(points, from, kPortionCorners * sizeof(Vec4));
        memcpy(vertices, fromVertices, kPortionCorners * sizeof(PrimVertex));
        point = points;
        darkerPoint = darkerPoints;
        vertex = vertices;
        for (k = 0; k < kPortionWaves; k++) {
            if (vertex->a != 0) {
                if ((frame & 1) == 0) {
                    vertex[0].a--;
                    vertex[1].a--;
                    vertex[2].a--;
                    vertex[3].a--;
                    vertex += kWaveCorners;
                } else {
                    vertex += kWaveCorners;
                }
                PSVEC4Scale(step, &way, 2.0f);
                MOVE(0);
                MOVE(1);
                MOVE(2);
                MOVE(3);
                step += kWaveCorners;
            } else {
                point[1] = point[0];
                point[2] = point[0];
                point[3] = point[0];
                darkerPoint[0] = point[0];
                darkerPoint[1] = point[0];
                darkerPoint[2] = point[0];
                darkerPoint[3] = point[0];
                point += kWaveCorners;
                darkerPoint += kWaveCorners;
                vertex += kWaveCorners;
                step += kWaveCorners;
            }
            frame++;
        }
        memcpy(darkerVertices, vertices, kPortionCorners * sizeof(PrimVertex));
        points += kPortionCorners;
        darkerPoints += kPortionCorners;
        from += kPortionCorners;
        vertices += kPortionCorners;
        darkerVertices += kPortionCorners;
        fromVertices += kPortionCorners;
    }
    self->mTrail[0] = *self->mAt;
    self->mFrame++;
    if (SnakeStatus(0x1000, 0) && SnakeStatus(1, 0)) {
        return;
    }
    newer = &self->mTrail[kTrail - 2];
    older = &self->mTrail[kTrail - 1];
    for (j = 0; j < kTrail - 1; j++) {
        PSVEC4Subtract(newer, older, &way);
        *older = *newer;
        if (j % 12 == 0) {
            f32 speed, angle, size;

            speed = (0.3f + 0.7f * (j / 32.0f)) * (6.0f * VecLength(&way));
            if (speed < 10.0f) {
                angle = 2.0f * 3.1415937f * Random01();

                way.x = sinf(angle);
                way.y = 0.0f;
                way.z = cosf(angle);
                PointWakeAdd(self, newer, &way, buffer, 75.0f + 0.25f * (100.0f * Random01()));
            } else {
                if ((Random() >> 8) & 1) {
                    angle = 2.0f * 3.1415937f * Random01();
                    size = 0.5f * (way.x > way.z ? way.x : way.z);
                    way.x = size * sinf(angle);
                    way.y = 0.0f;
                    way.z = size * cosf(angle);
                }
                PointWakeAdd(self, newer, &way, buffer, 100.0f + speed);
            }
        }
        newer--;
        older--;
    }
}

static void PointWakeEnd(PointWake* self) {
    self->mPrim = fn_7F1C6BB4(self->mPrim);
    self->mDarker = fn_7F1C6BB4(self->mDarker);
    gWakeEverywhere = 0;
    if (--gWakeCount < 0) {
        gWakeCount = 0;
    }
}

#define VERTEX(n, tu, tv, flags)  \
    vertices[n].u = tu;           \
    vertices[n].v = tv;           \
    vertices[n].q = 0x1000;       \
    vertices[n].mFlags = flags;   \
    vertices[n].r = 0x60;         \
    vertices[n].g = 0x60;         \
    vertices[n].b = 0x60;         \
    vertices[n].a = 0

static void PointWakeMakePrim(PointWake* self, Prim* prim, Texture* texture, s32 isDarker) {
    Vec4* points0;
    Vec4* points1;
    PrimVertex* vertices0;
    PrimVertex* vertices1;
    s32 i;

    PrimSetTexture(prim, texture);
    if (isDarker) {
        prim->mPriority = -3000;
        prim->mAlpha = 0x42;
    } else {
        prim->mPriority = 3000;
        prim->mAlpha = 0x48;
    }
    prim->mBuffer = 0;
    points0 = prim->mPoints[0];
    points1 = prim->mPoints[1];
    vertices0 = prim->mVertices[0];
    vertices1 = prim->mVertices[1];
    for (i = 0; i < kPortions; i++) {
        Vec4* points = points0;
        PrimVertex* vertices = vertices0;
        s32 k;

        for (k = 0; k < kPortionWaves; k++) {
            points[0] = lbl_7F493220;
            points[1] = lbl_7F493220;
            points[2] = lbl_7F493220;
            points[3] = lbl_7F493220;
            points += kWaveCorners;
            VERTEX(0, 0, 0, 0x8FFF);
            VERTEX(1, 0x1000, 0, 0x8FFF);
            VERTEX(2, 0, 0x1000, 0xFFF);
            VERTEX(3, 0x1000, 0x1000, 0xFFF);
            vertices += kWaveCorners;
        }
        memcpy(vertices1, vertices0, kPortionCorners * sizeof(PrimVertex));
        memcpy(points1, points0, kPortionCorners * sizeof(Vec4));
        points0 += kPortionCorners;
        points1 += kPortionCorners;
        vertices0 += kPortionCorners;
        vertices1 += kPortionCorners;
    }
}

static s32 PointWakeInit(PointWake* self, s32 name, Vec4* at) {
    Texture* texture;
    Prim* prim;

    self->mAt = at;
    self->mName = name;
    texture = TextureFind(0xC4C645);
    prim = self->mPrim = PrimNew(0xB0002, kPieces * kPortions, kPieceCorners, 0);
    if (prim == NULL) {
        return -1;
    }
    PointWakeMakePrim(self, prim, texture, 0);
    prim = self->mDarker = PrimNew(0xB0002, kPieces * kPortions, kPieceCorners, 0);
    if (prim == NULL) {
        return -1;
    }
    PointWakeMakePrim(self, prim, texture, 1);
    self->mFrame = 0;
    self->mNext = 0;
    return 0;
}

void* NewPointWake(s32 name, Vec4* at) {
    PointWake* self = ActorNew(6, kActorNoLowMemory, sizeof(PointWake), 0);

    if (self != NULL) {
        ActorSetFuncs(self, (ActorFunc)PointWakeUpdate, (ActorFunc)PointWakeEnd);
        self->mActor.mFlags |= 0x80;
        self->mActor.mSibling = NULL;
        self->mActor.mOwner = NULL;
        self->mActor.mChild = NULL;
        self->mActor.mMessage = ActorDefaultMessage;
        self->mAbove = 100.0f;
        self->mBelow = 2000.0f;
        self->mNumber = gWakeCount;
        gWakeCount++;
        if (PointWakeInit(self, name, at) < 0) {
            ActorEnd(self);
            return NULL;
        }
    }
    return self;
}
