#include "Engine/Actor.h"
#include "Engine/Matrix.h"
#include "Engine/NameHash.h"
#include "Engine/Transform.h"
#include "Game/Body.h"
#include "Game/Effects.h"
#include "Game/GunSling.h"
#include "Runtime/String.h"

/* The sling of a guard's rifle: four strips between the straps on his chest, the gun and a ring that hangs in the middle of them. */

enum { kStrips = 4, kStripPoints = 4 };

typedef struct GunSling {
    Actor mActor;                   /* 0x000 */
    Body mStraps;                   /* 0x030  on the chest */
    Body mRing;                     /* 0x05C */
    Prim* mPrim;                    /* 0x088 */
    Matrix* mChest;                 /* 0x08C */
    Matrix* mGun;                   /* 0x090 */
    Lighting* mLighting;            /* 0x094 */
    Vec4 mPoints[kStrips * kStripPoints];       /* 0x098  what is drawn */
    Vec4 mRingPlace;                /* 0x198 */
    Angles mRingAngles;             /* 0x1A8 */
    Vec4 mSides[kStrips * 4];       /* 0x1B0  a corner of each strip and its neighbors, for its light; the fourth isn't used */
    Vec4 mOnChest[8];               /* 0x2B0  where it is sewn on, seen from the chest */
    Vec4 mOnGun[4];                 /* 0x330  and from the gun */
    Body* mWearer;                  /* 0x370 */
    s32 x374_;
} GunSling;
CHECK_SIZEOF(GunSling, 0x378);
CHECK_OFFSETOF(GunSling, mOnChest, 0x2B0);

enum { kChestPart = 2 };

static Vec4 sMiddle[2];             /* 80570A60  the ring's place, and what is a little above it */

static void PointThrough(Matrix* by, Vec4* from, Vec4* to) {
    TransformSet(by);
    TransformPoints(from, to, 1);
}

static void GunSlingLight(GunSling* self, Prim* prim, Lighting* lighting) {
    Vec4 ways[2];
    s32 colors[kStrips];
    Vec4 normal;
    PrimVertex* vertex;
    s32 i, k;

    for (i = 0; i < kStrips; i++) {
        PSVEC4Subtract(&self->mSides[i * 4 + 2], &self->mSides[i * 4], &ways[0]);
        PSVEC4Subtract(&self->mSides[i * 4 + 1], &self->mSides[i * 4], &ways[1]);
        VecNormalize(&ways[0], &ways[0]);
        VecNormalize(&ways[1], &ways[1]);
        fn_7F1156FC(&normal, &ways[0], &ways[1]);
        VecNormalize(&normal, &normal);
        colors[i] = fn_7F22F7F8(&normal, lighting);
    }
    vertex = prim->mVertices[prim->mBuffer];
    for (i = 0; i < kStrips; i++) {
        for (k = 0; k < kStripPoints; k++) {
            if (k % 2 == 0) {
                vertex->r = colors[i] & 0xFF;
                vertex->g = (colors[i] >> 8) & 0xFF;
                vertex->b = (colors[i] >> 16) & 0xFF;
            } else {
                vertex->r = colors[2] & 0xFF;
                vertex->g = (colors[2] >> 8) & 0xFF;
                vertex->b = (colors[2] >> 16) & 0xFF;
            }
            vertex++;
        }
    }
}

static void VecDivide(Vec4* to, const Vec4* from, f32 by) {
    to->x = from->x / by;
    to->y = from->y / by;
    to->z = from->z / by;
}

static Vec4 sAboveRing = {0.0f, 35.0f, 0.0f, 0.0f};

static void GunSlingPlaceRing(GunSling* self) {
    Matrix matrix;
    Vec4 sum;
    Vec4 way;
    Vec4 middle1;
    Vec4 middle2;

    PSVEC4Add(&self->mPoints[1], &self->mPoints[7], &middle1);
    VecDivide(&middle1, &middle1, 2.0f);
    PSVEC4Add(&self->mPoints[1], &self->mPoints[12], &middle2);
    VecDivide(&middle2, &middle2, 2.0f);
    PSVEC4Add(&self->mPoints[1], &middle1, &sum);
    PSVEC4Add(&sum, &middle2, &sum);
    VecDivide(&sMiddle[0], &sum, 3.0f);
    PSVEC4Subtract(&sMiddle[0], &self->mPoints[12], &way);
    self->mRingAngles.x = fn_7F1741D8(&way) - 0x800;
    self->mRingAngles.y = fn_7F174188(&way) - 0x400;
    self->mRingAngles.z = 0;
    self->mRingPlace = sMiddle[0];
    TransformMake(&self->mRingPlace, &self->mRingAngles);
    TransformToObject(self->mRing.mObject);
    TransformMove(&sAboveRing);
    TransformGet2(&matrix);
    MatrixReadPlace(&matrix, &sMiddle[1]);
}

