#include "Engine/Actor.h"
#include "Engine/Matrix.h"
#include "Engine/ObjectDraw.h"
#include "Engine/Prim.h"
#include "Engine/System.h"
#include "Engine/Texture.h"
#include "Engine/Transform.h"
#include "Game/Particles.h"
#include "Game/RayGlow.h"
#include "Runtime/String.h"

/* What is seen of Rex's ray (Game/RexRay.c hurts with it): a line of sprites from one end to the other, and sparks at both ends. Its owner
   tells it by messages where the ends are. */

#define PI 3.1415927f

enum { kSprites = 6 * 32 };

typedef struct RayGlow {
    Actor mActor;                   /* 0x00 */
    Phases mPhases;                 /* 0x30  0: nothing, 1: it is on */
    Matrix mTo;                     /* 0x44  the last place it was told */
    Vec4 mFrom;                     /* 0x84  the one before */
    u8 r, g, b;                     /* 0x94 */
    f32 mWidth;                     /* 0x98 */
    Texture* mTexture;              /* 0x9C */
    Prim* mPrim;                    /* 0xA0 */
    void* mBolts;                   /* 0xA4  made and hidden, but nothing is put into it */
    void* mSparks[2];               /* 0xA8 */
} RayGlow;
CHECK_SIZEOF(RayGlow, 0xB0);

static u8 RayGlowRun(RayGlow* self);

static void RayGlowUpdate(RayGlow* self) {
    if (!RayGlowRun(self)) {
        ActorEnd(self);
    }
}

static void RayGlowEnd(RayGlow* self) {
    s32 i;

    self->mPrim = fn_7F1C6BB4(self->mPrim);
    for (i = 0; i < 2; i++) {
        SpriteCloudFree(self->mSparks[i]);
    }
    LineCloudFree(self->mBolts);
}

static u8 RayGlowRun(RayGlow* self) {
    PhasesRun(&self->mPhases);
    return 1;
}

static void RayGlowShow(RayGlow* self, s32 width) {
    self->mPrim->mFlags &= ~0x1000;
    self->mWidth = width;
    PhasesBegin(&self->mPhases, 1);
}

static void RayGlowHide(RayGlow* self) {
    s32 i;

    self->mPrim->mFlags |= 0x1000;
    PhasesBegin(&self->mPhases, 0);
    self->mPrim->mFlags |= 0x3000;
    for (i = 0; i < 2; i++) {
        SpriteCloudShow(self->mSparks[i], 0);
    }
    LineCloudClear(self->mBolts);
    LineCloudShow(self->mBolts, 0);
}

static void RayGlowNext(RayGlow* self) {
    self->mFrom = self->mTo.mRow[3];
}

static void RayGlowBegin(void* data) {
    RayGlow* self = data;
    s32 i;

    self->mPrim->mFlags &= ~0x3000;
    for (i = 0; i < 2; i++) {
        SpriteCloudShow(self->mSparks[i], 1);
    }
    LineCloudShow(self->mBolts, 1);
}

