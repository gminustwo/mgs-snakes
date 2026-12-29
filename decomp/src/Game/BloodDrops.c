#include "Engine/Actor.h"
#include "Engine/Channel.h"
#include "Engine/GameState.h"
#include "Engine/Prim.h"
#include "Engine/Transform.h"
#include "Game/Blood.h"
#include "Game/Effects.h"
#include "Sdk/MTX.h"

/* Drops of blood that fly off and fall. Those that come close to the camera leave a spot on the picture. */

enum { kDrops = 32, kFrames = 15 };

typedef struct BloodDrops {
    Actor mActor;                   /* 0x000 */
    s32 x30_;
    Prim* mPrim;                    /* 0x034 */
    s32 x38_;
    Vec4 mPlaces[kDrops];           /* 0x03C */
    Vec4 mSpeeds[kDrops];           /* 0x23C */
    s32 mFlies[kDrops];             /* 0x43C  0: it has left its spot */
    s32 x4bc_;                      /* 0x4BC  0 */
    s32 mLeft;                      /* 0x4C0  frames */
    s32 mMap;                       /* 0x4C4 */
    s32 x4c8_;
} BloodDrops;
CHECK_SIZEOF(BloodDrops, 0x4CC);

static void BloodDropsUpdate(BloodDrops* self) {
    Vec4 seen;
    Vec4 eye;
    s32 i;
    Vec4* speed;
    Vec4* place;
    Vec4* point;
    PrimSprite* sprite;
    s32* flies;
    s32 alpha;
    s32 buffer;

    PrimUseTexture(self->mPrim, gTextureSet);
    self->mPrim->mBuffer ^= 1;
    buffer = self->mPrim->mBuffer;
    TransformSet(&gChannels[kChannelMain].mWorldToScreen);
    alpha = self->mLeft * 128 / kFrames;
    eye = gChannels[kChannelMain].mCamera.mRow[3];
    point = self->mPrim->mPoints[buffer];
    sprite = self->mPrim->mVertices[buffer];
    speed = self->mSpeeds;
    place = self->mPlaces;
    flies = self->mFlies;
    for (i = 0; i < kDrops; i++) {
        speed->y += kGravity;
        PSVEC4Add(place, speed, place);
        *point = *place;
        if (*flies) {
            TransformPoints(place, &seen, 1);
            if (seen.z > seen.w && fn_7F1C68BC(place, &eye) < 1500.0f) {
                seen.w = seen.w > 0.0f ? seen.w : -seen.w;
                seen.x /= seen.w;
                seen.y /= seen.w;
                seen.z /= seen.w;
                if (seen.y > -1.1f && seen.y < 1.1f && seen.x > -1.1f && seen.x < 1.1f) {
                    *flies = 0;
                    fn_7F1E2AD8(&seen, self->mMap);
                }
            }
        }
        sprite->a = alpha;
        sprite++;
        flies++;
        point++;
        place++;
        speed++;
    }
    if (--self->mLeft < 0) {
        ActorEnd(self);
    }
}

static void BloodDropsEnd(BloodDrops* self) {
    self->mPrim = fn_7F1C6BB4(self->mPrim);
}

static void BloodDropsMakePrim(BloodDrops* self, Prim* prim, Texture* texture) {
    PrimSprite* sprite;
    PrimSprite* sprite2;
    s32 i;

    PrimSetTexture(prim, texture);
    prim->mAlpha = 0x44;
    sprite = prim->mVertices[0];
    sprite2 = prim->mVertices[1];
    for (i = 0; i < kDrops; i++) {
        sprite->u0 = sprite2->u0 = 0;
        sprite->v0 = sprite2->v0 = 0;
        sprite->u1 = sprite2->u1 = 0x1000;
        sprite->v1 = sprite2->v1 = 0x1000;
        sprite->mHeight = sprite->mWidth = sprite2->mHeight = sprite2->mWidth = ((u32)Random() >> 8) % 50 + 20;
        sprite->r = sprite2->r = 0x10;
        sprite->g = sprite2->g = 0;
        sprite->b = sprite2->b = 0;
        sprite->a = sprite2->a = 0x80;
        sprite++;
        sprite2++;
    }
}

static s32 BloodDropsInit(BloodDrops* self, const Vec4* at, const Angles* angles, s32 map) {
    Angles turn;
    Texture* texture;
    Prim* prim;
    s32 i;
    Vec4* speed;
    Vec4* place;
    Vec4* point;
    Vec4* point2;
    s32* flies;

    self->mMap = map;
    texture = TextureFind(0xA76C93);
    prim = self->mPrim = PrimNew(0xE0004, 1, kDrops, 0);
    if (prim == NULL) {
        return -1;
    }
    BloodDropsMakePrim(self, prim, texture);
    point = self->mPrim->mPoints[0];
    point2 = self->mPrim->mPoints[1];
    speed = self->mSpeeds;
    place = self->mPlaces;
    flies = self->mFlies;
    for (i = 0; i < kDrops; i++) {
        *place = *at;
        *point = *at;
        *point2 = *at;
        speed->x = 0.0f;
        speed->y = 0.0f;
        speed->z = -(200.0f - 160.0f * Random01());
        turn.x = angles->x + (Random() & 0x7F) - 0x40;
        turn.y = angles->y + (Random() & 0x7F) - 0x40;
        turn.z = Random() & 0xFFF;
        TransformMake((Vec4*)at, &turn);
        TransformDirections(speed, speed, 1);
        *flies = 1;
        flies++;
        place++;
        point++;
        point2++;
        speed++;
    }
    self->mLeft = kFrames;
    self->x4bc_ = 0;
    return 0;
}

void* fn_7F1E579C(const Vec4* at, const Angles* angles, s32 map) {
    BloodDrops* self;

    if (gState->mFlags & 8) {
        return NULL;
    }
    self = ActorNew(6, kActorNoLowMemory, sizeof(BloodDrops), 0);
    if (self != NULL) {
        ActorSetFuncs(self, (ActorFunc)BloodDropsUpdate, (ActorFunc)BloodDropsEnd);
        self->mActor.mFlags |= 0x80;
        self->mActor.mSibling = NULL;
        self->mActor.mOwner = NULL;
        self->mActor.mChild = NULL;
        self->mActor.mMessage = ActorDefaultMessage;
        if (BloodDropsInit(self, at, angles, map) < 0) {
            ActorEnd(self);
            return NULL;
        }
    }
    return self;
}
