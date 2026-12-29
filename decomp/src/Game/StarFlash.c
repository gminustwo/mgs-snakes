#include "Engine/Actor.h"
#include "Engine/Light.h"
#include "Engine/Prim.h"
#include "Engine/Texture.h"
#include "Engine/Transform.h"
#include "Game/CurveTools.h"
#include "Game/StarFlash.h"
#include "Runtime/String.h"

/* A flash as at a gun's muzzle (a guess): five rays around the z axis of a matrix and one along it, each of small pictures, with a light.
   The one along the axis lights up from its beginning to its end within three frames; then all is over. */

enum { kRays = 5, kRayPuffs = 8, kAxisPuffs = 16, kPuffs = kRays * kRayPuffs + kAxisPuffs };

typedef struct StarFlash {
    Actor mActor;                           /* 0x000 */
    Prim* mPrim;                            /* 0x030 */
    Texture* mTexture;                      /* 0x034 */
    Matrix mPlace;                          /* 0x038 */
    Vec4 mPoints[kRays][kRayPuffs];         /* 0x078  w isn't set */
    f32 mAlphas[kRays][kRayPuffs];          /* 0x2F8 */
    f32 mSizes[kRays][kRayPuffs];           /* 0x398  mm */
    Vec4 mAxisPoints[kAxisPuffs];           /* 0x438 */
    f32 mAxisAlphas[kAxisPuffs];            /* 0x538 */
    f32 mAxisSizes[kAxisPuffs];             /* 0x578 */
    f32 mRed, mGreen, mBlue;                /* 0x5B8 */
    f32 mAlpha;                             /* 0x5C4 */
} StarFlash;
CHECK_SIZEOF(StarFlash, 0x5C8);

static void StarFlashUpdate(StarFlash* self) {
    PrimSprite* sprite;
    Vec4* point;
    s32 i, k, buffer;

    self->mPrim->mBuffer ^= 1;
    buffer = self->mPrim->mBuffer;
    sprite = self->mPrim->mVertices[buffer];
    point = self->mPrim->mPoints[buffer];
    for (i = 0; i < kRays; i++) {
        for (k = 0; k < kRayPuffs; k++) {
            point->x = self->mPoints[i][k].x;
            point->y = self->mPoints[i][k].y;
            point->z = self->mPoints[i][k].z;
            point++;
            sprite->a = self->mAlphas[i][k];
            sprite++;
        }
    }
    for (i = 0; i < kAxisPuffs; i++) {
        point->x = self->mAxisPoints[i].x;
        point->y = self->mAxisPoints[i].y;
        point->z = self->mAxisPoints[i].z;
        sprite->a = self->mAxisAlphas[i];
        self->mAxisAlphas[i] += self->mAlpha * (1.4f - i / 16.0f);
        if (self->mAxisAlphas[i] > self->mAlpha) {
            self->mAxisAlphas[i] = self->mAlpha;
        }
        point++;
        sprite++;
    }
    if (self->mAxisAlphas[kAxisPuffs - 1] >= self->mAlpha) {
        ActorEnd(self);
    } else {
        LightAddPoint(&self->mAxisPoints[0], 2000.0f, 4000.0f, 0x78320000, 0x300);
    }
}

static void StarFlashEnd(StarFlash* self) {
    self->mPrim = EffectPrimEnd(self->mPrim);
}

static s32 StarFlashInit(StarFlash* self, const Matrix* place, u32 color, f32 size) {
    Vec4 turned, at;                /* w isn't set */
    u16 angle, quarterOn;
    s32 i, k;
    f32 step;

    self->mPlace = *place;
    self->mRed = (s32)(color & 0xFF);
    self->mGreen = (s32)(color >> 8 & 0xFF);
    self->mBlue = (s32)(color >> 16 & 0xFF);
    self->mAlpha = (s32)(color >> 24);
    angle = RandomDegrees();
    for (i = 0; i < kRays; i++) {
        step = 4.0f + 2.0f * Random01();
        angle = angle + RandomBelow(30) + 57;
        for (k = 0; k < kRayPuffs; k++) {
            at.x = (k + 3) * (12.5f * SinDegrees(&angle));
            quarterOn = angle + 90;
            at.y = (k + 3) * (12.5f * SinDegrees(&quarterOn));
            at.z = step * k;
            self->mAlphas[i][k] = 0.5f * self->mAlpha;
            self->mSizes[i][k] = size * (70.0f * (1.0f - i / 56.0f));
            TransformSet(&self->mPlace);
            TransformDirections(&at, &turned, 1);
            self->mPoints[i][k].x = turned.x + self->mPlace.mRow[3].x;
            self->mPoints[i][k].y = turned.y + self->mPlace.mRow[3].y;
            self->mPoints[i][k].z = turned.z + self->mPlace.mRow[3].z;
        }
    }
    for (i = 0; i < kAxisPuffs; i++) {
        at.x = 0.0f;
        at.y = 0.0f;
        at.z = 13.75f * i;
        self->mAxisAlphas[i] = 0.0f;
        self->mAxisSizes[i] = size * (70.0f * (1.0f - i / 56.0f));
        TransformSet(&self->mPlace);
        TransformDirections(&at, &turned, 1);
        self->mAxisPoints[i].x = turned.x + self->mPlace.mRow[3].x;
        self->mAxisPoints[i].y = turned.y + self->mPlace.mRow[3].y;
        self->mAxisPoints[i].z = turned.z + self->mPlace.mRow[3].z;
    }
    return 0;
}

