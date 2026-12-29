#include "Engine/Actor.h"
#include "Engine/Prim.h"
#include "Engine/Texture.h"
#include "Engine/Vector.h"
#include "Game/CurveTools.h"
#include "Game/SprayDots.h"
#include "Runtime/String.h"

/* Game/SpraySource.c makes it. */

enum { kPieces = 8, kDotsInPiece = 16, kDots = kPieces * kDotsInPiece };

typedef struct SprayDots {
    Actor mActor;                   /* 0x000 */
    Prim* mPrim;                    /* 0x030 */
    Vec4 mSpeeds[kDots];            /* 0x034 */
    f32 mWidths[kDots];             /* 0x834  how large they become */
    f32 mHeights[kDots];            /* 0xA34 */
    f32 mAlphas[kDots];             /* 0xC34  1 down to 0 */
    Matrix* mPlace;                 /* 0xE34 */
    Vec4 mOffset;                   /* 0xE38  not read; w isn't set */
    f32 mSpeed;                     /* 0xE48 */
    u32 mColor;                     /* 0xE4C */
    f32 mAlpha;                     /* 0xE50 */
    u8 xe54_[0x40];
} SprayDots;
CHECK_SIZEOF(SprayDots, 0xE94);

/* one side of a sprite, on its way to a size that may be below 0 */
#define GROW(side, most)                            \
    vertex->side = (s32)(1.07f * before->side);     \
    if (most > 0.0f) {                              \
        if (vertex->side > most) {                  \
            vertex->side = (s32)most;               \
        }                                           \
    } else if (vertex->side < most) {               \
        vertex->side = (s32)most;                   \
    }

static void SprayDotsUpdate(SprayDots* self) {
    PrimSprite* vertex;
    PrimSprite* before;
    Vec4* point;
    Vec4* from;
    s32 i, buffer, other;

    self->mPrim->mBuffer ^= 1;
    buffer = self->mPrim->mBuffer;
    other = 1 - buffer;
    vertex = self->mPrim->mVertices[buffer];
    before = self->mPrim->mVertices[other];
    point = self->mPrim->mPoints[buffer];
    from = self->mPrim->mPoints[other];
    for (i = 0; i < kDots; i++) {
        point->x = from->x + self->mSpeeds[i].x;
        point->y = from->y + self->mSpeeds[i].y;
        point->z = from->z + self->mSpeeds[i].z;
        vertex->a = self->mAlpha * self->mAlphas[i];
        GROW(mWidth, self->mWidths[i])
        GROW(mHeight, self->mHeights[i])
        if (self->mAlphas[i] <= 0.0f) {
            vertex->mWidth = 0;
            vertex->mHeight = 0;
        }
        point++;
        from++;
        vertex++;
        before++;
    }
    for (i = 0; i < kDots; i++) {
        self->mSpeeds[i].x *= 0.9999f;
        self->mSpeeds[i].y -= 0.75f;
        self->mSpeeds[i].y *= 0.9999f;
        self->mSpeeds[i].z *= 0.9999f;
        self->mAlphas[i] -= 0.01f;
        if (self->mAlphas[i] < 0.0f) {
            self->mAlphas[i] = 0.0f;
        }
    }
    if (self->mAlphas[kDots - 1] <= 0.0f) {
        ActorEnd(self);
    }
}

static void SprayDotsEnd(SprayDots* self) {
    self->mPrim = EffectPrimEnd(self->mPrim);
}

