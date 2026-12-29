#include "Game/BackBlast.h"
#include "Engine/Actor.h"
#include "Engine/Matrix.h"
#include "Engine/NameHash.h"
#include "Engine/Prim.h"
#include "Engine/Scratchpad.h"
#include "Engine/System.h"
#include "Engine/Transform.h"
#include "Game/Map.h"
#include "Runtime/String.h"

/* The smoke behind a missile that starts: 32 puffs, pushed away from a place that runs off backward and turns toward the start. Game/LaunchSmoke.c
   is nearly the same. */

enum { kPuffs = 32 };

#define kFullTurn (2.0f * 3.1415937f)   /* a little off, as in Game/SmokeRing.c */

typedef struct BackBlast {
    Actor mActor;                   /* 0x000 */
    Prim* mPrim;                    /* 0x030 */
    s32 x34_;                       /* 0x034  0 */
    s32 x38_;                       /* 0x038  a twentieth of mSize, not used here */
    f32 mSize;                      /* 0x03C  of the puffs */
    f32 x40_;                       /* 0x040  half of it */
    f32 mAngles[kPuffs];            /* 0x044  radians */
    Vec4 mWays[kPuffs];             /* 0x0C4  mm a frame */
    Vec4 mPlace;                    /* 0x2C4  what pushes them */
    Vec4 mWay;                      /* 0x2D4  its way, mm a frame */
    Vec4 mSpread;                   /* 0x2E4  the puffs start along it */
    Vec4* mAt;                      /* 0x2F4  where it was made: not copied */
    u8 x2f8_[4];
    s32 mTime;                      /* 0x2FC  frames; negative: it may end */
    s32 mGround;                    /* 0x300 */
} BackBlast;
CHECK_SIZEOF(BackBlast, 0x304);