/* The rays show one of the four quarters of the picture, 48 pixels wide, the axis always the first. */
static s32 StarFlashMakeVertices(Prim* prim, Texture* texture, StarFlash* self) {
    Vec4* point;
    PrimSprite* sprite;
    s32 i, k, picture;
    f32 u, v, pixelU, pixelV, width, height, width2, height2, angle2, angle;

    prim->mPriority = 0;
    PrimSetTexture(prim, texture);
    prim->mAlpha = 0x48;
    point = prim->mPoints[0];
    sprite = prim->mVertices[0];
    for (i = 0; i < kRays; i++) {
        for (k = 0; k < kRayPuffs; k++) {
            picture = RandomBelow(4);
            point->x = self->mPoints[i][k].x;
            point->y = self->mPoints[i][k].y;
            point->z = self->mPoints[i][k].z;
            u = picture % 2 * (48.0f * (pixelU = texture->mScaleU / 95.0f)) + texture->mU;
            v = picture / 2 * (48.0f * (pixelV = texture->mScaleV / 95.0f)) + texture->mV;
            angle = 6.2831874f * Random01();
            sprite->mWidth = self->mSizes[i][k] * cosf(angle);
            sprite->mHeight = self->mSizes[i][k] * sinf(angle);
            sprite->u0 = ToTexCoord(u);
            sprite->v0 = ToTexCoord(v);
            width = 47.0f * pixelU;
            sprite->u1 = ToTexCoord(width + u);
            height = 47.0f * pixelV;
            sprite->v1 = ToTexCoord(height + v);
            sprite->r = self->mRed;
            sprite->g = self->mGreen;
            sprite->b = self->mBlue;
            sprite->a = 0;
            point++;
            sprite++;
        }
    }
    for (i = 0; i < kAxisPuffs; i++) {
        point->x = self->mAxisPoints[i].x;
        point->y = self->mAxisPoints[i].y;
        point->z = self->mAxisPoints[i].z;
        u = texture->mU;
        v = texture->mV;
        width2 = 47.0f * (texture->mScaleU / 95.0f);
        height2 = 47.0f * (texture->mScaleV / 95.0f);
        angle2 = 6.2831874f * Random01();
        sprite->mWidth = self->mAxisSizes[i] * cosf(angle2);
        sprite->mHeight = self->mAxisSizes[i] * sinf(angle2);
        sprite->u0 = ToTexCoord(u);
        sprite->v0 = ToTexCoord(v);
        sprite->u1 = ToTexCoord(width2 + u);
        sprite->v1 = ToTexCoord(height2 + v);
        sprite->r = self->mRed;
        sprite->g = self->mGreen;
        sprite->b = self->mBlue;
        sprite->a = 0;
        point++;
        sprite++;
    }
    memcpy(prim->mPoints[1], prim->mPoints[0], kPuffs * sizeof(Vec4));
    memcpy(prim->mVertices[1], prim->mVertices[0], kPuffs * sizeof(PrimSprite));
    return 1;
}

static s32 StarFlashMakePrim(StarFlash* self) {
    Prim* prim;
    Texture* texture;

    prim = self->mPrim = PrimNew(0xA0005, kPuffs, 1, 0);
    if (prim == NULL) {
        return -1;
    }
    texture = self->mTexture = TextureFind(0x4407D7);
    if (texture == NULL) {
        return -1;
    }
    StarFlashMakeVertices(prim, texture, self);
    prim->mFlags |= 0xE000;
    return 0;
}

void* NewStarFlash(const Matrix* place, u32 color, f32 size) {
    StarFlash* self = ActorNew(6, kActorNoLowMemory, sizeof(StarFlash), 0);

    if (self != NULL) {
        ActorSetFuncs(self, (ActorFunc)StarFlashUpdate, (ActorFunc)StarFlashEnd);
        self->mActor.mFlags |= 0x80;
        self->mActor.mSibling = NULL;
        self->mActor.mOwner = NULL;
        self->mActor.mChild = NULL;
        self->mActor.mMessage = ActorDefaultMessage;
        if (StarFlashInit(self, place, color, size) < 0) {
            return NULL;
        }
        if (StarFlashMakePrim(self) < 0) {
            ActorEnd(self);
            return NULL;
        }
    }
    return self;
}
