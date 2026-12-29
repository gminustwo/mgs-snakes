#include "Engine/Actor.h"
#include "Engine/Matrix.h"
#include "Engine/Prim.h"
#include "Engine/Scratchpad.h"
#include "Engine/Transform.h"
#include "Game/Map.h"
#include "Game/Situation.h"
#include "Game/Target.h"
#include "Game/Walls.h"
#include "Game/WaterEffects.h"
#include "Game/WaterSplash.h"

/* The column of water that an explosion throws up: two skins around the same four rings of points, which rises, falls back and spreads.
   Shots that go through it make it splash. */

#define PI 3.1415937f

enum { kRings = 4, kSides = 32, kStrips = kRings - 1, kColumns = 16 };

typedef struct WaterColumn {
    Actor mActor;                   /* 0x000 */
    Target mTarget;                 /* 0x030 */
    Target mRings[kRings];          /* 0x0F0  its parts */
    Prim* mPrims[2];                /* 0x3F0 */
    Vec4 mPlace;                    /* 0x3F8  on the water */
    Matrix mMatrices[2];            /* 0x408  of the two skins */
    f32 mHeightBefore;              /* 0x488  at the start; not used here */
    f32 mHeight;                    /* 0x48C */
    f32 mRise;                      /* 0x490  what the height gains in a frame */
    f32 mTopRadius;                 /* 0x494 */
    f32 mFoot;                      /* 0x498  how much wider it is at the water */
    f32 mSpread;                    /* 0x49C */
    f32 mPictureStart;              /* 0x4A0  in the texture, upwards */
    f32 mPictureLength;             /* 0x4A4 */
    f32 mWidest;                    /* 0x4A8  a ring that is wider can't be hit */
    s32 mScroll;                    /* 0x4AC  of 128 */
    s32 mLeft;                      /* 0x4B0  frames */
    s32 mTime;                      /* 0x4B4  how long it lasts */
    s32 mShown;                     /* 0x4B8  bits: which skins are seen */
    s32 mFalls;                     /* 0x4BC  it is down again: goes twice as fast */
    s32 mSlot;                      /* 0x4C0  in gWaterColumnUsed, -1: none */
    u8 x4c4_[0xC];
} WaterColumn;
CHECK_OFFSETOF(WaterColumn, mPrims, 0x3F0);
CHECK_SIZEOF(WaterColumn, 0x4D0);

static f32 sSin[kSides];
static f32 sCos[kSides];

static void WaterColumnHit(Target* attack, Target* target, void* data) {
    WaterColumn* self = data;
    s32 i;

    if (target->mHit & 1) {
        for (i = 0; i < kRings; i++) {
            if (&self->mRings[i] == target && (target->mKind & 0x800000004801EULL) && (attack->mFlags & 1) && attack->mDamage != NULL) {
                s32 k;
                Vec4 away, splash, way, step;

                VecNormalize(&attack->mDamage->x00_, &way);
                PSVEC4Subtract(&target->x80_, &self->mPlace, &away);
                away.y = 0.0f;
                VecNormalize(&away, &away);
                for (k = 0; k < 1; k++) {
                    PSVEC4Scale(&way, &step, self->mLeft * (100.0f + 200.0f * Random01()) / self->mTime);
                    PSVEC4Scale(&away, &splash, PSVECDotProduct(&step, &away) * (1.5f + Random01()));
                    PSVEC4Add(&splash, &step, &splash);
                    SplashBurstAt(&target->x80_, &splash);
                }
            }
        }
        TargetForget(target);
    }
}

