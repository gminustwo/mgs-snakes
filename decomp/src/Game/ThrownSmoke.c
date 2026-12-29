#include "Engine/Actor.h"
#include "Engine/Prim.h"
#include "Engine/System.h"
#include "Engine/Transform.h"
#include "Game/EffectTools.h"
#include "Game/SmokePlume.h"
#include "Game/ThrownSmoke.h"
#include "Runtime/String.h"
#include "Sdk/MTX.h"

/* Smoke that something throws up as it goes: a point flies off and falls, and leaves a puff every frame until there are four. The puffs
   are drawn twice, with two pictures; the brighter one goes first. */

#define PI 3.1415937f                       /* the game's */

enum { kPuffs = 4, kLife = 150 };

typedef struct ThrownSmoke {
    Actor mActor;                           /* 0x00 */
    Prim* mSmoke;                           /* 0x30 */
    Prim* mBright;                          /* 0x34 */
    Vec4 mPlace;                            /* 0x38 */
    f32 mTurns[kPuffs];                     /* 0x48  0 to 1: how a puff's picture is turned, and how fast the wind takes it */
    s32 mIsThere[kPuffs];                   /* 0x58 */
    Vec4 mVelocity;                         /* 0x68  of the point */
    f32 mSize;                              /* 0x78  of the next puff */
    Vec4 mPoint;                            /* 0x7C */
    Angles mWindTurn;                       /* 0x8C */
    Vec4 mWind;                             /* 0x94 */
    f32 mLife;                              /* 0xA4 */
} ThrownSmoke;
CHECK_SIZEOF(ThrownSmoke, 0xA8);

static void ThrownSmokeUpdate(ThrownSmoke* self) {
    Vec4* point;
    Vec4* before;
    Vec4* point2;
    PrimSprite* sprite;
    PrimSprite* spriteBefore;
    PrimSprite* sprite2;
    s32 i, starts, alpha, alpha2, buffer;
    s32* isThere;
    f32* turn;
    Vec4* velocity;
    f32 angle;
    Vec4 wind;
    f32 size;
    Vec4* at;

    self->mSmoke->mFlags &= ~0x3000;
    PrimUseTexture(self->mSmoke, gTextureSet);
    self->mBright->mFlags &= ~0x3000;
    PrimUseTexture(self->mBright, gTextureSet);
    alpha = 32.0f * self->mLife / 150.0f;
    alpha2 = 2.0f * (32.0f * self->mLife) / 150.0f - 32.0f;
    if (alpha < 0) {
        alpha = 0;
    }
    if (alpha2 < 0) {
        alpha2 = 0;
    }
    self->mSmoke->mBuffer ^= 1;
    self->mBright->mBuffer ^= 1;
    buffer = self->mSmoke->mBuffer;
    self->mWind.x = 0.0f;
    self->mWind.z = 0.0f;
    size = 200.0f * -(f32)lbl_80575900 / (f32)lbl_7F47ED40;
    fn_7F1C6D38(&self->mWind.y, &size, 0.97f);
    fn_7F1C6D5C(&self->mWindTurn, &lbl_7F47ED38, 0.999f);
    TransformMake(&lbl_7F493220, &self->mWindTurn);
    TransformDirections(&self->mWind, &wind, 1);
    wind.y = 0.0f;
    point = self->mSmoke->mPoints[buffer];
    before = self->mSmoke->mPoints[1 - buffer];
    sprite = self->mSmoke->mVertices[buffer];
    spriteBefore = self->mSmoke->mVertices[1 - buffer];
    point2 = self->mBright->mPoints[buffer];
    sprite2 = self->mBright->mVertices[buffer];
    velocity = &self->mVelocity;
    at = &self->mPoint;
    isThere = self->mIsThere;
    turn = self->mTurns;
    starts = (Random() & 1) + 1;
    for (i = 0; i < kPuffs; i++) {
        sprite->a = alpha - i < 0 ? 0 : alpha - i;
        sprite2->a = alpha2 - i < 0 ? 0 : alpha2 - i;
        if (*isThere == 0 && starts >= 0) {
            *isThere = 1;
            starts--;
            PSVEC4Add(at, velocity, at);
            *point = *at;
            velocity->y += kGravity;
            size = self->mSize * (1.0f + Random01());
            angle = 2.0f * PI * *turn;
            sprite->mWidth = size * cosf(angle);
            sprite->mHeight = size * sinf(angle);
            self->mSize *= 0.95f;
        } else if (*isThere == 1) {
            point->x = lbl_7F47E5D0 * (*turn * wind.x) + before->x;
            point->y = before->y;
            point->z = lbl_7F47E5D0 * (*turn * wind.z) + before->z;
            sprite->mWidth = lbl_7F47E5D0 * (1.002f * spriteBefore->mWidth - spriteBefore->mWidth) + spriteBefore->mWidth;
            sprite->mHeight = lbl_7F47E5D0 * (1.002f * spriteBefore->mHeight - spriteBefore->mHeight) + spriteBefore->mHeight;
        }
        if (sprite2->a == 0) {
            sprite2->mWidth = 0;
            sprite2->mHeight = 0;
        } else {
            *point2 = *point;
            sprite2->mWidth = sprite->mWidth;
            sprite2->mHeight = sprite->mHeight;
        }
        turn++;
        point++;
        before++;
        sprite++;
        spriteBefore++;
        point2++;
        sprite2++;
        isThere++;
    }
    self->mLife -= lbl_7F47E5D0;
    if (self->mLife < -1.0f) {
        ActorEnd(self);
    }
}

