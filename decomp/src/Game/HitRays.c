#include "Engine/Actor.h"
#include "Engine/Prim.h"
#include "Engine/Texture.h"
#include "Engine/Transform.h"
#include "Game/Effects.h"
#include "Game/Status.h"
#include "Runtime/String.h"
#include "Sdk/MTX.h"

/* 16 rays that shoot out of the place where a shot hit, away from where it went (a guess), and fade in 16 frames. */

enum { kRays = 16, kFrames = 16 };

typedef struct HitRays {
    Actor mActor;                   /* 0x000 */
    Vec4 mPosition;                 /* 0x030 */
    Vec4 mSteps[kRays + 1];         /* 0x040  how far their ends move in a frame; the last is the first again */
    Angles mAngles;                 /* 0x150 */
    f32 mSize;                      /* 0x158 */
    GXColor mColor;                 /* 0x15C */
    s32 mLeft;                      /* 0x160  frames */
    Prim* mPrim;                    /* 0x164 */
} HitRays;
CHECK_SIZEOF(HitRays, 0x168);

static void HitRaysUpdate(HitRays* self) {
    f32 slower = 0.15f;
    Prim* prim;
    Vec4* point;
    Vec4* step;
    PrimVertex* vertex;
    Vec4* next;
    s32 alpha, i, buffer;
    Vec4 way;

    if (GameStatus(0x10000000)) {
        slower = 0.85f;
    }
    prim = self->mPrim;
    PrimUseTexture(prim, gTextureSet);
    prim->mBuffer ^= 1;
    buffer = prim->mBuffer;
    step = self->mSteps;
    next = step + 1;
    alpha = self->mColor.a * self->mLeft / kFrames;
    memcpy(prim->mPoints[buffer], prim->mPoints[1 - buffer], sizeof(Vec4) * kRays * 4);
    memcpy(prim->mVertices[buffer], prim->mVertices[1 - buffer], sizeof(PrimVertex) * kRays * 4);
    point = prim->mPoints[buffer];
    vertex = prim->mVertices[buffer];
    for (i = 0; i < kRays; i++) {
        vertex[0].a = alpha;
        vertex[1].a = alpha;
        vertex += 4;
        PSVEC4Add(&point[0], step, &point[0]);
        PSVEC4Add(&point[1], next, &point[1]);
        PSVEC4Scale(step, &way, slower);
        PSVEC4Add(&point[2], &way, &point[2]);
        PSVEC4Scale(next, &way, slower);
        PSVEC4Add(&point[3], &way, &point[3]);
        point += 4;
        step++;
        next++;
    }
    if (--self->mLeft <= 0) {
        ActorEnd(self);
    }
}

static void HitRaysEnd(HitRays* self) {
    self->mPrim = fn_7F1C6BB4(self->mPrim);
}

#define VERTEX(n, tu, tv, flags, alpha)       \
    vertices[n].u = tu;                       \
    vertices[n].v = tv;                       \
    vertices[n].q = 0x1000;                   \
    vertices[n].mFlags = flags;               \
    vertices[n].r = self->mColor.r;           \
    vertices[n].g = self->mColor.g;           \
    vertices[n].b = self->mColor.b;           \
    vertices[n].a = alpha

static void HitRaysMakePrim(HitRays* self, Prim* prim, Texture* texture) {
    Vec4 out;
    Vec4* points;
    PrimVertex* vertices;
    Angles angles;
    s32 i;

    PrimSetTexture(prim, texture);
    prim->mAlpha = 0x48;
    prim->mPriority = -60000;
    angles.x = 0;
    angles.y = 0;
    out.x = self->mSize / 16.0f;
    out.y = 0.0f;
    out.z = 0.0f;
    points = prim->mPoints[0];
    vertices = prim->mVertices[0];
    for (i = 0; i < kRays; i++) {
        angles.z = i * 4096 / kRays;
        TransformMake(&lbl_7F493220, &angles);
        TransformPoints(&out, &self->mSteps[i], 1);
        points[0] = self->mPosition;
        points[1] = self->mPosition;
        points[2] = self->mPosition;
        points[3] = self->mPosition;
        points += 4;
        VERTEX(0, 0, 0, 0x8FFF, self->mColor.a);
        VERTEX(1, 0x1000, 0, 0x8FFF, self->mColor.a);
        VERTEX(2, 0, 0x1000, 0xFFF, 0);
        VERTEX(3, 0x1000, 0x1000, 0xFFF, 0);
        vertices += 4;
    }
    memcpy(prim->mPoints[1], prim->mPoints[0], sizeof(Vec4) * kRays * 4);
    memcpy(prim->mVertices[1], prim->mVertices[0], sizeof(PrimVertex) * kRays * 4);
    TransformMake(&lbl_7F493220, &self->mAngles);
    TransformPoints(self->mSteps, self->mSteps, kRays);
    self->mSteps[kRays].x = self->mSteps[0].x;
    self->mSteps[kRays].y = self->mSteps[0].y;
    self->mSteps[kRays].z = self->mSteps[0].z;
}

static s32 HitRaysInit(HitRays* self) {
    Texture* texture = TextureFind(0x6676D0);
    Prim* prim;

    prim = self->mPrim = PrimNew(0xB0002, 1, kRays * 4, 0);
    if (prim == NULL) {
        return -1;
    }
    HitRaysMakePrim(self, prim, texture);
    self->mLeft = kFrames;
    return 0;
}

void* fn_7F1DB83C(Vec4* at, const TargetDamage* damage, GXColor color, f32 size) {
    HitRays* self = ActorNew(6, kActorNoLowMemory, sizeof(HitRays), 0);

    if (self != NULL) {
        ActorSetFuncs(self, (ActorFunc)HitRaysUpdate, (ActorFunc)HitRaysEnd);
        self->mActor.mFlags |= 0x80;
        self->mActor.mSibling = NULL;
        self->mActor.mOwner = NULL;
        self->mActor.mChild = NULL;
        self->mActor.mMessage = ActorDefaultMessage;
        self->mPosition = *at;
        fn_7F1C6BF4(&lbl_7F493220, &damage->x00_, &self->mAngles);
        self->mSize = size;
        self->mColor = color;
        if (HitRaysInit(self) < 0) {
            ActorEnd(self);
            return NULL;
        }
    }
    return self;
}
