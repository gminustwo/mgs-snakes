#include "Game/TwinTrail.h"
#include "Engine/Actor.h"
#include "Engine/Prim.h"
#include "Engine/Texture.h"
#include "Engine/Vector.h"

/* A ribbon between two moving points. Every frame each of its two edges goes on in 16 small steps, from where the point was to where it is
   now, first the way it went before, then more and more towards the point. */

#define PIECES 16
#define STEPS 16                    /* of a frame: quads of a piece */

typedef struct TwinTrail {
    Actor mActor;                   /* 0x00 */
    const Vec4* mFirst;             /* 0x30  the two points */
    const Vec4* mSecond;            /* 0x34 */
    Vec4 mFirstAt;                  /* 0x38  the ends of the edges */
    Vec4 mSecondAt;                 /* 0x48 */
    Vec4 mFirstWay;                 /* 0x58  their last steps */
    Vec4 mSecondWay;                /* 0x68 */
    f32 mKeep[STEPS];               /* 0x78  how much of its way each step keeps */
    s32 mFade;                      /* 0xB8 */
    s16 mRed, mGreen, mBlue, mAlpha;/* 0xBC */
    Prim* mPrim;                    /* 0xC4 */
} TwinTrail;
CHECK_SIZEOF(TwinTrail, 0xC8);

/* One edge: the corners `corner` and `corner` + 2 of each new quad. */
#define LAST ((PIECES - 1) * STEPS * 4)        /* the piece that is drawn anew */

#define DRAW_EDGE(goal, place, direction, corner)                                     \
    points = self->mPrim->mPoints[buffer];                                            \
    points[LAST + corner] = place;                                                    \
    at = place;                                                                       \
    way = direction;                                                                  \
    step.x = (goal->x - points[LAST + corner].x) * (1.0f / 15.0f);                    \
    step.y = (goal->y - points[LAST + corner].y) * (1.0f / 15.0f);                    \
    step.z = (goal->z - points[LAST + corner].z) * (1.0f / 15.0f);                    \
    from = &points[LAST + corner + 2];                                                \
    points = &points[LAST + corner];                                                  \
    length = VecLength(&step);                                                        \
    keep = self->mKeep;                                                               \
    for (i = 0; i < STEPS; i++) {                                                     \
        ahead.x = goal->x - at.x;                                                     \
        ahead.y = goal->y - at.y;                                                     \
        ahead.z = goal->z - at.z;                                                     \
        now = VecLength(&ahead);                                                      \
        scale = now == 0.0f ? 1.0f / 15.0f : length / now;                            \
        ahead.x *= scale;                                                             \
        ahead.y *= scale;                                                             \
        ahead.z *= scale;                                                             \
        now = VecLength(&way);                                                        \
        if (now == 0.0f) {                                                            \
            way = step;                                                               \
        } else {                                                                      \
            scale = length / now;                                                     \
            way.x *= scale;                                                           \
            way.y *= scale;                                                           \
            way.z *= scale;                                                           \
        }                                                                             \
        part = *keep++;                                                               \
        rest = 1.0f - part;                                                           \
        way.x = way.x * part + ahead.x * rest;                                        \
        way.y = way.y * part + ahead.y * rest;                                        \
        way.z = way.z * part + ahead.z * rest;                                        \
        *from = at;                                                                   \
        points->x = from->x + way.x;                                                  \
        points->y = from->y + way.y;                                                  \
        points->z = from->z + way.z;                                                  \
        at = *points;                                                                 \
        from += 4;                                                                    \
        points += 4;                                                                  \
    }                                                                                 \
    place = at;                                                                       \
    direction = way

void TwinTrailUpdate(TwinTrail* self) {
    Vec4 way, ahead, step, at;
    Vec4* points;
    Vec4* from;
    s32 i, buffer;
    f32 length;
    f32* keep;
    f32 now, scale, part, rest;

    PrimUseTexture(self->mPrim, gTextureSet);
    self->mPrim->mBuffer ^= 1;
    buffer = self->mPrim->mBuffer;
    DRAW_EDGE(self->mFirst, self->mFirstAt, self->mFirstWay, 0);
    DRAW_EDGE(self->mSecond, self->mSecondAt, self->mSecondWay, 1);
}

