#include "Game/LaunchSmoke.h"
#include "Engine/Actor.h"
#include "Engine/Matrix.h"
#include "Engine/NameHash.h"
#include "Engine/Prim.h"
#include "Engine/System.h"
#include "Engine/Transform.h"
#include "Game/Map.h"
#include "Runtime/String.h"

/* A cloud of 32 puffs of smoke that is drawn out along a direction for ten frames, then stays there and fades. Game/BackBlast.c is nearly the same. */

enum { kPuffs = 32 };

/* The full turn is a little off, as in Game/SmokeRing.c. */
#define kFullTurn (2.0f * 3.1415937f)

typedef struct LaunchSmoke {
    Actor mActor;                   /* 0x000 */
    Prim* mPrim;                    /* 0x030 */
    s32 x34_;                       /* 0x034  0 */
    s32 x38_;                       /* 0x038  a twentieth of mSize, not used here */
    f32 mSize;                      /* 0x03C  of the puffs */
    f32 x40_;                       /* 0x040  half of it */
    f32 mAngles[kPuffs];            /* 0x044 */
    Vec4 mWays[kPuffs];             /* 0x0C4  mm a frame */
    Vec4 mPlace;                    /* 0x2C4 */
    Vec4 mWay;                      /* 0x2D4  length 1 */
    u8 x2e4_[0x14];
    s32 mTime;                      /* 0x2F8  frames; negative: it may end */
    s32 mGround;                    /* 0x2FC */
} LaunchSmoke;
CHECK_SIZEOF(LaunchSmoke, 0x300);

static void LaunchSmokeUpdate(LaunchSmoke* self) {
    PrimSprite* sprite;
    PrimSprite* spriteBefore;
    s32 gone;
    f32* angle;
    Vec4* way;
    Vec4* point;
    Vec4* before;
    s32 i;
    s32 buffer;
    Vec4 aside;

    self->mPrim->mFlags &= ~0x3000;
    PrimUseTexture(self->mPrim, gTextureSet);
    angle = self->mAngles;
    way = self->mWays;
    gone = 0;
    self->mPrim->mBuffer ^= 1;
    buffer = self->mPrim->mBuffer;
    point = self->mPrim->mPoints[buffer];
    before = self->mPrim->mPoints[1 - buffer];
    sprite = self->mPrim->mVertices[buffer];
    spriteBefore = self->mPrim->mVertices[1 - buffer];
    if (self->mTime > 30) {
        for (i = 0; i < kPuffs; i++) {
            PSVEC4Scale(way, way, 0.97f);
            PSVEC4Scale(&self->mWay, &aside, PSVECDotProduct(&self->mWay, way));
            PSVEC4Subtract(way, &aside, &aside);
            PSVEC4Scale(&aside, &aside, 0.04f);
            PSVEC4Add(way, &aside, way);
            PSVEC4Add(before, way, point);
            *angle += 0.0001f * kFullTurn;
            sprite->mWidth = self->mSize * cosf(kFullTurn * *angle);
            sprite->mHeight = self->mSize * sinf(kFullTurn * *angle);
            way++;
            angle++;
            point++;
            before++;
            sprite++;
        }
    } else {
        for (i = 0; i < kPuffs; i++) {
            PSVEC4Add(before, way, point);
            if (spriteBefore->a < 1) {
                gone++;
                sprite->a = 0;
                sprite->mWidth = 0;
                sprite->mHeight = 0;
                sprite->b = 0;
                sprite->g = 0;
                sprite->r = 0;
            } else {
                sprite->a = spriteBefore->a;
                if ((gFrames + i) % 8 == 0) {
                    sprite->a--;
                }
                *angle += 0.0001f * kFullTurn;
                sprite->mWidth = self->mSize * cosf(kFullTurn * *angle);
                sprite->mHeight = self->mSize * sinf(kFullTurn * *angle);
            }
            way++;
            angle++;
            point++;
            before++;
            sprite++;
            spriteBefore++;
        }
    }
    if (gone >= kPuffs && self->mTime < 0) {
        ActorEnd(self);
    }
    self->mTime--;
}

