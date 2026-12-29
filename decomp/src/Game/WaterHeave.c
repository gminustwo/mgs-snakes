#include "Engine/Actor.h"
#include "Engine/Channel.h"
#include "Engine/Prim.h"
#include "Engine/Scratchpad.h"
#include "Engine/Transform.h"
#include "Game/Effects.h"
#include "Game/Map.h"
#include "Game/Situation.h"
#include "Game/Walls.h"

/* The surface of the water is thrown up, sinks back and swings: eight rings of 32 points, joined by seven strips. */

enum { kRings = 8, kRingPoints = 32, kStrips = kRings - 1, kStripPoints = 2 * kRingPoints, kHeaveFrames = 60 };

typedef struct WaterHeave {
    Actor mActor;                   /* 0x00 */
    Prim* mPrim;                    /* 0x30 */
    Vec4 mPlace;                    /* 0x34 */
    Matrix mMatrix;                 /* 0x44 */
    f32 mHeight;                    /* 0x84  of its middle */
    f32 mRise;                      /* 0x88  a frame */
    f32 mInner;                     /* 0x8C  0 */
    f32 mRadius;                    /* 0x90 */
    f32 mSpread;                    /* 0x94  a frame */
    f32 mU, mScaleU;                /* 0x98  the picture's; not used here */
    s32 mTime;                      /* 0xA0  frames that are left */
    s32 mFrames;                    /* 0xA4  of all */
    s32 mSinks;                     /* 0xA8  1: it fades twice as fast */
} WaterHeave;
CHECK_SIZEOF(WaterHeave, 0xAC);

#define kPi 3.1415937f

static f32 sCos[kRingPoints];       /* 8057DF20 */
static f32 sSin[kRingPoints];       /* 8057DFA0 */

static void WaterHeavePlace(WaterHeave* self, s32 buffer) {
    Vec4* low;
    Vec4* high;
    Vec4* point;
    Vec4* from;
    s32 i, k;
    f32* sine;
    f32* cosine;
    f32 height, radius, part;

    self->mRadius += self->mSpread;
    low = self->mPrim->mPoints[buffer];
    high = low + 1;
    for (i = 0; i < kRings; i++) {
        part = i / 9.0f;
        radius = self->mRadius * part + self->mInner;
        height = self->mHeight * (1.0f - part * part);
        point = (Vec4*)gScratchpad;
        sine = sSin;
        cosine = sCos;
        for (k = 0; k < kRingPoints; k++) {
            point->x = radius * *sine++;
            point->y = height * (0.5f * sinf(2.0f * kPi * k / 31.0f) + 1.0f);
            point->z = radius * *cosine++;
            point++;
        }
        from = (Vec4*)gScratchpad;
        if (i == 0) {
            for (k = 0; k < kRingPoints; k++) {
                *low = *from++;
                low += 2;
            }
        } else if (i == kRings - 1) {
            for (k = 0; k < kRingPoints; k++) {
                *high = *from++;
                high += 2;
            }
        } else {
            for (k = 0; k < kRingPoints; k++) {
                *low = *from;
                low += 2;
                *high = *from++;
                high += 2;
            }
        }
    }
}

static void WaterHeaveUpdate(WaterHeave* self) {
    s32 alpha;
    PrimVertex* low;
    Prim* prim;
    PrimVertex* high;
    s32 buffer, wasUp, i;
    f32 part;
    s32 k;

    prim = self->mPrim;
    prim->mFlags &= ~0x3000;
    PrimUseTexture(prim, gTextureSet);
    prim->mBuffer ^= 1;
    buffer = prim->mBuffer;
    wasUp = 0;
    if (self->mHeight > 0.0f) {
        wasUp = 1;
    }
    self->mHeight += self->mRise;
    if (self->mHeight > 0.0f) {
        self->mRise += 2.0f * kGravity;
        if (!wasUp) {
            self->mRise *= 0.75f;
        }
    } else {
        self->mRise -= 8.0f * kGravity;
        if (wasUp) {
            self->mRise *= 0.75f;
        }
    }
    if (self->mRise < 0.0f) {
        self->mSinks = 1;
    }
    WaterHeavePlace(self, buffer);
    low = prim->mVertices[buffer];
    high = low + 1;
    part = (f32)(self->mTime * 16) / self->mFrames;
    for (i = 0; i < kRings; i++) {
        alpha = part * sinf(kPi / 2.0f * (i + 1) / 9.0f);
        if (alpha < 0) {
            alpha = 0;
        }
        if (i == 0) {
            for (k = 0; k < kRingPoints; k++) {
                low->a = 0;
                low += 2;
            }
        } else if (i == kRings - 1) {
            for (k = 0; k < kRingPoints; k++) {
                high->a = 0;
                high += 2;
            }
        } else {
            for (k = 0; k < kRingPoints; k++) {
                high->a = alpha;
                high += 2;
                low->a = alpha;
                low += 2;
            }
        }
    }
    if (self->mSinks) {
        self->mTime -= 2;
    } else {
        self->mTime--;
    }
    if (self->mTime <= 0) {
        fn_7F1D0654(&self->mPlace, 600, 30000.0f);
        ActorEnd(self);
    }
}