static void BackBlastUpdate(BackBlast* self) {
    Vec4* push;
    PrimSprite* sprite;
    PrimSprite* spriteBefore;
    s32 gone;
    f32* angle;
    Vec4* place;
    Vec4* way;
    Vec4* point;
    Vec4* before;
    s32 i;
    s32 buffer;

    self->mPrim->mFlags &= ~0x3000;
    PrimUseTexture(self->mPrim, gTextureSet);
    self->mPrim->mBuffer ^= 1;
    buffer = self->mPrim->mBuffer;
    angle = self->mAngles;
    place = (Vec4*)&gScratchpad[0x3F80];
    way = self->mWays;
    push = (Vec4*)&gScratchpad[0x3F90];
    gone = 0;
    PSVEC4Subtract(&self->mPlace, self->mAt, place);
    VecNormalize(place, place);
    PSVEC4Scale(place, place, 7.0f);
    PSVEC4Add(&self->mWay, place, &self->mWay);
    PSVEC4Add(&self->mPlace, &self->mWay, &self->mPlace);
    *place = self->mPlace;
    point = self->mPrim->mPoints[buffer];
    before = self->mPrim->mPoints[1 - buffer];
    sprite = self->mPrim->mVertices[buffer];
    spriteBefore = self->mPrim->mVertices[1 - buffer];
    if (self->mTime > 20) {
        for (i = 0; i < kPuffs; i++) {
            PSVEC4Subtract(place, point, push);
            PSVEC4Scale(push, push, 1200.0f / PSVECDotProduct(push, push));
            PSVEC4Add(way, push, way);
            PSVEC4Scale(way, way, 0.92f);
            PSVEC4Add(before, way, point);
            *angle += 0.0001f * kFullTurn;
            sprite->mWidth = self->mSize * cosf(*angle);
            sprite->mHeight = self->mSize * sinf(*angle);
            way++;
            angle++;
            point++;
            before++;
            sprite++;
        }
    } else {
        for (i = 0; i < kPuffs; i++) {
            PSVEC4Add(before, way, point);
            if (spriteBefore->a < 4) {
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
                    sprite->a -= 4;
                }
                *angle += 0.0001f * kFullTurn;
                sprite->mWidth = self->mSize * cosf(*angle);
                sprite->mHeight = self->mSize * sinf(*angle);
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

static void BackBlastEnd(BackBlast* self) {
    self->mPrim = fn_7F1C6BB4(self->mPrim);
}

static s32 BackBlastMakePrim(BackBlast* self, Prim* prim, Texture* texture, Vec4* at) {
    f32* angle;
    Vec4* way;
    s32 i;
    Vec4* point;
    PrimSprite* sprite;
    Vec4 out;
    Vec4 place;
    Vec4 along;
    Angles turn;

    prim->mPriority = 60000;
    PrimSetTexture(prim, texture);
    prim->mAlpha = 0x44;
    place = *at;
    turn.z = 0;
    out.x = 0.0f;
    out.y = 0.0f;
    angle = self->mAngles;
    way = self->mWays;
    point = prim->mPoints[0];
    sprite = prim->mVertices[0];
    for (i = 0; i < kPuffs; i++) {
        PSVEC4Scale(&self->mSpread, &along, Random01());
        PSVEC4Add(&place, &along, &place);      /* each one starts farther away than the last */
        turn.x = Random() & 0xFFF;
        turn.y = Random() & 0x7FF;
        out.z = 500.0f * Random01();
        TransformMake(&place, &turn);
        TransformPoints(&out, point, 1);
        TransformDirections(&out, way, 1);
        PSVEC4Scale(way, way, 0.1f * Random01() + 0.01f);
        sprite->u0 = 0;
        sprite->v0 = 0;
        sprite->u1 = 0x1000;
        sprite->v1 = 0x1000;
        *angle = kFullTurn * Random01();
        sprite->mWidth = self->mSize * cosf(*angle);
        sprite->mHeight = self->mSize * sinf(*angle);
        sprite->r = sprite->g = sprite->b = (Random() & 0xF) + 0x30;
        sprite->a = 0.5f * (32.0f * (1.0f + Random01()));
        point++;
        angle++;
        way++;
        sprite++;
    }
    memcpy(prim->mPoints[1], prim->mPoints[0], kPuffs * sizeof(Vec4));
    memcpy(prim->mVertices[1], prim->mVertices[0], kPuffs * sizeof(PrimSprite));
    return 1;
}

static s32 BackBlastInit(BackBlast* self, Vec4* at, Vec4* way) {
    Prim* prim;
    Texture* texture;
    Vec4 behind;

    self->mGround = MapsGrounds(gTextureSet);
    self->x34_ = 0;
    self->mAt = at;
    self->mTime = 30;
    VecNormalize(way, &self->mWay);
    PSVEC4Scale(&self->mWay, &self->mSpread, 5.0f);
    PSVEC4Scale(&self->mWay, &behind, -700.0f);
    PSVEC4Add(at, &behind, &self->mPlace);
    PSVEC4Scale(&self->mWay, &self->mWay, 100.0f);
    self->mSize = 100.0f * Random01() + 300.0f;
    self->x38_ = 0.05f * self->mSize;
    self->x40_ = 0.5f * self->mSize;
    texture = TextureFind(NameHash("bombgas6_alp"));
    prim = self->mPrim = PrimNew(0xA0005, 2, kPuffs / 2, 0);
    if (prim == NULL) {
        return -1;
    }
    BackBlastMakePrim(self, prim, texture, at);
    prim->mFlags |= 0xE000;
    return 0;
}

void* NewBackBlast(Vec4* at, Vec4* way) {
    BackBlast* self = ActorNew(6, kActorNoLowMemory, sizeof(BackBlast), 0);

    if (self != NULL) {
        ActorSetFuncs(self, (ActorFunc)BackBlastUpdate, (ActorFunc)BackBlastEnd);
        self->mActor.mFlags |= 0x80;
        self->mActor.mSibling = NULL;
        self->mActor.mOwner = NULL;
        self->mActor.mChild = NULL;
        self->mActor.mMessage = ActorDefaultMessage;
        if (BackBlastInit(self, at, way) < 0) {
            ActorEnd(self);
            return NULL;
        }
    }
    return self;
}