static u8 RayGlowFrame(void* data) {
    RayGlow* self = data;
    Vec4* point;
    PrimSprite* sprite;
    s32 buffer;
    s32 filled;
    s32 i, count, number, left, sparks;
    Vec4 from;
    Vec4 to;
    Vec4 middle;
    Vec4 size;
    Vec4 speed;
    Vec4 way;
    Angles turn;
    f32 time;
    f32 width;
    f32 length;

    time = FrameTime();
    self->mPrim->mBuffer ^= 1;
    buffer = self->mPrim->mBuffer;
    point = self->mPrim->mPoints[buffer];
    sprite = self->mPrim->mVertices[buffer];
    from = self->mFrom;
    to = self->mTo.mRow[3];
    width = self->mWidth * (0.7f + 0.3f * Random01());
    count = DistanceBetween(&from, &to) / (0.3f * width);
    if (count < 1) {
        count = 1;
    } else if (count > kSprites) {
        count = kSprites;
    }
    middle = lbl_7F493220;
    filled = 0;
    for (i = 0; i < count; i++) {
        f32 part = (f32)i / (f32)(count - 1);

        point->x = part * (to.x - from.x) + from.x;
        point->y = part * (to.y - from.y) + from.y;
        point->z = part * (to.z - from.z) + from.z;
        middle.x += point->x;
        middle.y += point->y;
        middle.z += point->z;
        sprite->mWidth = width;
        sprite->mHeight = width;
        sprite->u0 = 0;
        sprite->v0 = 0;
        sprite->u1 = 4096;
        sprite->v1 = 4096;
        sprite->r = 64;
        sprite->g = 128;
        sprite->b = 255;
        sprite->a = 255;
        point++;
        sprite++;
        filled++;
    }
    left = kSprites - filled;
    if (filled > 0) {
        middle.x /= (f32)filled;
        middle.y /= (f32)filled;
        middle.z /= (f32)filled;
    }
    for (i = 0; i < left; i++) {
        *point = middle;
        sprite->mWidth = 0;
        sprite->mHeight = 0;
        sprite->u0 = 0;
        sprite->v0 = 0;
        sprite->u1 = 0;
        sprite->v1 = 0;
        sprite->r = 0;
        sprite->g = 0;
        sprite->b = 0;
        sprite->a = 0;
        point++;
        sprite++;
    }

    count = 4.0f * time;
    for (i = 0; i < count; i++) {
        size.y = size.x = self->mWidth * (8.0f + 2.0f * Random01());
        number = SpriteCloudAdd(self->mSparks[1], &self->mFrom, &size, 16);
        if (number >= 0) {
            way.x = to.x - from.x;
            way.y = to.y - from.y;
            way.z = to.z - from.z;
            VecNormalize(&way, &way);
            turn.x = (u16)((u32)Random() % 910 + 3640) % 4096;
            turn.y = (u16)((u32)Random() % 910 + 3640) % 4096;
            turn.z = 0;
            TransformMake(&lbl_7F493220, &turn);
            TransformPoints(&way, &way, 1);
            length = time * (20.0f + 10.0f * Random01());
            speed.x = way.x * length;
            speed.y = way.y * length;
            speed.z = way.z * length;
            SpriteCloudSetSpeed(self->mSparks[1], number, &speed);
            SpriteCloudSetColor(self->mSparks[1], number, self->r, self->g, self->b);
            SpriteCloudSetFade(self->mSparks[1], number, -16.0f / (20.0f / time));
            SpriteCloudSetTurn(self->mSparks[1], number, 2.0f * PI * Random01());
        }
    }
    sparks = 2.0f * time;
    for (i = 0; i < sparks; i++) {
        size.y = size.x = self->mWidth * (2.0f + 10.0f * Random01());
        number = SpriteCloudAdd(self->mSparks[1], &self->mFrom, &size, 32);
        if (number >= 0) {
            way.x = to.x - from.x;
            way.y = to.y - from.y;
            way.z = to.z - from.z;
            VecNormalize(&way, &way);
            length = time * (80.0f + 20.0f * Random01());
            speed.x = way.x * length;
            speed.y = way.y * length;
            speed.z = way.z * length;
            SpriteCloudSetSpeed(self->mSparks[1], number, &speed);
            SpriteCloudSetColor(self->mSparks[1], number, self->r, self->g, self->b);
            SpriteCloudSetFade(self->mSparks[1], number, -32.0f / (30.0f / time));
            SpriteCloudSetTurn(self->mSparks[1], number, 2.0f * PI * Random01());
        }
    }
    for (i = 0; i < count; i++) {
        size.y = size.x = 0.5f * self->mWidth * (0.6f + 0.4f * Random01());
        number = SpriteCloudAdd(self->mSparks[0], &to, &size, 255);
        if (number >= 0) {
            way.x = from.x - to.x;
            way.y = from.y - to.y;
            way.z = from.z - to.z;
            VecNormalize(&way, &way);
            turn.x = (u32)Random() % 910 - 455;
            turn.y = (u32)Random() % 910 - 455;
            turn.z = 0;
            TransformMake(&lbl_7F493220, &turn);
            TransformPoints(&way, &way, 1);
            length = time * (40.0f + 10.0f * Random01());
            speed.x = way.x * length;
            speed.y = way.y * length;
            speed.z = way.z * length;
            SpriteCloudSetSpeed(self->mSparks[0], number, &speed);
            SpriteCloudSetColor(self->mSparks[0], number, self->r, self->g, self->b);
        }
    }
    for (i = 0; i < count; i++) {
        size.y = size.x = self->mWidth * (5.0f + 2.0f * Random01());
        number = SpriteCloudAdd(self->mSparks[1], &to, &size, 24);
        if (number >= 0) {
            way.x = from.x - to.x;
            way.y = from.y - to.y;
            way.z = from.z - to.z;
            VecNormalize(&way, &way);
            turn.x = (u32)Random() % 910 - 455;
            turn.y = (u32)Random() % 910 - 455;
            turn.z = 0;
            TransformMake(&lbl_7F493220, &turn);
            TransformPoints(&way, &way, 1);
            length = time * (25.0f + 10.0f * Random01());
            speed.x = way.x * length;
            speed.y = way.y * length;
            speed.z = way.z * length;
            SpriteCloudSetSpeed(self->mSparks[1], number, &speed);
            SpriteCloudSetColor(self->mSparks[1], number, self->r, self->g, self->b);
            SpriteCloudSetFade(self->mSparks[1], number, -24.0f / (15.0f / time));
            SpriteCloudSetTurn(self->mSparks[1], number, 2.0f * PI * Random01());
        }
    }
    return 1;
}