static void LaunchSmokeEnd(LaunchSmoke* self) {
    self->mPrim = fn_7F1C6BB4(self->mPrim);
}

static s32 LaunchSmokeMakePrim(LaunchSmoke* self, Prim* prim, Texture* texture, Vec4* at) {
    f32* angle;
    Vec4* way;
    Vec4* point;
    PrimSprite* sprite;
    s32 i;
    Vec4 place;
    Angles turn;

    prim->mPriority = 56000;
    PrimSetTexture(prim, texture);
    prim->mAlpha = 0x44;
    turn.z = 0;
    place.x = 0.0f;
    place.y = 0.0f;
    angle = self->mAngles;
    way = self->mWays;
    point = prim->mPoints[0];
    sprite = prim->mVertices[0];
    for (i = 0; i < kPuffs; i++) {
        turn.x = Random() & 0xFFF;
        turn.y = Random() & 0x7FF;
        place.z = 500.0f * Random01();
        TransformMake(&self->mPlace, &turn);
        TransformPoints(&place, point, 1);
        PSVEC4Subtract(point, at, way);
        VecNormalize(way, way);
        PSVEC4Scale(way, way, 300.0f * Random01());
        sprite->u0 = 0;
        sprite->v0 = 0;
        sprite->u1 = 0x1000;
        sprite->v1 = 0x1000;
        *angle = Random01();
        sprite->mWidth = self->mSize * cosf(kFullTurn * *angle);
        sprite->mHeight = self->mSize * sinf(kFullTurn * *angle);
        sprite->r = sprite->g = sprite->b = (Random() & 0xF) + 0x30;
        sprite->a = 0.5f * (16.0f * (1.0f + Random01()));
        point++;
        angle++;
        way++;
        sprite++;
    }
    memcpy(prim->mPoints[1], prim->mPoints[0], kPuffs * sizeof(Vec4));
    memcpy(prim->mVertices[1], prim->mVertices[0], kPuffs * sizeof(PrimSprite));
    return 1;
}

static s32 LaunchSmokeInit(LaunchSmoke* self, Vec4* at, Vec4* way) {
    Prim* prim;
    Texture* texture;
    Vec4 ahead;

    self->mGround = MapsGrounds(gTextureSet);
    self->x34_ = 0;
    self->mTime = 40;
    VecNormalize(way, &self->mWay);
    PSVEC4Scale(&self->mWay, &ahead, 1200.0f);
    PSVEC4Add(at, &ahead, &self->mPlace);
    self->mSize = 1000.0f * Random01() + 3000.0f;
    self->x38_ = 0.05f * self->mSize;
    self->x40_ = 0.5f * self->mSize;
    texture = TextureFind(NameHash("bombgas6_alp"));
    prim = self->mPrim = PrimNew(0xA0005, 2, kPuffs / 2, 0);
    if (prim == NULL) {
        return -1;
    }
    LaunchSmokeMakePrim(self, prim, texture, at);
    prim->mFlags |= 0xE000;
    return 0;
}

void* NewLaunchSmoke(Vec4* at, Vec4* way) {
    LaunchSmoke* self = ActorNew(6, kActorNoLowMemory, sizeof(LaunchSmoke), 0);

    if (self != NULL) {
        ActorSetFuncs(self, (ActorFunc)LaunchSmokeUpdate, (ActorFunc)LaunchSmokeEnd);
        self->mActor.mFlags |= 0x80;
        self->mActor.mSibling = NULL;
        self->mActor.mOwner = NULL;
        self->mActor.mChild = NULL;
        self->mActor.mMessage = ActorDefaultMessage;
        if (LaunchSmokeInit(self, at, way) < 0) {
            ActorEnd(self);
            return NULL;
        }
    }
    return self;
}