static void WaterColumnShape(WaterColumn* self, s32 buffer) {
    Vec4* to;
    Vec4* points;
    Vec4* upper;
    s32 i;
    Target* target = self->mRings;
    s32 k;

    self->mFoot += self->mSpread;
    self->mTopRadius += self->mSpread;
    points = self->mPrims[0]->mPoints[buffer];
    upper = points + 1;
    for (i = 0; i < kRings; i++) {
        f32 height, heightNext, part;
        f32* sine;
        f32 next, radius, radiusNext;
        f32* cosine;
        Vec4* from;

        part = i / 5.0f;
        next = (i + 1) / 5.0f;
        to = (Vec4*)gScratchpad;
        sine = sSin;
        cosine = sCos;
        radius = self->mFoot * (1.0f - part) + self->mTopRadius;
        radiusNext = self->mFoot * (1.0f - next) + self->mTopRadius;
        height = part * (self->mHeight * part);
        heightNext = next * (self->mHeight * next);
        for (k = 0; k < kSides; k++) {
            to->x = radius * *sine++;
            to->y = height * (1.0f + 0.5f * sinf(2.0f * PI * k / 31.0f));
            to->z = radius * *cosine++;
            to++;
        }
        from = (Vec4*)gScratchpad;
        if (i == 0) {
            for (k = 0; k < kSides; k++) {
                *points = *from++;
                points += 2;
            }
        } else if (i == kRings - 1) {
            for (k = 0; k < kSides; k++) {
                *upper = *from++;
                upper += 2;
            }
        } else {
            for (k = 0; k < kSides; k++) {
                *points = *from;
                points += 2;
                *upper = *from++;
                upper += 2;
            }
        }
        radius = 0.5f * (radius + radiusNext);
        if (radius < self->mWidest) {
            Vec4 size, at;

            size.x = radius;
            size.y = 0.5f * (heightNext - height);
            size.z = radius;
            at.x = self->mPlace.x;
            at.y = size.y + (height + fn_7F0224C0(self->mPlace.x));
            at.z = self->mPlace.z;
            TargetSetSize(target, &size);
            TargetSetPlace(target, &at, gTextureSet);
            TargetShow(target);
        } else {
            TargetHide(target);
        }
        target++;
    }
}

static void WaterColumnUpdate(WaterColumn* self) {
    Prim* prim = self->mPrims[0];
    Prim* prim2 = self->mPrims[1];
    PrimVertex* lower;
    PrimVertex* upper;
    s32 buffer, isUp, i, k;
    f32 strength, start;

    if (self->mShown & 1) {
        prim->mHidden &= ~0x3000;
    } else {
        prim->mHidden |= 0x3000;
    }
    PrimUseTexture(prim, gTextureSet);
    prim->mBuffer ^= 1;
    buffer = prim->mBuffer;
    if (self->mShown & 2) {
        prim2->mHidden &= ~0x3000;
    } else {
        prim2->mHidden |= 0x3000;
    }
    PrimUseTexture(prim2, gTextureSet);
    prim2->mBuffer ^= 1;
    isUp = 0;
    if (self->mHeight > 0.0f) {
        isUp = 1;
    }
    self->mHeight += self->mRise;
    if (self->mHeight > 0.0f) {
        self->mRise += 2.0f * kGravity;
        if (!isUp) {
            self->mRise *= 0.75f;
        }
    } else {
        self->mFalls = 1;
        self->mRise -= 8.0f * kGravity;
        if (isUp) {
            self->mRise *= 0.75f;
        }
    }
    WaterColumnShape(self, buffer);
    start = self->mPictureStart + self->mPictureLength * (128 - self->mScroll) / 128.0f;
    lower = prim->mVertices[buffer];
    strength = (f32)(self->mLeft * 64) / self->mTime;
    upper = lower + 1;
    for (i = 0; i < kRings; i++) {
        f32 u = start + self->mPictureLength / 4.0f * i / 3.0f;
        s32 alpha;

        if (u > self->mPictureLength + self->mPictureStart) {
            u = self->mPictureLength + self->mPictureStart;
        } else if (u < self->mPictureStart) {
            u = self->mPictureStart;
        }
        alpha = strength * sinf(0.5f * PI * (i + 1) / 5.0f);
        if (alpha < 0) {
            alpha = 0;
        }
        if (i == 0) {
            for (k = 0; k < kSides; k++) {
                lower->a = 0;
                lower->u = 4096.0f * u;
                lower += 2;
            }
        } else if (i == kRings - 1) {
            for (k = 0; k < kSides; k++) {
                upper->a = 0;
                upper->u = 4096.0f * u;
                upper += 2;
            }
        } else {
            for (k = 0; k < kSides; k++) {
                lower->a = upper->a = alpha;
                lower->u = upper->u = 4096.0f * u;
                upper += 2;
                lower += 2;
            }
        }
    }
    self->mScroll = 128;
    if (self->mScroll > 128) {
        self->mScroll = 32;
    }
    if (self->mFalls) {
        self->mLeft -= 2;
    } else {
        self->mLeft--;
    }
    if (self->mLeft <= 0) {
        ActorEnd(self);
    }
}

