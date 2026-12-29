#include "Engine/Actor.h"
#include "Engine/Matrix.h"
#include "Engine/Prim.h"
#include "Engine/Scratchpad.h"
#include "Engine/Transform.h"
#include "Game/Camera.h"
#include "Game/LampTrail.h"
#include "Runtime/String.h"

/* The red streak that a small lamp leaves behind when it moves: a ribbon through its last eleven places. */

enum { kPlaces = 11, kPieces = kPlaces - 1 };

typedef struct LampTrail {
    Actor mActor;                   /* 0x000 */
    Prim* mPrim;                    /* 0x030 */
    Vec4 mPlaces[kPlaces];          /* 0x034  the oldest first; w 1: it was seen there */
    Vec4 mLamp;                     /* 0x0E4  where the lamp is on what carries it */
    Matrix* mCarrier;               /* 0x0F4 */
    s32* mState;                    /* 0x0F8  2: it is on, -1: ends this */
    s32* mMap;                      /* 0x0FC */
    s32 mStarted;                   /* 0x100  mPlaces is filled */
} LampTrail;
CHECK_SIZEOF(LampTrail, 0x104);

static s32 PlacesDiffer(const Vec4* a, const Vec4* b) {
    if (a->x != b->x) {
        return 1;
    }
    if (a->y != b->y) {
        return 1;
    }
    return a->z != b->z;
}

static void LampTrailMove(LampTrail* self) {
    Camera* camera;
    Vec4* edges;                    /* in the scratchpad: the ribbon's two edges at each place, */
    Vec4* ways;                     /* from one place to the next */
    Vec4* sides;                    /* and from each place to the edge */
    Vec4* place;
    Prim* prim;
    Vec4* way;
    s32 k;
    Vec4 look, at, across;
    Vec4 last;
    Vec4* side;
    Vec4* edge;
    Vec4* point;                    /* the places first, then the prim's points */
    PrimVertex* vertex;
    s32 i;

    point = self->mPlaces;
    if (!self->mStarted) {
        TransformSet(self->mCarrier);
        for (i = 0; i < kPlaces; i++) {
            TransformPoints(&self->mLamp, point, 1);
            point->w = 0.0f;
            point++;
        }
        self->mStarted++;
        self->mPrim->mHidden &= ~0x3000;
    } else {
        for (i = 0; i < kPieces; i++) {
            point[0] = point[1];
            point++;
        }
        TransformSet(self->mCarrier);
        TransformPoints(&self->mLamp, point, 1);
    }
    prim = self->mPrim;
    if (self->mState != NULL) {
        if (*self->mState == -1) {
            prim->mHidden |= 0x3000;
            ActorEnd(self);
            return;
        }
        if (*self->mState == 2) {
            TransformSet(self->mCarrier);
            TransformPoints(&self->mLamp, &at, 1);
            for (i = 0; i < kPlaces; i++) {
                self->mPlaces[i] = at;
            }
            point->w = 1.0f;
        } else {
            point->w = 0.0f;
        }
    } else {
        ActorEnd(self);
        return;
    }
    ways = (Vec4*)(gScratchpad + 0x3000);
    point = self->mPlaces;
    way = ways;
    for (i = 0; i < kPieces; i++) {
        PSVEC4Subtract(point + 1, point, way);
        way++;
        point++;
    }
    sides = ways + kPlaces;
    side = sides;
    camera = ViewCamera(0);
    PSVEC4Subtract(&camera->mTarget, &camera->mEye, &look);
    for (i = 0; i < kPieces; i++) {
        fn_7F1156FC(&across, &look, ways);
        VecNormalize(&across, &across);
        PSVECScale(&across, side, 5.0f);
        ways++;
        side++;
    }
    fn_7F1156FC(&last, &look, ways - 1);
    VecNormalize(&last, &last);
    PSVECScale(&last, side, 5.0f);
    place = self->mPlaces;
    edges = sides + kPlaces;
    edge = edges;
    for (k = 0; k < kPlaces; k++) {
        PSVEC4Add(place, sides, edge);
        PSVEC4Subtract(place, sides, edge + 1);
        edge += 2;
        place++;
        sides++;
    }
    point = prim->mPoints[prim->mBuffer];
    vertex = self->mPrim->mVertices[prim->mBuffer];
    place = self->mPlaces;
    for (k = 0; k < kPieces; k++) {
        point[0] = edges[0];
        point[1] = edges[1];
        point[2] = edges[2];
        point[3] = edges[3];
        if (PlacesDiffer(place, place + 1) && place[1].w == 1.0f) {
            if (place->w != 0.0f) {
                vertex[0].a = vertex[1].a = k * 8;
            } else {
                vertex[0].a = 0;
            }
            vertex[2].a = vertex[3].a = (k + 1) * 8;
        } else {
            vertex[0].a = vertex[1].a = 0;
            vertex[2].a = vertex[3].a = 0;
        }
        point += 4;
        vertex += 4;
        edges += 2;
        place++;
    }
}

