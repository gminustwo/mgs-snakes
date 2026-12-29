#include "Game/DownwashRing.h"
#include "Engine/Matrix.h"
#include "Engine/NameHash.h"
#include "Runtime/String.h"

#define PI 3.1415927f

enum { kRingSides = 25, kRingPoints = 2 * (kRingSides + 1) };

void DownwashRingUpdate(DownwashRing* self) {
    PrimVertex* vertex;
    s32 i;

    self->mPrim->mBuffer ^= 1;
    vertex = self->mPrim->mVertices[self->mPrim->mBuffer];
    if (vertex->a == self->mAlpha) {
        return;
    }
    for (i = 0; i < kRingPoints; i++) {
        vertex->a = self->mAlpha;
        vertex++;
    }
}

void DownwashRingEnd(DownwashRing* self) {
    self->mPrim = fn_7F1C6BB4(self->mPrim);
}

/* Two points of the strip, straight out from the middle. */
static Vec4* RingPairUpright(Vec4* to, Vec4* along, Vec4* middle, s32 side, f32 radius) {
    Matrix turn;
    Vec4 way = *along;
    Vec4 place = *middle;
    Vec4 point;

    way.y = 0.0f;
    VecNormalize(&way, &way);
    PSMTX44Identity(&turn);
    MatrixTurnY(&turn, &turn, 2.0f * PI / kRingSides * side);
    PSVECScale(&way, &way, radius);
    MatrixApply(&turn, &way, &point);
    PSVEC4Add(&point, &place, to);
    PSVECScale(&point, &point, 2.0f);
    point.y += 1000.0f;
    PSVEC4Add(&point, &place, to + 1);
    return to + 2;
}

static Vec4* RingPair(Vec4* to, Vec4* along, Vec4* middle, s32 side, f32 radius, f32 width, f32 height) {
    Matrix turn;
    Vec4 way = *along;
    Vec4 place = *middle;
    Vec4 point;

    way.y = 0.0f;
    VecNormalize(&way, &way);
    PSMTX44Identity(&turn);
    MatrixTurnY(&turn, &turn, 2.0f * PI / kRingSides * side);
    PSVECScale(&way, &way, radius);
    MatrixApply(&turn, &way, &point);
    PSVEC4Add(&point, &place, to);
    VecNormalize(&point, &point);
    PSVECScale(&point, &point, width);
    point.y += height;
    PSVEC4Add(&point, to, to + 1);
    return to + 2;
}

static Vec4* DownwashRingPairUpright(Vec4* to, DownwashRing* self, s32 side, f32 radius) {
    Vec4 along = {1.0f, 0.0f, 0.0f, 1.0f};
    Vec4 place = self->mPlace;

    return RingPairUpright(to, &along, &place, side, radius);
}

static Vec4* DownwashRingPair(Vec4* to, DownwashRing* self, s32 side, f32 radius, f32 width, f32 height, f32 angle) {
    Matrix turn;
    Vec4 along = {1.0f, 0.0f, 0.0f, 1.0f};
    Vec4 place = self->mPlace;

    PSMTX44Identity(&turn);
    MatrixTurnY(&turn, &turn, angle);
    MatrixApply(&turn, &along, &along);
    return RingPair(to, &along, &place, side, radius, width, height);
}