static PhaseFuncs sPhases[2] = {{NULL, NULL}, {RayGlowBegin, RayGlowFrame}};
static CloudSetup sSparks[2] = {{15, 150, 1}, {16, 300, 1}};

static s32 RayGlowInit(RayGlow* self, u32 color) {
    s32 i;

    self->mTo = kIdentity;
    self->mFrom = lbl_7F493220;
    self->r = color;
    self->g = color >> 8;
    self->b = color >> 16;
    self->mWidth = 200.0f;
    self->mTexture = NULL;
    self->mPrim = NULL;
    PhasesInit(&self->mPhases, self, sPhases, 2);
    self->mPrim = PrimNew(0xA0004, 6, 32, 0);
    if (self->mPrim == NULL) {
        return 0;
    }
    self->mTexture = TextureFind(0x133522);
    self->mPrim->mPriority = 0;
    PrimSetTexture(self->mPrim, self->mTexture);
    self->mPrim->mAlpha = BlendMode(1);
    memset(self->mPrim->mPoints[0], 0, kSprites * sizeof(Vec4));
    memset(self->mPrim->mPoints[1], 0, kSprites * sizeof(Vec4));
    memset(self->mPrim->mVertices[0], 0, kSprites * sizeof(PrimSprite));
    memset(self->mPrim->mVertices[1], 0, kSprites * sizeof(PrimSprite));
    self->mPrim->mFlags |= 0x3000;
    self->mBolts = NewLineCloud(50);
    if (self->mBolts == NULL) {
        return -1;
    }
    for (i = 0; i < 2; i++) {
        self->mSparks[i] = NewSpriteCloud(sSparks[i].mKind, sSparks[i].mCount, sSparks[i].mBlend);
        if (self->mSparks[i] == NULL) {
            return -1;
        }
        SpriteCloudRun(self->mSparks[i], 1);
        SpriteCloudShow(self->mSparks[i], 0);
    }
    return 0;
}

static s32 RayGlowMessage(RayGlow* self, s32 message, s32 value) {
    switch (message) {
    case kRayShow:
        RayGlowShow(self, ((s32*)value)[1]);
        break;
    case kRayHide:
        RayGlowHide(self);
        break;
    case kRayNext:
        RayGlowNext(self);
        break;
    case kRayPlace:
        self->mTo = *(Matrix*)value;
        break;
    default:
        return ActorDefaultMessage(self, message, value);
    }
    return 0;
}

void* NewRayGlow(u32 color) {
    RayGlow* self = ActorNew(6, kActorNoLowMemory, sizeof(RayGlow), 0);

    if (self != NULL) {
        ActorSetFuncs(self, (ActorFunc)RayGlowUpdate, (ActorFunc)RayGlowEnd);
        self->mActor.mFlags |= 0x80;
        self->mActor.mSibling = NULL;
        self->mActor.mOwner = NULL;
        self->mActor.mChild = NULL;
        self->mActor.mMessage = ActorDefaultMessage;
        if (RayGlowInit(self, color) < 0) {
            ActorEnd(self);
            return NULL;
        }
        ActorSetMessage(self, (ActorMessageFunc)RayGlowMessage);
    }
    return self;
}

f32 FrameTime(void) {
    f32 time = lbl_7F47E5D0;

    if (time > 10.0f) {
        return 10.0f;
    }
    if (time < 0.05f) {
        return 0.05f;
    }
    return time;
}
