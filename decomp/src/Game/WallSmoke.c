#include "Engine/Actor.h"
#include "Engine/Matrix.h"
#include "Engine/Prim.h"
#include "Engine/Transform.h"
#include "Game/WallSmoke.h"
#include "Game/Wind.h"
#include "Runtime/String.h"
#include "Sdk/MTX.h"

/* Smoke that is thrown out one way and sinks: the puffs start a few at a time, some later than others. */

enum { kStrips = 2, kStripPuffs = 16, kPuffs = kStrips * kStripPuffs };

typedef struct WallSmoke {
    Actor mActor;                   /* 0x00 */
    Prim* mPrim;                    /* 0x30 */
    Vec4 mPlace;                    /* 0x34 */
    Vec4 mWays[kPuffs];             /* 0x44  w: not 0: it is on its way */
    f32 mLife;                      /* 0x244 */
    u8 x248_[4];
} WallSmoke;
CHECK_SIZEOF(WallSmoke, 0x24C);

#define TURN (2.0f * 3.1415937f)

static void WallSmokeUpdate(WallSmoke* self) {
    Vec4 step;
    PrimSprite* sprite;
    s32 strip, i, begins, alpha, buffer;
    Vec4* to;
    Vec4* way;
    Vec4* from;

    alpha = (s32)self->mLife * 32 / 32;
    if (alpha < 0) {
        alpha = 0;
    }
    self->mPrim->mFlags &= ~(kPrimHidden | kPrimHidden << 1);
    PrimUseTexture(self->mPrim, gTextureSet);
    self->mPrim->mBuffer ^= 1;
    buffer = self->mPrim->mBuffer;
    to = self->mPrim->mPoints[buffer];
    from = self->mPrim->mPoints[1 - buffer];
    sprite = self->mPrim->mVertices[buffer];
    way = self->mWays;
    for (strip = 0; strip < kStrips; strip++) {
        begins = (Random() & 1) + 1;
        for (i = 0; i < kStripPuffs; i++) {
            if (0.0f == way->w && begins >= 0) {
                begins--;
                way->w = 1.0f;
                *to = self->mPlace;
                PSVEC4Scale(way, &step, 4.0f);
                to->x += step.x;
                to->y += step.y;
                to->z += step.z;
            } else {
                way->y += 0.66f * kGravity * lbl_80575D68;
                way->x *= 0.97f;
                way->y *= 0.97f;
                way->z *= 0.97f;
                PSVEC4Scale(way, &step, lbl_80575D68);
                to->x = from->x + step.x;
                to->y = from->y + step.y;
                to->z = from->z + step.z;
            }
            sprite->a = alpha;
            to++;
            from++;
            sprite++;
            way++;
        }
    }
    self->mLife -= lbl_80575D68;
    if (self->mLife < 0.0f) {
        ActorEnd(self);
    }
}

static void WallSmokeEnd(WallSmoke* self) {
    self->mPrim = fn_7F1C6BB4(self->mPrim);
}

static s32 WallSmokeMakePrim(WallSmoke* self, Prim* prim, Texture* texture, Vec4* place, Angles* rotation) {
    Vec4 up, step;
    Angles turn;
    Vec4* point;
    Vec4* way;
    PrimSprite* sprite;
    s32 strip, i;
    f32 angle;

    prim->mPriority = 1000;
    PrimSetTexture(prim, texture);
    prim->mAlpha = 0x44;
    point = prim->mPoints[0];
    way = self->mWays;
    sprite = prim->mVertices[0];
    up.x = 0.0f;
    up.z = 0.0f;
    turn.z = 0;
    for (strip = 0; strip < kStrips; strip++) {
        for (i = 0; i < kStripPuffs; i++) {
            *point = *place;
            up.y = 100.0f * Random01() + 10.0f;
            turn.x = Random() & 0x1FF;
            turn.y = Random() & 0xFFF;
            TransformMake(&lbl_7F493220, &turn);
            TransformDirections(&up, way, 1);
            PSVEC4Scale(way, &step, 4.0f);
            point->x += step.x;
            point->y += step.y;
            point->z += step.z;
            up.y = 1000.0f;
            angle = TURN * Random01();
            sprite->mWidth = up.y * SinFolded(1.5707964f + angle);
            sprite->mHeight = up.y * SinFolded(angle);
            sprite->u0 = 0;
            sprite->v0 = 0;
            sprite->u1 = 0x1000;
            sprite->v1 = 0x1000;
            sprite->r = 0x50;
            sprite->g = 0x50;
            sprite->b = 0x50;
            sprite->a = 0;
            sprite++;
            point++;
            way++;
        }
    }
    TransformMake(&lbl_7F493220, rotation);
    TransformDirections(self->mWays, self->mWays, kPuffs);
    memcpy(prim->mPoints[1], prim->mPoints[0], kPuffs * sizeof(Vec4));
    memcpy(prim->mVertices[1], prim->mVertices[0], kPuffs * sizeof(PrimSprite));
    return 1;
}

static s32 WallSmokeInit(WallSmoke* self, Vec4* place, Angles* rotation) {
    Prim* prim;
    Texture* texture;
    Angles turn;

    self->mPlace = *place;
    texture = TextureFind(0x9695E3);
    prim = self->mPrim = PrimNew(kPrimBlended | kPrimTextured | kPrimSpritesTurned, kStrips, kStripPuffs, 0);
    if (prim == NULL) {
        return -1;
    }
    turn.x = rotation->x + (Random() & 0x1FF) - 0x100;
    turn.y = rotation->y + (Random() & 0x1FF) - 0x100;
    turn.z = rotation->z;
    WallSmokeMakePrim(self, prim, texture, place, &turn);
    prim->mFlags |= 0xE000;
    self->mLife = 32.0f;
    return 0;
}

void* NewWallSmoke(Vec4* place, Angles* rotation) {
    WallSmoke* self = ActorNew(6, kActorNoLowMemory, sizeof(WallSmoke), 0);

    if (self != NULL) {
        ActorSetFuncs(self, (ActorFunc)WallSmokeUpdate, (ActorFunc)WallSmokeEnd);
        self->mActor.mFlags |= 0x80;
        self->mActor.mSibling = NULL;
        self->mActor.mOwner = NULL;
        self->mActor.mChild = NULL;
        self->mActor.mMessage = ActorDefaultMessage;
        if (WallSmokeInit(self, place, rotation) < 0) {
            ActorEnd(self);
            return NULL;
        }
    }
    return self;
}