/* The picture goes around the ring forth and back, 5 pairs of points each way. */
static s32 DownwashRingSetUp(DownwashRing* self, const Vec* unused, s32 blended, Prim* prim, Texture* texture, f32 unused2) {
    f32 across[64];         /* 6 are used */
    PrimVertex* vertex;
    Vec4* point;
    s32 i;
    s32 column = 0;
    s32 way = 1;

    prim->mPriority = 0;
    PrimSetTexture(prim, texture);
    if (blended) {
        prim->mAlpha = 0x48;
    } else {
        prim->mAlpha = 0x44;
    }
    for (i = 0; i < 6; i++) {
        across[i] = 0.2f * i;
    }
    point = prim->mPoints[0];
    vertex = prim->mVertices[0];
    for (i = 0; i < kRingSides + 1; i++) {
        point = DownwashRingPairUpright(point, self, i, self->mRadius);
        vertex->u = 4096.0f * across[column];
        vertex->v = 3686;
        vertex->q = 0x1000;
        if (i == 0) {
            vertex->mFlags = 0x8FFF;
        } else {
            vertex->mFlags = 0xFFF;
        }
        vertex->r = 100;
        vertex->g = 100;
        vertex->b = 100;
        vertex->a = self->mAlpha;
        vertex++;
        vertex->u = 4096.0f * across[column];
        vertex->v = 0;
        vertex->q = 0x1000;
        if (i == 0) {
            vertex->mFlags = 0x8FFF;
        } else {
            vertex->mFlags = 0xFFF;
        }
        vertex->r = 100;
        vertex->g = 100;
        vertex->b = 100;
        vertex->a = self->mAlpha;
        vertex++;
        if (way == 1) {
            if (column == 5) {
                way = -1;
            }
        } else if (column == 0) {
            way = 1;
        }
        column += way;
    }
    memcpy(prim->mPoints[1], prim->mPoints[0], kRingPoints * sizeof(Vec4));
    memcpy(prim->mVertices[1], prim->mVertices[0], kRingPoints * sizeof(PrimVertex));
    prim->mFlags |= 0xE000;
    return 1;
}

static s32 DownwashRingInit(DownwashRing* self) {
    Prim* prim;
    Texture* texture;
    Vec at;

    at.x = at.y = at.z = 0.0f;
    self->mRadius = 2000.0f;
    prim = self->mPrim = PrimNew(kPrimStrip | 0x10000 | kPrimTextured | kPrimBlended | kPrimBlended2, 1, kRingPoints, 0);
    if (prim != NULL) {     /* the game's mistake: == is meant. So there never is a ring. */
        return -1;
    }
    texture = TextureFind(NameHash("hind_snow_storm02_alp"));
    DownwashRingSetUp(self, &at, 1, prim, texture, 800.0f);
    return 0;
}

/* 0 shows it. */
s32 DownwashRingMessage(DownwashRing* self, s32 message, s32 value) {
    switch (message) {
    case 0:
        self->mPrim->mFlags &= ~0x1000;
        ActorSetUpdate(self, (ActorFunc)DownwashRingUpdate);
        break;
    default:
        return ActorDefaultMessage(self, message, value);
    }
    return 0;
}

DownwashRing* NewDownwashRing(void* unused, s32 unused2, const Vec4* place, s16 alpha) {
    DownwashRing* self = ActorNew(9, kActorNoLowMemory, sizeof(DownwashRing), 0);

    if (self != NULL) {
        ActorSetFuncs(self, (ActorFunc)DownwashRingUpdate, (ActorFunc)DownwashRingEnd);
        self->mActor.mFlags |= 0x80;
        self->mActor.mSibling = NULL;
        self->mActor.mOwner = NULL;
        self->mActor.mChild = NULL;
        self->mActor.mMessage = ActorDefaultMessage;
        if (place != NULL) {
            self->mPlace = *place;
        } else {
            self->mPlace.x = 0.0f;          /* the game's mistake: x four times */
            self->mPlace.x = 0.0f;
            self->mPlace.x = 0.0f;
            self->mPlace.x = 1.0f;
        }
        self->mAlpha = alpha;
        if (DownwashRingInit(self) < 0) {
            ActorEnd(self);
            return NULL;
        }
        ActorSetMessage(self, (ActorMessageFunc)DownwashRingMessage);
    }
    return self;
}

void DownwashRingSet(void* ring, f32 radius, f32 width, f32 height, s32 alpha, f32 angle) {
    DownwashRing* self = ring;
    s32 buffer = self->mPrim->mBuffer;
    Vec4* point = self->mPrim->mPoints[buffer];
    Vec4* first = point;
    PrimVertex* vertex = self->mPrim->mVertices[buffer];
    s32 i;

    for (i = 0; i < kRingSides; i++) {
        point = DownwashRingPair(point, self, i, 250.0f * Random01() + radius, width, height, angle);
        vertex[0].a = alpha;
        vertex[1].a = alpha;
        vertex += 2;
    }
    point[0] = first[0];
    point[1] = first[1];
    vertex[0].a = alpha;
    vertex[1].a = alpha;
}
