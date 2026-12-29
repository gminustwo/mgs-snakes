#include "Engine/Actor.h"
#include "Engine/Matrix.h"
#include "Engine/Prim.h"
#include "Engine/Texture.h"
#include "Engine/Transform.h"
#include "Engine/Vector.h"
#include "Game/BeamSources.h"
#include "Game/Effects.h"
#include "Game/Status.h"
#include "Runtime/String.h"
#include "Sdk/MTX.h"

/* The shadow that a figure throws into the beams of the lamps around it: flat strips from bone to bone that go on away from the lamp and
   darken what is behind them. The nearest four lamps count. */

#define PARTS 21
#define SHADOWS 4
#define STRIPS 8
#define REACH 4000.0f

typedef struct BeamShadow {
    Actor mActor;                   /* 0x00 */
    Vec4* mParts[PARTS];            /* 0x30  where the figure's parts are */
    s32 mBuffer;                    /* 0x84 */
    s32 mIsNear[64];                /* 0x88  each source of light */
    f32 mDistances[64];             /* 0x188  of those that are near */
    Prim* mPrims[SHADOWS];          /* 0x288 */
} BeamShadow;
CHECK_SIZEOF(BeamShadow, 0x298);

extern s32 lbl_8057F430;            /* 1: no shadows */

/* The two parts that each strip is between. */
static s32 sStrips[STRIPS][2] = {{4, 5}, {5, 6}, {8, 9}, {9, 10}, {4, 8}, {8, 17}, {17, 13}, {13, 4}};

static Vec4 sBehind = {0.0f, 0.0f, -300.0f, 1.0f};
static Vec4 sReach = {REACH, REACH, REACH, 0.0f};
static Vec4 sBack = {0.0f, 0.0f, -1.0f, 0.0f};

void BeamShadowPlace(BeamShadow* self, s32 alpha, s32 number, s32 source, f32 length) {
    Vec4 ends[PARTS];
    Vec4 from;
    Vec4* points;
    PrimVertex* vertices;
    s32* first;
    Vec4* end;
    Vec4** part;
    s32* second;
    s32 i;

    TransformMake((Vec4*)lbl_80575A4C[source], lbl_8057594C[source]);
    TransformPoints(&sBehind, &from, 1);
    end = ends;
    part = self->mParts;
    for (i = 0; i < PARTS; i++) {
        points = *part++;
        end->x = points->x + length * (points->x - from.x);
        end->y = points->y + length * (points->y - from.y);
        end->z = points->z + length * (points->z - from.z);
        end++;
    }
    points = self->mPrims[number]->mPoints[self->mBuffer];
    vertices = self->mPrims[number]->mVertices[self->mBuffer];
    first = &sStrips[0][0];
    second = &sStrips[0][1];
    for (i = 0; i < STRIPS; i++) {
        vertices[0].a = alpha;
        vertices[2].a = alpha;
        points[0] = *self->mParts[*first];
        points[1] = ends[*first];
        points[2] = *self->mParts[*second];
        points[3] = ends[*second];
        points += 4;
        vertices += 4;
        first += 2;
        second += 2;
    }
}

void BeamShadowFindSources(BeamShadow* self) {
    Vec4 way, low, high;
    s32 i;
    s32* isNear;
    f32* distance;

    PSVEC4Subtract(self->mParts[0], &sReach, &low);
    PSVEC4Add(self->mParts[0], &sReach, &high);
    distance = self->mDistances;
    isNear = self->mIsNear;
    for (i = 0; i < lbl_80575D4C; i++) {
        if ((*isNear = BoxHolds(lbl_80575A4C[i], &low, &high)) == 1) {
            PSVEC4Subtract(self->mParts[0], lbl_80575A4C[i], &way);
            *distance = VecLength(&way);
        }
        distance++;
        isNear++;
    }
}

