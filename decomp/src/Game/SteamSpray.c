#include "Engine/Actor.h"
#include "Engine/Prim.h"
#include "Engine/Texture.h"

/* Four puffs that jump up from a jet of steam, grow quickly and fade: the picture's other effect of steam of kind 10 (Game/PipeSteam.c). */

#define PI 3.1415927f
#define PUFFS 4
#define FRAMES 256
#define FULL_SIZE 1500

typedef struct SteamSpray {
    Actor mActor;                   /* 0x00 */
    Texture* mTexture;              /* 0x30  another picture, never shown */
    Prim* mPrim;                    /* 0x34 */
    Matrix mMatrix;                 /* 0x38  where the jet is */
    s32 mFrame;                     /* 0x78 */
    s32 mSizes[PUFFS];              /* 0x7C  from the middle to a corner */
    s32 mAngles[PUFFS];             /* 0x8C  of that corner, in degrees */
    Vec4 mSpeeds[PUFFS];            /* 0x9C */
} SteamSpray;
CHECK_SIZEOF(SteamSpray, 0xDC);

/* the size goes an eighth of the way to its end, and the corner where that puts it */
#define GROW(sprite, size, angle)                                       \
    *(size) += (FULL_SIZE - *(size)) * 0x2000 / 0x10000;                \
    (sprite)->mWidth = *(size) * cosf(PI * *(angle) / 180.0f);          \
    (sprite)->mHeight = *(size) * sinf(PI * *(angle) / 180.0f)

static void SteamSprayUpdate(SteamSpray* self) {
    Vec4* before;
    Vec4* point;
    Vec4* speed;
    PrimSprite* spriteBefore;
    PrimSprite* sprite;
    s32 i;
    s32* size;
    s32* angle;
    Prim* prim;
    s32 buffer;

    if (self->mFrame > FRAMES) {
        ActorEnd(self);
        return;
    }
    prim = self->mPrim;
    prim->mBuffer ^= 1;
    buffer = prim->mBuffer;
    PrimUseTexture(prim, gTextureSet);
    before = prim->mPoints[1 - buffer];
    spriteBefore = prim->mVertices[1 - buffer];
    point = prim->mPoints[buffer];
    sprite = prim->mVertices[buffer];
    size = self->mSizes;
    angle = self->mAngles;
    speed = self->mSpeeds;
    for (i = 0; i < PUFFS; i++) {
        if (spriteBefore->a < 1) {
            sprite->a = 0;
            sprite->mWidth = 0;
            sprite->mHeight = 0;
        } else if (i == self->mFrame % 16) {
            sprite->a = spriteBefore->a - 1;
            GROW(sprite, size, angle);
        } else {
            sprite->a = spriteBefore->a;
            GROW(sprite, size, angle);
        }
        point->x = before->x + speed->x;
        point->y = before->y + speed->y;
        point->z = before->z + speed->z;
        speed->y -= 0.3f;
        before++;
        point++;
        sprite++;
        spriteBefore++;
        size++;
        angle++;
        speed++;
    }
    self->mFrame++;
}

static void SteamSprayEnd(SteamSpray* self) {
    if (self->mPrim != NULL) {
        PrimDelete(self->mPrim);
    }
}

static s32 SteamSprayInit(SteamSpray* self, const Matrix* at) {
    Prim* prim;
    Texture* texture;
    Vec4* point;
    Vec4* point2;
    Vec4* speed;
    PrimSprite* sprite;
    PrimSprite* sprite2;
    s32 i;
    s32* size;
    s32* angle;

    prim = self->mPrim = PrimNew(0xA0005, 1, PUFFS, 0);
    if (prim == NULL) {
        return -1;
    }
    self->mTexture = TextureFind(0x98909E);
    texture = TextureFind(0x9695E3);
    if (texture == NULL) {
        return -1;
    }
    PrimSetTexture(prim, texture);
    prim->mAlpha = 0x44;
    self->mFrame = 0;
    self->mMatrix = *at;
    point = prim->mPoints[0];
    point2 = prim->mPoints[1];
    sprite = prim->mVertices[0];
    sprite2 = prim->mVertices[1];
    size = self->mSizes;
    angle = self->mAngles;
    speed = self->mSpeeds;
    for (i = 0; i < PUFFS; i++) {
        speed->x = 20.0f * Random01() - 10.0f;
        speed->y = 20.0f * Random01();
        speed->z = 20.0f * Random01() - 10.0f;
        point->x = at->mRow[3].x + speed->x;
        point->y = at->mRow[3].y + speed->y;
        point->z = at->mRow[3].z + speed->z;
        point->w = 1.0f;
        *point2++ = *point++;
        sprite->u0 = 0;
        sprite->v0 = 0;
        sprite->u1 = 0x1000;
        sprite->v1 = 0x1000;
        *size = (u32)Random() % 500 + 100;
        *angle = (u32)Random() % 360;
        sprite->mWidth = *size * cosf(PI * *angle / 180.0f);
        sprite->mHeight = *size * sinf(PI * *angle / 180.0f);
        sprite->b = 255;
        sprite->g = 255;
        sprite->r = 255;
        sprite->a = 8;
        *sprite2++ = *sprite++;
        speed++;
        size++;
        angle++;
    }
    return 0;
}

void* fn_7F22D458(const Matrix* at) {
    SteamSpray* self = ActorNew(6, kActorNoLowMemory, sizeof(SteamSpray), 0);

    if (self != NULL) {
        ActorSetFuncs(self, (ActorFunc)SteamSprayUpdate, (ActorFunc)SteamSprayEnd);
        self->mActor.mFlags |= 0x80;
        self->mActor.mSibling = NULL;
        self->mActor.mOwner = NULL;
        self->mActor.mChild = NULL;
        self->mActor.mMessage = ActorDefaultMessage;
        if (SteamSprayInit(self, at) < 0) {
            ActorEnd(self);
            return NULL;
        }
    }
    return self;
}