static void SprayDotsInit(SprayDots* self, Matrix* place, Vec4* offset, Vec4* goal, u32 color, f32 speed) {
    s32 i;
    Vec4 way;
    f32 x, y, angle, reach, z, length, part;

    self->mColor = color;
    self->mAlpha = (s32)(self->mColor >> 24);
    self->mPlace = place;
    self->mOffset.x = offset->x;
    self->mOffset.y = offset->y;
    self->mOffset.z = offset->z;
    self->mSpeed = speed;
    x = goal->x - self->mPlace->mRow[3].x;
    y = goal->y - self->mPlace->mRow[3].y;
    z = goal->z - self->mPlace->mRow[3].z;
    for (i = 0; i < kDots; i++) {
        way.x = x;
        way.y = y;
        way.z = z;
        length = VecLength(&way);
        if (Random01() < 0.3f) {
            reach = length;
        } else {
            reach = 0.2f * length;
        }
        way.x += reach * RandomBothWays();
        way.y += reach * RandomBothWays();
        way.z += reach * RandomBothWays();
        if (0.0f != length) {
            way.x /= length;
            way.y /= length;
            way.z /= length;
        }
        if (i == 0) {
            part = 10.0f;
        } else {
            part = 3.0f * RandomBothWays() + 10.0f;
        }
        self->mSpeeds[i].x = speed * (way.x * part);
        self->mSpeeds[i].y = speed * (way.y * part);
        self->mSpeeds[i].z = speed * (way.z * part);
        self->mAlphas[i] = 1.0f;
        angle = 2.0f * 3.1415937f * Random01();
        self->mWidths[i] = 10.0f + (s32)(10.0f * cosf(angle));
        self->mHeights[i] = 10.0f + (s32)(10.0f * sinf(angle));
    }
}

static s32 SprayDotsMakeSprites(Prim* prim, Texture* texture, SprayDots* self) {
    Vec4* point;
    PrimSprite* sprite;
    s32 i, k;
    f32 x, y, z;

    prim->mPriority = 0;
    x = self->mPlace->mRow[3].x;
    y = self->mPlace->mRow[3].y;
    z = self->mPlace->mRow[3].z;
    PrimSetTexture(prim, texture);
    prim->mAlpha = 0x44;
    point = prim->mPoints[0];
    sprite = prim->mVertices[0];
    for (i = 0; i < kPieces; i++) {
        for (k = 0; k < kDotsInPiece; k++) {
            point->x = x;
            point->y = y;
            point->z = z;
            /* the size of the dot with the piece's number: the game's mistake */
            if (self->mWidths[i] > 0.0f) {
                sprite->mWidth = 5.0f * Random01();
            } else {
                sprite->mWidth = 5.0f * -Random01();
            }
            if (self->mHeights[i] > 0.0f) {
                sprite->mHeight = 5.0f * Random01();
            } else {
                sprite->mHeight = 5.0f * -Random01();
            }
            sprite->u0 = 0;
            sprite->v0 = 0;
            sprite->u1 = 0x1000;
            sprite->v1 = 0x1000;
            sprite->r = self->mColor;
            sprite->g = self->mColor >> 8;
            sprite->b = self->mColor >> 16;
            sprite->a = self->mColor >> 24;
            point++;
            sprite++;
        }
    }
    memcpy(prim->mPoints[1], prim->mPoints[0], kDots * sizeof(Vec4));
    memcpy(prim->mVertices[1], prim->mVertices[0], kDots * sizeof(PrimSprite));
    return 1;
}

static s32 SprayDotsMake(SprayDots* self, Matrix* place, Vec4* offset, Vec4* goal, u32 color, f32 speed) {
    Prim* prim;
    Texture* texture;

    prim = self->mPrim = PrimNew(0xA0005, kPieces, kDotsInPiece, 0);
    if (prim == NULL) {
        return -1;
    }
    texture = TextureFind(0x68CB18);
    if (texture == NULL) {
        return -1;
    }
    SprayDotsInit(self, place, offset, goal, color, speed);
    SprayDotsMakeSprites(prim, texture, self);
    prim->mFlags |= 0xE000;
    return 0;
}

void* NewSprayDots(Matrix* place, Vec4* offset, Vec4* goal, u32 color, f32 speed) {
    SprayDots* self;

    if (place == NULL || goal == NULL) {
        return NULL;
    }
    self = ActorNew(6, kActorNoLowMemory, sizeof(SprayDots), 0);
    if (self != NULL) {
        ActorSetFuncs(self, (ActorFunc)SprayDotsUpdate, (ActorFunc)SprayDotsEnd);
        self->mActor.mFlags |= 0x80;
        self->mActor.mSibling = NULL;
        self->mActor.mOwner = NULL;
        self->mActor.mChild = NULL;
        self->mActor.mMessage = ActorDefaultMessage;
        if (SprayDotsMake(self, place, offset, goal, color, speed) < 0) {
            ActorEnd(self);
            return NULL;
        }
    }
    return self;
}