static void GunSlingPlace(GunSling* self) {
    PointThrough(self->mChest, &self->mOnChest[0], &self->mPoints[0]);
    PointThrough(self->mChest, &self->mOnChest[1], &self->mPoints[2]);
    PointThrough(self->mGun, &self->mOnGun[0], &self->mPoints[1]);
    PointThrough(self->mGun, &self->mOnGun[1], &self->mPoints[3]);
    PointThrough(self->mGun, &self->mOnGun[2], &self->mPoints[7]);
    PointThrough(self->mGun, &self->mOnGun[3], &self->mPoints[5]);
    PointThrough(self->mGun, &self->mOnGun[0], &self->mPoints[9]);
    PointThrough(self->mGun, &self->mOnGun[1], &self->mPoints[11]);
    PointThrough(self->mChest, &self->mOnChest[2], &self->mPoints[12]);
    PointThrough(self->mChest, &self->mOnChest[3], &self->mPoints[14]);
    GunSlingPlaceRing(self);
    self->mPoints[6] = sMiddle[0];
    self->mPoints[4] = sMiddle[1];
    self->mPoints[10] = sMiddle[0];
    self->mPoints[8] = sMiddle[1];
    self->mPoints[15] = sMiddle[0];
    self->mPoints[13] = sMiddle[1];
    memcpy(self->mPrim->mPoints[self->mPrim->mBuffer], self->mPoints, sizeof(self->mPoints));
    PointThrough(self->mChest, &self->mOnChest[4], &self->mSides[0]);
    PointThrough(self->mChest, &self->mOnChest[5], &self->mSides[1]);
    self->mSides[2] = self->mPoints[0];
    self->mSides[3] = self->mPoints[2];
    self->mSides[4] = self->mPoints[10];
    self->mSides[5] = self->mPoints[8];
    self->mSides[6] = self->mPoints[7];
    self->mSides[7] = self->mPoints[5];
    self->mSides[8] = self->mPoints[1];
    self->mSides[9] = self->mPoints[3];
    self->mSides[10] = self->mPoints[8];
    self->mSides[11] = self->mPoints[10];
    self->mSides[12] = self->mPoints[12];
    self->mSides[13] = self->mPoints[14];
    PointThrough(self->mChest, &self->mOnChest[6], &self->mSides[14]);
    PointThrough(self->mChest, &self->mOnChest[7], &self->mSides[15]);
}

static void GunSlingFollow(GunSling* self) {
    if (self->mWearer->mObject->mFlags & 0x4003080) {
        self->mStraps.mObject->mFlags |= 0x3000;
        self->mRing.mObject->mFlags |= 0x3000;
        self->mPrim->mFlags |= 0x3000;
    } else {
        self->mStraps.mObject->mFlags &= ~0x3000;
        self->mRing.mObject->mFlags &= ~0x3000;
        self->mPrim->mFlags &= ~0x3000;
    }
    fn_7F173C6C(&self->mStraps, self->mWearer->mTextureSet);
    fn_7F173C6C(&self->mRing, self->mWearer->mTextureSet);
    PrimUseTexture(self->mPrim, self->mWearer->mTextureSet);
}

static void GunSlingUpdate(GunSling* self) {
    GunSlingFollow(self);
    self->mPrim->mBuffer ^= 1;
    GunSlingPlace(self);
    GunSlingLight(self, self->mPrim, self->mLighting);
}

static void GunSlingEnd(GunSling* self) {
    fn_7F042AAC(&self->mStraps);
    fn_7F042AAC(&self->mRing);
    PrimDelete(self->mPrim);
}

#define CORNER(tu, tv, flags)   \
    vertex->u = tu;             \
    vertex->v = tv;             \
    vertex->q = 0x1000;         \
    vertex->mFlags = flags;     \
    vertex->r = 0x80;           \
    vertex->g = 0x80;           \
    vertex->b = 0x80;           \
    vertex->a = 0x80;           \
    vertex++

static void GunSlingMakeVertices(Prim* prim, Texture* texture) {
    PrimVertex* vertex = prim->mVertices[0];
    s32 i;

    for (i = 0; i < kStrips; i++) {
        CORNER(0, 0, 0x8FFF);
        CORNER(0x1000, 0, 0x8FFF);
        CORNER(0, 0x1000, 0xFFF);
        CORNER(0x1000, 0x1000, 0xFFF);
    }
    memcpy(prim->mVertices[1], prim->mVertices[0], kStrips * kStripPoints * sizeof(PrimVertex));
}

static s32 GunSlingInit(GunSling* self, Body* wearer, Body* gun, const Vec4* onChest, const Vec4* onGun, Lighting* lighting, s32 straps) {
    Texture* texture;
    Prim* prim;
    s32 i;

    fn_7F04272C(&self->mStraps, straps, 0x12);
    fn_7F042B74(&self->mStraps, wearer, kChestPart);
    fn_7F04272C(&self->mRing, NameHash("gbs_kanagu"), 0x12);
    ObjectSetLighting(self->mRing.mObject, wearer->mObject->mLight);
    self->mWearer = wearer;
    self->mChest = &wearer->mObject->mParts[kChestPart].mMatrix;
    self->mGun = &gun->mObject->mMatrix;
    self->mLighting = lighting;
    for (i = 0; i < 8; i++) {
        self->mOnChest[i] = *onChest++;
    }
    for (i = 0; i < 4; i++) {
        self->mOnGun[i] = *onGun++;
    }
    prim = self->mPrim = PrimNew(kPrimStrip | 0x10000 | kPrimTextured | kPrimFog, kStrips, kStripPoints, 0);
    texture = TextureFind(NameHash("gbs_ak_sling2"));
    PrimSetTexture(prim, texture);
    GunSlingMakeVertices(prim, texture);
    GunSlingPlace(self);
    self->x374_ = 0;
    return 0;
}

void* NewGunSling(Body* wearer, Body* gun, const Vec4* onChest, const Vec4* onGun, Lighting* lighting, s32 straps) {
    GunSling* self = ActorNew(8, 0x4000, sizeof(GunSling), 0x60);

    if (self != NULL) {
        ActorSetFuncs(self, (ActorFunc)GunSlingUpdate, (ActorFunc)GunSlingEnd);
        self->mActor.mFlags |= 0x80;
        self->mActor.mSibling = NULL;
        self->mActor.mOwner = NULL;
        self->mActor.mChild = NULL;
        self->mActor.mMessage = ActorDefaultMessage;
        if (GunSlingInit(self, wearer, gun, onChest, onGun, lighting, straps) < 0) {
            ActorEnd(self);
            return NULL;
        }
    }
    return self;
}