static void WaterHeaveEnd(WaterHeave* self) {
    self->mPrim = fn_7F1C6BB4(self->mPrim);
}

static void WaterHeaveMakePrim(WaterHeave* self, Prim* prim, Texture* texture) {
    PrimVertex* vertex;
    f32 v;
    s32 i;
    f32* sine;
    PrimVertex* vertex2;
    f32* cosine;
    s32 k, n;
    f32 angle, far, step, near;

    self->mU = texture->mU;
    self->mScaleU = texture->mScaleU;
    sine = sSin;
    cosine = sCos;
    for (i = 0; i < kRingPoints; i++) {
        angle = 2.0f * kPi * i / 31.0f;
        *sine++ = sinf(angle);
        *cosine++ = cosf(angle);
    }
    step = 2.0f * texture->mScaleV / 62.0f;
    v = texture->mV;
    vertex = prim->mVertices[0];
    vertex2 = prim->mVertices[1];
    for (n = 0; n < kStrips; n++) {
        far = texture->mScaleU * n / 7.0f;
        near = 4096.0f * far;
        far = 4096.0f * (texture->mScaleU * (n + 1) / 7.0f);
        for (k = 0; k < kStripPoints; k++) {
            if (k & 1) {
                vertex2->u = vertex->u = far;
            } else {
                vertex2->u = vertex->u = near;
            }
            vertex2->v = vertex->v = (s32)(4096.0f * ((k >> 1) * step + v));
            vertex2->q = vertex->q = 0x1000;
            vertex2->mFlags = vertex->mFlags = k < 2 ? 0x8FFF : 0xFFF;
            vertex2->r = vertex->r = 0xFF;
            vertex2->g = vertex->g = 0xFF;
            vertex2->b = vertex->b = 0xFF;
            vertex2->a = vertex->a = 0;
            vertex++;
            vertex2++;
        }
    }
}

static s32 WaterHeaveInit(WaterHeave* self, Vec4* place, f32 radius, f32 height) {
    Prim* prim;
    Texture* texture;
    Vec4 at;
    Angles turn;
    f32 heights[2];
    s32 room;

    self->mSinks = 0;
    at.x = place->x;
    at.y = lbl_80556DEC;
    at.z = place->z;
    if (fn_7F106A30(MapsGrounds(gTextureSet), &at, 0xF, 0) & 2) {
        fn_7F106FC0(heights);
        room = 0.5f * (heights[1] - lbl_80556DEC);
        if (height > room) {
            height = room;
        }
    }
    self->mPlace = *place;
    self->mInner = 0.0f;
    self->mRadius = radius - self->mInner;
    self->mSpread = 4.0f * radius / 60.0f;
    self->mHeight = height;
    self->mRise = 0.125f * height;
    self->mTime = kHeaveFrames;
    self->mFrames = kHeaveFrames;
    turn.x = 0;
    turn.y = Random() >> 8 & 0xFFF;
    turn.z = 0;
    TransformMake(place, &turn);
    TransformGet2(&self->mMatrix);
    self->mMatrix.mRow[3].y = lbl_80556DEC;
    self->mMatrix.mRow[0].x *= 0.95f;
    self->mMatrix.mRow[1].y *= 0.95f;
    self->mMatrix.mRow[2].z *= 0.95f;
    texture = TextureFind(0x9695E3);
    prim = self->mPrim = PrimNew(0xB0002, kStrips, kStripPoints, 0);
    if (prim == NULL) {
        return -1;
    }
    WaterHeaveMakePrim(self, prim, texture);
    PrimSetTexture(prim, texture);
    prim->mAlpha = 0x44;
    prim->mPriority = -1000;
    prim->mParent = &self->mMatrix;
    prim->mFlags |= 0x3000;
    return 0;
}

void* fn_7F1CA758(const Vec4* at, f32 radius, f32 height) {
    WaterHeave* self = ActorNew(6, kActorNoLowMemory, sizeof(WaterHeave), 0);

    if (self != NULL) {
        ActorSetFuncs(self, (ActorFunc)WaterHeaveUpdate, (ActorFunc)WaterHeaveEnd);
        self->mActor.mFlags |= 0x80;
        self->mActor.mSibling = NULL;
        self->mActor.mOwner = NULL;
        self->mActor.mChild = NULL;
        self->mActor.mMessage = ActorDefaultMessage;
        self->mPlace = *at;
        if (WaterHeaveInit(self, (Vec4*)at, radius, height) < 0) {
            ActorEnd(self);
            return NULL;
        }
    }
    return self;
}