static void LampTrailUpdate(LampTrail* self) {
    Prim* prim = self->mPrim;

    prim->mBuffer ^= 1;
    memcpy(prim->mVertices[prim->mBuffer], prim->mVertices[1 - prim->mBuffer], 4 * kPieces * sizeof(PrimVertex));
    LampTrailMove(self);
}

static void LampTrailEnd(LampTrail* self) {
    self->mPrim = fn_7F1C6BB4(self->mPrim);
}

static void LampTrailFill(LampTrail* self, Texture* texture) {
    Vec4* point;
    PrimVertex* vertex;
    s32 i, k;

    vertex = self->mPrim->mVertices[0];
    point = self->mPrim->mPoints[0];
    for (i = 0; i < kPieces; i++) {
        *point = lbl_7F493220;      /* only the first: it isn't stepped */
        vertex[0].u = 0;
        vertex[0].v = 0;
        vertex[0].q = 0x1000;
        vertex[0].mFlags = 0x8FFF;
        vertex[1].u = 0;
        vertex[1].v = 0x1000;
        vertex[1].q = 0x1000;
        vertex[1].mFlags = 0x8FFF;
        vertex[2].u = 0x1000;
        vertex[2].v = 0;
        vertex[2].q = 0x1000;
        vertex[2].mFlags = 0xFFF;
        vertex[3].u = 0x1000;
        vertex[3].v = 0x1000;
        vertex[3].q = 0x1000;
        vertex[3].mFlags = 0xFFF;
        for (k = 0; k < 4; k++) {
            vertex[k].r = 0x80;
            vertex[k].g = 0x14;
            vertex[k].b = 0x14;
            vertex[k].a = 0;
        }
        vertex += 4;
    }
}

static s32 LampTrailInit(LampTrail* self, Matrix* carrier, Vec4* lamp, s32* state, s32* map) {
    Prim* prim;
    Texture* texture;
    Vec4* place;
    s32 i;

    prim = self->mPrim = PrimNew(0xB0002, kPieces, 4, 0);
    if (prim == NULL) {
        return -1;
    }
    texture = TextureFind(0xB06879);
    if (texture == NULL) {
        return -1;
    }
    PrimSetTexture(prim, texture);
    prim->mAlpha = 0x48;
    prim->mGroups = *map;
    self->mCarrier = carrier;
    self->mState = state;
    self->mMap = map;
    self->mLamp = *lamp;
    if (self->mState == NULL) {
        prim->mHidden &= ~0x3000;
    } else if (*self->mState != 0) {
        prim->mHidden &= ~0x3000;
    } else {
        prim->mHidden |= 0x3000;
    }
    TransformSet(carrier);
    place = self->mPlaces;
    for (i = 0; i < kPlaces; i++) {
        TransformPoints(lamp, place, 1);
        place++;
    }
    LampTrailFill(self, texture);
    memcpy(prim->mPoints[1], prim->mPoints[0], 4 * kPieces * sizeof(Vec4));
    memcpy(prim->mVertices[1], prim->mVertices[0], 4 * kPieces * sizeof(PrimVertex));
    self->mStarted = 0;
    prim->mHidden |= 0x3000;
    return 0;
}

void* fn_7F1D1E80(Matrix* carrier, Vec4* lamp, s32* state, s32* map) {
    LampTrail* self = ActorNew(8, kActorNoLowMemory, sizeof(LampTrail), 0);

    if (self != NULL) {
        ActorSetFuncs(self, (ActorFunc)LampTrailUpdate, (ActorFunc)LampTrailEnd);
        self->mActor.mFlags |= 0x80;
        self->mActor.mSibling = NULL;
        self->mActor.mOwner = NULL;
        self->mActor.mChild = NULL;
        self->mActor.mMessage = ActorDefaultMessage;
        if (LampTrailInit(self, carrier, lamp, state, map) < 0) {
            ActorEnd(self);
            return NULL;
        }
    }
    return self;
}