void BeamShadowUpdate(BeamShadow* self) {
    Matrix matrix;
    Vec4 way;
    Angles angles;
    s32 i, k;
    s32 shown, count, nearest;
    f32 least;

    if (SnakeStatus(3, 0) || lbl_8057F430 == 1) {
        for (i = 0; i < SHADOWS; i++) {
            self->mPrims[i]->mHidden |= 0x3000;
        }
        return;
    }
    for (i = 0; i < SHADOWS; i++) {
        PrimUseTexture(self->mPrims[i], gTextureSet);
        self->mPrims[i]->mBuffer ^= 1;
    }
    self->mBuffer = self->mPrims[0]->mBuffer;
    BeamShadowFindSources(self);
    count = lbl_80575D4C < SHADOWS ? lbl_80575D4C : SHADOWS;
    shown = 0;
    for (i = 0; i < count; i++) {
        s32* isNear;
        f32* distance;

        distance = self->mDistances;
        isNear = self->mIsNear;
        least = REACH;
        nearest = -1;
        for (k = 0; k < lbl_80575D4C; k++) {
            if (*isNear && *distance < least) {
                least = *distance;
                nearest = k;
            }
            distance++;
            isNear++;
        }
        if (nearest == -1) {
            continue;
        }
        TransformMake(&lbl_7F493220, lbl_8057594C[nearest]);
        TransformDirections(&sBack, &way, 1);
        fn_7F1C6BF4(self->mParts[0], lbl_80575A4C[nearest], &angles);
        TransformMake(&lbl_7F493220, &angles);
        TransformGet2(&matrix);
        MatrixInvertTo(&matrix, &matrix);
        TransformSet(&matrix);
        TransformDirections(&way, &way, 1);
        if (way.z <= 0.0f) {
            continue;
        }
        self->mPrims[i]->mHidden &= ~0x3000;
        BeamShadowPlace(self, 16.0f * way.z * ((REACH - least) / REACH), i, nearest, (REACH - least) / REACH);
        self->mDistances[nearest] = REACH;
        shown++;
    }
    for (i = shown; i < SHADOWS; i++) {
        self->mPrims[i]->mHidden |= 0x3000;
    }
}

void BeamShadowEnd(BeamShadow* self) {
    s32 i;

    for (i = 0; i < SHADOWS; i++) {
        self->mPrims[i] = fn_7F1C6BB4(self->mPrims[i]);
    }
}

#define VERTEX(n, tu, tv, flags) \
    vertices[n].u = tu;          \
    vertices[n].v = tv;          \
    vertices[n].q = 0x1000;      \
    vertices[n].mFlags = flags;  \
    vertices[n].r = 0x80;        \
    vertices[n].g = 0x80;        \
    vertices[n].b = 0x80;        \
    vertices[n].a = 0

s32 BeamShadowMakePrim(BeamShadow* self, Prim* prim, Texture* texture) {
    Vec4* points;
    PrimVertex* vertices;
    s32 i;

    PrimSetTexture(prim, texture);
    prim->mAlpha = 0x42;
    points = prim->mPoints[0];
    vertices = prim->mVertices[0];
    for (i = 0; i < STRIPS; i++) {
        points[0] = lbl_7F493220;
        points[1] = lbl_7F493220;
        points[2] = lbl_7F493220;
        points[3] = lbl_7F493220;
        points += 4;
        VERTEX(0, 0, 0, 0x8FFF);
        VERTEX(1, 0x1000, 0, 0x8FFF);
        VERTEX(2, 0, 0x1000, 0xFFF);
        VERTEX(3, 0x1000, 0x1000, 0xFFF);
        vertices += 4;
    }
    memcpy(prim->mPoints[1], prim->mPoints[0], STRIPS * 4 * sizeof(Vec4));
    memcpy(prim->mVertices[1], prim->mVertices[0], STRIPS * 4 * sizeof(PrimVertex));
    return 1;
}

s32 BeamShadowInit(BeamShadow* self, Object* object) {
    s32 i;
    Texture* texture;
    Prim* prim;

    texture = TextureFind(0x837EA4);
    for (i = 0; i < SHADOWS; i++) {
        prim = self->mPrims[i] = PrimNew(0xB0002, 1, STRIPS * 4, 0);
        if (prim == NULL) {
            return -1;
        }
        BeamShadowMakePrim(self, prim, texture);
    }
    for (i = 0; i < PARTS; i++) {
        self->mParts[i] = &object->mParts[i].mMatrix.mRow[3];
    }
    return 0;
}

void* fn_7F206130(Object* object) {
    BeamShadow* self = ActorNew(6, kActorNoLowMemory, sizeof(BeamShadow), 0);

    if (self != NULL) {
        ActorSetFuncs(self, (ActorFunc)BeamShadowUpdate, (ActorFunc)BeamShadowEnd);
        self->mActor.mFlags |= 0x80;
        self->mActor.mSibling = NULL;
        self->mActor.mOwner = NULL;
        self->mActor.mChild = NULL;
        self->mActor.mMessage = ActorDefaultMessage;
        if (BeamShadowInit(self, object) < 0) {
            ActorEnd(self);
            return NULL;
        }
    }
    return self;
}
