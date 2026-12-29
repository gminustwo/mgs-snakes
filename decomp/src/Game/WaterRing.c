#include "Engine/Actor.h"
#include "Engine/Prim.h"
#include "Engine/Transform.h"
#include "Game/Effects.h"
#include "Game/Situation.h"
#include "Runtime/String.h"
#include "Sdk/MTX.h"

/* A ring of foam that spreads on the water and fades ("bombgas6"), not quite closed or a little more than that. */

#define PI 3.1415937f

enum { kStrips = 1, kSteps = 32, kMostRings = 32 };

typedef struct WaterRing {
    Actor mActor;                   /* 0x000 */
    Matrix mMatrix;                 /* 0x030 */
    Vec4 mPlace;                    /* 0x070 */
    Vec4 mSpeed[kSteps];            /* 0x080  of the outer edge */
    Vec4 mSpeedFirst;               /* 0x280  mSpeed[0], not used here */
    f32 mSize;                      /* 0x290 */
    s32 mLeft;                      /* 0x294  frames */
    s32 mTime;                      /* 0x298  how long it lasts */
    Prim* mPrim;                    /* 0x29C */
} WaterRing;
CHECK_SIZEOF(WaterRing, 0x2A0);

extern s32 gWaterRings;             /* 8057EF30  how many there are */

static void WaterRingUpdate(WaterRing* self) {
    s32 other;
    Vec4* speed;
    Prim* prim = self->mPrim;
    Vec4* point;
    s32 buffer;
    Vec4* inner;
    PrimVertex* vertex;
    s32 i, alpha;

    PrimUseTexture(prim, gTextureSet);
    prim->mBuffer ^= 1;
    alpha = (self->mLeft << 5) / self->mTime;
    speed = self->mSpeed;
    buffer = prim->mBuffer;
    other = 1 - buffer;
    memcpy(prim->mPoints[buffer], prim->mPoints[other], 2 * kSteps * sizeof(Vec4));
    memcpy(prim->mVertices[buffer], prim->mVertices[other], 2 * kSteps * sizeof(PrimVertex));
    point = prim->mPoints[buffer];
    inner = prim->mPoints[buffer] + 1;
    vertex = prim->mVertices[buffer];
    for (i = 0; i < kSteps; i++) {
        vertex->a = alpha;
        vertex++;
        vertex->a = 0;
        vertex++;
        PSVEC4Add(point, speed, point);
        PSVEC4Scale(point, inner, 0.85f);
        point += 2;
        inner += 2;
        speed++;
    }
    if (--self->mLeft <= 0) {
        ActorEnd(self);
    }
}

static void WaterRingEnd(WaterRing* self) {
    self->mPrim = fn_7F1C6BB4(self->mPrim);
    if (--gWaterRings < 0) {
        gWaterRings = 0;
    }
}

static void WaterRingFill(WaterRing* self, Prim* prim, Texture* texture) {
    f32 start;
    PrimVertex* vertex;
    f32 range;
    Vec4* point;
    s32 i;
    f32 push;
    Vec4* speed;
    s32 strip;

    PrimSetTexture(prim, texture);
    prim->mAlpha = 0x48;
    prim->mPriority = 0;
    vertex = prim->mVertices[0];
    for (strip = 0; strip < kStrips; strip++) {
        for (i = 0; i < 2 * kSteps; i++) {
            vertex->u = 4096.0f * (2.0f * (i / 2) / 64.0f);
            vertex->v = i & 1 ? 0x1000 : 0;
            vertex->q = 0x1000;
            vertex->mFlags = i < 2 ? 0x8FFF : 0xFFF;
            vertex->r = 0x80;
            vertex->g = 0x80;
            vertex->b = 0x80;
            vertex->a = 0;
            vertex++;
        }
    }
    memcpy(prim->mVertices[1], prim->mVertices[0], 2 * kSteps * sizeof(PrimVertex));
    push = self->mSize / self->mTime;
    start = 2.0f * PI * Random01();
    range = 2.0f * PI * (0.25f + 0.5f * Random01());
    point = prim->mPoints[0];
    speed = self->mSpeed;
    for (i = 0; i < kSteps; i++) {
        f32 angle = start + range * i / 32.0f;
        f32 length = push * (1.0f + 0.03f * RandomBothWays());

        speed->x = length * sinf(angle);
        speed->y = 0.0f;
        speed->z = length * cosf(angle);
        speed++;
        *point++ = lbl_7F493220;
        *point++ = lbl_7F493220;
    }
    memcpy(prim->mPoints[1], prim->mPoints[0], 2 * kSteps * sizeof(Vec4));
    self->mSpeedFirst = self->mSpeed[0];
    prim->mParent = &self->mMatrix;
}

static s32 WaterRingInit(WaterRing* self) {
    Angles turn;
    Texture* texture;
    Prim* prim;

    turn.x = 0;
    turn.y = Random() >> 8 & 0xFFF;
    turn.z = 0;
    TransformMake(&self->mPlace, &turn);
    TransformGet2(&self->mMatrix);
    texture = TextureFind(0x9695E3);      /* "bombgas6_alp" */
    prim = self->mPrim = PrimNew(0xB0002, kStrips, 2 * kSteps, 0);
    if (prim == NULL) {
        return -1;
    }
    WaterRingFill(self, prim, texture);
    return 0;
}

void* fn_7F1D0654(const Vec4* at, s32 frames, f32 size) {
    WaterRing* self;

    if (gWaterRings > kMostRings) {
        return NULL;
    }
    self = ActorNew(6, kActorNoLowMemory, sizeof(WaterRing), 0);
    if (self != NULL) {
        ActorSetFuncs(self, (ActorFunc)WaterRingUpdate, (ActorFunc)WaterRingEnd);
        self->mActor.mFlags |= 0x80;
        self->mActor.mSibling = NULL;
        self->mActor.mOwner = NULL;
        self->mActor.mChild = NULL;
        self->mActor.mMessage = ActorDefaultMessage;
        self->mSize = size;
        self->mPlace = *at;
        self->mPlace.y = 100.0f + fn_7F0224C0(self->mPlace.x);
        self->mLeft = frames;
        self->mTime = frames;
        gWaterRings++;
        if (WaterRingInit(self) < 0) {
            ActorEnd(self);
            return NULL;
        }
    }
    return self;
}