static void WaterColumnEnd(WaterColumn* self) {
    Target* target;
    s32 i;

    if (self->mSlot != -1) {
        gWaterColumnUsed[self->mSlot] = 0;
    }
    self->mPrims[1] = fn_7F1C6BB4(self->mPrims[1]);
    self->mPrims[0] = fn_7F1C6BB4(self->mPrims[0]);
    TargetEnd(&self->mTarget);
    target = &self->mTarget;
    if (target != NULL) {
        TargetForget(&self->mTarget);
        TargetEnd(&self->mTarget);
    }
    for (i = 0; i < kRings; i++) {
        target = &self->mRings[i];
        if (target != NULL) {
            TargetEnd(target);
        }
    }
}

static void WaterColumnFill(WaterColumn* self, Prim* prim, Texture* texture) {
    s32 i;
    PrimVertex* vertex0;
    f32 top;
    f32* sine;
    f32 next, step;
    PrimVertex* vertex1;
    f32* cosine;
    s32 k, strip;
    f32 u;

    self->mPictureStart = texture->mU;
    self->mPictureLength = texture->mScaleU;
    sine = sSin;
    cosine = sCos;
    for (i = 0; i < kSides; i++) {
        f32 angle = 2.0f * PI * i / 31.0f;

        *sine++ = sinf(angle);
        *cosine++ = cosf(angle);
    }
    step = 2.0f * texture->mScaleV / 62.0f;
    top = texture->mV;
    vertex0 = prim->mVertices[0];
    vertex1 = prim->mVertices[1];
    for (strip = 0; strip < kStrips; strip++) {
        u = texture->mScaleU * strip / 3.0f;
        next = texture->mScaleU * (strip + 1) / 3.0f;
        for (k = 0; k < 2 * kSides; k++) {
            if (k & 1) {
                vertex1->u = vertex0->u = 4096.0f * next;
            } else {
                vertex1->u = vertex0->u = 4096.0f * u;
            }
            vertex1->v = vertex0->v = (s32)(4096.0f * (top + (k >> 1) * step));
            vertex1->q = vertex0->q = 0x1000;
            vertex1->mFlags = vertex0->mFlags = k == 0 ? 0x8FFF : 0xFFF;
            vertex1->r = vertex0->r = 0x50;
            vertex1->g = vertex0->g = 0x50;
            vertex1->b = vertex0->b = 0x50;
            vertex1->a = vertex0->a = 0;
            vertex0++;
            vertex1++;
        }
    }
}

