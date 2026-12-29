#include "Engine/Actor.h"
#include "Engine/Prim.h"
#include "Engine/System.h"
#include "Engine/Transform.h"
#include "Game/BlastSmoke.h"
#include "Game/Mist.h"
#include "Runtime/String.h"
#include "Sdk/MTX.h"

/* 32 puffs of smoke that shoot out of a place, a few more each frame, and fade in half a second. Mist that is there is blown away. */

#define PI 3.1415937f                       /* the game's */

enum { kGroups = 2, kPuffs = 16, kLife = 32 };

typedef struct BlastSmoke {
    Actor mActor;                           /* 0x000 */
    Prim* mPrim;                            /* 0x030 */
    Vec4 mPlace;                            /* 0x034 */
    Vec4 mWays[kGroups * kPuffs];           /* 0x044  w: 0 until the puff has left */
    f32 mLife;                              /* 0x244 */
} BlastSmoke;
CHECK_SIZEOF(BlastSmoke, 0x248);

static void BlastSmokeUpdate(BlastSmoke* self) {
    PrimSprite* sprite;
    s32 i, k;
    s32 starts;
    s32 alpha;
    Vec4* point;
    Vec4* way;
    Vec4* before;
    s32 buffer;
    Vec4 step;

    alpha = ((s32)self->mLife << 6) / kLife;
    if (alpha < 0) {
        alpha = 0;
    }
    self->mPrim->mFlags &= ~0x3000;
    PrimUseTexture(self->mPrim, gTextureSet);
    way = self->mWays;
    self->mPrim->mBuffer ^= 1;
    buffer = self->mPrim->mBuffer;
    point = self->mPrim->mPoints[buffer];
    before = self->mPrim->mPoints[1 - buffer];
    sprite = self->mPrim->mVertices[buffer];
    for (i = 0; i < kGroups; i++) {
        starts = (Random() & 1) + 1;
        for (k = 0; k < kPuffs; k++) {
            if (way->w == 0.0f && starts >= 0) {
                starts--;
                way->w = 1.0f;
                *point = self->mPlace;
                PSVEC4Scale(way, &step, 4.0f);
                point->x += step.x;
                point->y += step.y;
                point->z += step.z;
            } else {
                way->y += kGravity * 0.66f * lbl_7F47E5D0;
                way->x -= lbl_7F47E5D0 * (way->x - 0.97f * way->x);
                way->y -= lbl_7F47E5D0 * (way->y - 0.97f * way->y);
                way->z -= lbl_7F47E5D0 * (way->z - 0.97f * way->z);
                PSVEC4Scale(way, &step, lbl_7F47E5D0);
                point->x = before->x + step.x;
                point->y = before->y + step.y;
                point->z = before->z + step.z;
            }
            sprite->a = alpha;
            point++;
            before++;
            sprite++;
            way++;
        }
    }
    self->mLife -= lbl_7F47E5D0;
    if (self->mLife < 0.0f) {
        ActorEnd(self);
    }
}

static void BlastSmokeEnd(BlastSmoke* self) {
    self->mPrim = fn_7F1C6BB4(self->mPrim);
}

static s32 BlastSmokeMakePrim(BlastSmoke* self, Prim* prim, Texture* texture, Vec4* place, Angles* turn) {
    Vec4* point;
    Vec4* way;
    PrimSprite* sprite;
    s32 i, k;
    f32 angle;
    Vec4 speed;
    Vec4 step;
    Angles angles;

    prim->mPriority = 1000;
    PrimSetTexture(prim, texture);
    prim->mAlpha = 0x48;
    point = prim->mPoints[0];
    sprite = prim->mVertices[0];
    way = self->mWays;
    speed.x = 0.0f;
    speed.z = 0.0f;
    angles.z = 0;
    for (i = 0; i < kGroups; i++) {
        for (k = 0; k < kPuffs; k++) {
            *point = *place;
            speed.y = 200.0f * Random01() + 10.0f;
            angles.x = Random() & 0x1FF;
            angles.y = Random() & 0xFFF;
            TransformMake(&lbl_7F493220, &angles);
            TransformDirections(&speed, way, 1);
            PSVEC4Scale(way, &step, 4.0f);
            point->x += step.x;
            point->y += step.y;
            point->z += step.z;
            speed.y = 1200.0f;
            angle = 2.0f * PI * Random01();
            sprite->mWidth = speed.y * cosf(angle);
            sprite->mHeight = speed.y * sinf(angle);
            sprite->u0 = 0;
            sprite->v0 = 0;
            sprite->u1 = 0x1000;
            sprite->v1 = 0x1000;
            sprite->r = 0xFF;
            sprite->g = 0xFF;
            sprite->b = 0xFF;
            sprite->a = 0;
            point++;
            way++;
            sprite++;
        }
    }
    TransformMake(&lbl_7F493220, turn);
    TransformDirections(self->mWays, self->mWays, kGroups * kPuffs);
    memcpy(prim->mPoints[1], prim->mPoints[0], kGroups * kPuffs * sizeof(Vec4));
    memcpy(prim->mVertices[1], prim->mVertices[0], kGroups * kPuffs * sizeof(PrimSprite));
    return 1;
}

static s32 BlastSmokeInit(BlastSmoke* self, Vec4* place, Angles* turn) {
    Texture* texture;
    Prim* prim;
    Angles angles;

    self->mPlace = *place;
    texture = TextureFind(0x607FDA);
    prim = self->mPrim = PrimNew(0xA0005, kGroups, kPuffs, 0);
    if (prim == NULL) {
        return -1;
    }
    MistBlow(place, 2500.0f);
    angles.x = turn->x + (Random() & 0x1FF) - 0x100;
    angles.y = turn->y + (Random() & 0x1FF) - 0x100;
    angles.z = turn->z;
    BlastSmokeMakePrim(self, prim, texture, place, &angles);
    prim->mFlags |= 0xE000;
    self->mLife = kLife;
    return 0;
}

void* NewBlastSmoke(Vec4* place, Angles* turn) {
    BlastSmoke* self = ActorNew(6, kActorNoLowMemory, sizeof(BlastSmoke), 0);

    if (self != NULL) {
        ActorSetFuncs(self, (ActorFunc)BlastSmokeUpdate, (ActorFunc)BlastSmokeEnd);
        self->mActor.mFlags |= 0x80;
        self->mActor.mSibling = NULL;
        self->mActor.mOwner = NULL;
        self->mActor.mChild = NULL;
        self->mActor.mMessage = ActorDefaultMessage;
        if (BlastSmokeInit(self, place, turn) < 0) {
            ActorEnd(self);
            return NULL;
        }
    }
    return self;
}