void TwinTrailEnd(TwinTrail* self) {
    self->mPrim = fn_7F1C6BB4(self->mPrim);
}

#define VERTEX(n, tu, tv, flags)                          \
    vertices[n].u = tu;                                   \
    vertices2[n].u = tu;                                  \
    vertices[n].v = tv;                                   \
    vertices2[n].v = tv;                                  \
    vertices[n].q = 0x1000;                               \
    vertices2[n].q = 0x1000;                              \
    vertices[n].mFlags = flags;                           \
    vertices2[n].mFlags = flags;                          \
    vertices2[n].r = vertices[n].r = self->mRed;          \
    vertices2[n].g = vertices[n].g = self->mGreen;        \
    vertices2[n].b = vertices[n].b = self->mBlue;         \
    vertices[n].a = alpha;                                \
    vertices2[n].a = alpha

void TwinTrailMakePrim(TwinTrail* self, Prim* prim, Texture* texture) {
    Vec4* points;
    Vec4* points2;
    PrimVertex* vertices;
    PrimVertex* vertices2;
    s32 i, k, number, all, alpha;

    PrimSetTexture(prim, texture);
    prim->mAlpha = 0x48;
    points = prim->mPoints[0];
    points2 = prim->mPoints[1];
    for (i = 0; i < PIECES * STEPS * 4; i++) {
        *points++ = *self->mFirst;
        *points2++ = *self->mFirst;
    }
    vertices = prim->mVertices[0];
    vertices2 = prim->mVertices[1];
    all = self->mFade * STEPS;
    number = 0;
    for (i = 0; i < PIECES; i++) {
        for (k = 0; k < STEPS; k++) {
            alpha = self->mAlpha * number / all;
            VERTEX(0, 0, 0, 0x8FFF);
            VERTEX(1, 0x1000, 0, 0x8FFF);
            if (i > PIECES - self->mFade) {
                number++;
                if (number > all) {
                    number = all;
                }
            }
            alpha = self->mAlpha * number / all;
            VERTEX(2, 0, 0x1000, 0xFFF);
            VERTEX(3, 0x1000, 0x1000, 0xFFF);
            vertices += 4;
            vertices2 += 4;
        }
    }
}

s32 TwinTrailInit(TwinTrail* self) {
    Prim* prim;
    Texture* texture;
    s32 i;

    self->mFirstAt = *self->mFirst;
    self->mSecondAt = *self->mSecond;
    self->mFirstWay = lbl_7F493220;
    self->mSecondWay = lbl_7F493220;
    texture = TextureFind(0x6FFBF1);
    prim = self->mPrim = PrimNew(0xA0002, PIECES, STEPS * 4, 0);
    if (prim == NULL) {
        return -1;
    }
    TwinTrailMakePrim(self, prim, texture);
    self->mPrim->mHidden &= ~0x3000;
    for (i = 0; i < STEPS; i++) {
        f32 part = 1.0f / 15.0f * (i + 1);
        f32 rest = 1.0f - part;

        self->mKeep[i] = rest * part + rest * cosf(3.1415937f / 2.0f * part);
    }
    return 0;
}

void* NewTwinTrail(const Vec4* first, const Vec4* second, s32 fade, const s16* color) {
    TwinTrail* self = ActorNew(8, kActorNoLowMemory, sizeof(TwinTrail), 0);

    if (self != NULL) {
        ActorSetFuncs(self, (ActorFunc)TwinTrailUpdate, (ActorFunc)TwinTrailEnd);
        self->mActor.mFlags |= 0x80;
        self->mActor.mSibling = NULL;
        self->mActor.mOwner = NULL;
        self->mActor.mChild = NULL;
        self->mActor.mMessage = ActorDefaultMessage;
        self->mFirst = first;
        self->mSecond = second;
        self->mFade = fade;
        if (self->mFade < 1) {
            self->mFade = 1;
        }
        if (self->mFade > PIECES) {
            self->mFade = PIECES;
        }
        self->mRed = color[0];
        self->mGreen = color[1];
        self->mBlue = color[2];
        self->mAlpha = color[3];
        if (TwinTrailInit(self) < 0) {
            ActorEnd(self);
            return NULL;
        }
    }
    return self;
}