static void ThrownSmokeEnd(ThrownSmoke* self) {
    self->mSmoke = fn_7F1C6BB4(self->mSmoke);
    self->mBright = fn_7F1C6BB4(self->mBright);
}

static s32 ThrownSmokeMakePrim(ThrownSmoke* self, Prim* prim, Texture* texture, Vec4* place, s32 isBright) {
    Vec4* point = prim->mPoints[0];
    PrimSprite* sprite = prim->mVertices[0];
    s32 i;

    PrimSetTexture(prim, texture);
    if (!isBright) {
        prim->mAlpha = 0x44;
        prim->mPriority = 1000;
        for (i = 0; i < kPuffs; i++) {
            *point = *place;
            point++;
            sprite->u0 = 0;
            sprite->v0 = 0;
            sprite->u1 = 0x1000;
            sprite->v1 = 0x1000;
            sprite->mWidth = 0;
            sprite->mHeight = 0;
            sprite->r = sprite->g = sprite->b = 0x40;
            sprite->a = 0;
            sprite++;
        }
    } else {
        prim->mAlpha = 0x48;
        prim->mPriority = 1500;
        for (i = 0; i < kPuffs; i++) {
            *point = *place;
            point++;
            sprite->u0 = 0;
            sprite->v0 = 0;
            sprite->u1 = 0x1000;
            sprite->v1 = 0x1000;
            sprite->mWidth = 0;
            sprite->mHeight = 0;
            sprite->r = sprite->g = sprite->b = 0x10;
            sprite->a = 0;
            sprite++;
        }
    }
    memcpy(prim->mPoints[1], prim->mPoints[0], kPuffs * sizeof(Vec4));
    memcpy(prim->mVertices[1], prim->mVertices[0], kPuffs * sizeof(PrimSprite));
    return 1;
}

static s32 ThrownSmokeInit(ThrownSmoke* self, Vec4* place, Angles* turn, s32 size) {
    Vec4* velocity;
    Texture* brightTexture;
    Prim* smoke;
    Prim* bright;
    Texture* smokeTexture;
    Vec4 way;
    s32 i;
    Angles angles;
    s32* isThere;
    s32 k;
    f32* turns;

    self->mSmoke = NULL;
    self->mBright = NULL;
    self->mPlace = *place;
    smokeTexture = TextureFind(0x9695E3);
    smoke = self->mSmoke = PrimNew(0xA0005, 1, kPuffs, 0);
    if (smoke == NULL) {
        return -1;
    }
    ThrownSmokeMakePrim(self, smoke, smokeTexture, place, 0);
    smoke->mFlags |= 0xE000;
    brightTexture = TextureFind(0xAA773D);
    bright = self->mBright = PrimNew(0xA0005, 1, kPuffs, 0);
    if (bright == NULL) {
        return -1;
    }
    ThrownSmokeMakePrim(self, bright, brightTexture, place, 1);
    bright->mFlags |= 0xE000;
    turns = self->mTurns;
    isThere = self->mIsThere;
    for (k = 0; k < 1; k++) {
        velocity = &self->mVelocity;
        way.x = 0.0f;
        way.z = 0.0f;
        for (i = 0; i < kPuffs; i++) {
            *turns++ = Random01();
            *isThere++ = 0;
        }
        self->mPoint = *place;
        self->mSize = way.y = 150.0f * Random01() + 50.0f;
        self->mSize *= size;
        angles.x = (u32)Random() % 768;
        angles.y = Random() & 0xFFF;
        angles.z = 0;
        TransformMake(&lbl_7F493220, &angles);
        TransformDirections(&way, velocity, 1);
    }
    TransformMake(&self->mPlace, turn);
    TransformDirections(&self->mVelocity, &self->mVelocity, 1);
    way.y = 1000.0f;
    TransformPoints(&self->mVelocity, &self->mPlace, 1);
    self->mLife = kLife;
    self->mWindTurn.x = turn->x;
    self->mWindTurn.y = turn->y;
    self->mWindTurn.z = turn->z;
    self->mWind.x = 0.0f;
    self->mWind.y = 0.0f;
    self->mWind.z = 0.0f;
    return 0;
}

void* NewThrownSmoke(Vec4* place, Angles* turn) {
    ThrownSmoke* self = ActorNew(6, kActorNoLowMemory, sizeof(ThrownSmoke), 0);

    if (self != NULL) {
        ActorSetFuncs(self, (ActorFunc)ThrownSmokeUpdate, (ActorFunc)ThrownSmokeEnd);
        self->mActor.mFlags |= 0x80;
        self->mActor.mSibling = NULL;
        self->mActor.mOwner = NULL;
        self->mActor.mChild = NULL;
        self->mActor.mMessage = ActorDefaultMessage;
        if (ThrownSmokeInit(self, place, turn, 10) < 0) {
            ActorEnd(self);
            return NULL;
        }
    }
    return self;
}

void* NewThrownSmokeSized(Vec4* place, Angles* turn, s32 size) {
    ThrownSmoke* self = ActorNew(6, kActorNoLowMemory, sizeof(ThrownSmoke), 0);

    if (self != NULL) {
        ActorSetFuncs(self, (ActorFunc)ThrownSmokeUpdate, (ActorFunc)ThrownSmokeEnd);
        self->mActor.mFlags |= 0x80;
        self->mActor.mSibling = NULL;
        self->mActor.mOwner = NULL;
        self->mActor.mChild = NULL;
        self->mActor.mMessage = ActorDefaultMessage;
        if (ThrownSmokeInit(self, place, turn, size) < 0) {
            ActorEnd(self);
            return NULL;
        }
    }
    return self;
}