static s32 WaterColumnInit(WaterColumn* self, Vec4* at, f32 radius, f32 height) {
    f32 water;
    Vec4 size;
    Vec4 place;
    Angles turn;
    f32 heights[2];
    Prim* prim;
    Prim* prim2;
    Texture* texture;
    s32 i;

    self->mFalls = 0;
    water = fn_7F0224C0(at->x);
    place.x = at->x;
    place.y = water;
    place.z = at->z;
    if (fn_7F106A30(MapsGrounds(gTextureSet), &place, 0xF, 0) & 2) {
        s32 room;

        fn_7F106FC0(heights);
        room = 0.5f * (heights[1] - water);
        if (height > room) {
            height = room;
        }
    }
    self->mPlace = *at;
    self->mPlace.y = water;
    self->mTopRadius = 0.3f * radius;
    self->mFoot = radius - self->mTopRadius;
    self->mSpread = 0.25f * (4.0f * radius) / 96.0f;
    self->mHeightBefore = height;
    self->mHeight = height;
    self->mRise = 0.125f * height;
    self->mScroll = 32;
    self->mLeft = 96;
    self->mTime = 96;
    turn.x = 0;
    turn.y = Random() >> 8 & 0xFFF;
    turn.z = 0;
    TransformMake(at, &turn);
    TransformGet2(&self->mMatrices[0]);
    self->mMatrices[0].mRow[3].y = water;
    self->mMatrices[0].mRow[0].x *= 0.95f;
    self->mMatrices[0].mRow[1].y *= 0.95f;
    self->mMatrices[0].mRow[2].z *= 0.95f;
    turn.y += ((Random() >> 8 & 1) * 2 - 1) * 128;
    TransformMake(at, &turn);
    TransformGet2(&self->mMatrices[1]);
    self->mMatrices[1].mRow[3].y = water;
    texture = TextureFind(0x7AA8E6);
    prim = self->mPrims[0] = PrimNew(0xB0002, kStrips, 2 * kSides, 0);
    if (prim == NULL) {
        return -1;
    }
    WaterColumnFill(self, prim, texture);
    PrimSetTexture(prim, texture);
    prim->mAlpha = 0x48;
    prim->mPriority = -1000;
    prim->mParent = &self->mMatrices[0];
    prim2 = self->mPrims[1] = PrimNew(0xB0002 | kPrimNoBuffers, kStrips, 2 * kSides, 0);
    if (prim2 == NULL) {
        return -1;
    }
    PrimSetBuffers(prim2, prim->mPoints[0], prim->mPoints[1], prim->mVertices[0], prim->mVertices[1]);
    PrimSetTexture(prim2, texture);
    prim2->mAlpha = 0x42;
    prim2->mPriority = 1000;
    prim2->mParent = &self->mMatrices[1];
    prim->mHidden |= 0x3000;
    prim2->mHidden |= 0x3000;
    self->mWidest = 0.5f * (4.3f * radius);
    size.x = self->mWidest;
    size.y = 5000.0f;
    size.z = self->mWidest;
    place.x = at->x;
    place.y = 2500.0f + at->y;
    place.z = at->z;
    TargetInit(&self->mTarget, 0x02061001, gTextureSet, 3, &size, &place);
    TargetAdd(&self->mTarget);
    for (i = 0; i < kRings; i++) {
        TargetInit(&self->mRings[i], 0x02005001, 0, 3, &lbl_7F493220, &lbl_7F493220);
        TargetSetFunc(&self->mRings[i], WaterColumnHit, self);
    }
    TargetAddParts(&self->mTarget, self->mRings, kRings, 0);
    for (i = 0; i < kColumns; i++) {
        if (!gWaterColumnUsed[i]) {
            gWaterColumnUsed[i] = 1;
            gWaterColumnPlaces[i] = self->mPlace;
            self->mSlot = i;
            break;
        }
    }
    return 0;
}

void* NewWaterColumn(Vec4* at, s32 shown, f32 radius, f32 height) {
    WaterColumn* self = ActorNew(6, kActorNoLowMemory, sizeof(WaterColumn), 0);

    if (self != NULL) {
        ActorSetFuncs(self, (ActorFunc)WaterColumnUpdate, (ActorFunc)WaterColumnEnd);
        self->mActor.mFlags |= 0x80;
        self->mActor.mSibling = NULL;
        self->mActor.mOwner = NULL;
        self->mActor.mChild = NULL;
        self->mActor.mMessage = ActorDefaultMessage;
        self->mShown = shown;
        self->mSlot = -1;
        if (WaterColumnInit(self, at, radius, height) < 0) {
            ActorEnd(self);
            return NULL;
        }
    }
    return self;
}
