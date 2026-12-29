#include "Engine/Actor.h"
#include "Engine/Channel.h"
#include "Engine/Matrix.h"
#include "Engine/Texture.h"
#include "Engine/Transform.h"
#include "Game/Camera.h"
#include "Game/Effects.h"
#include "Game/EffectTools.h"
#include "Game/GullDrop.h"
#include "Game/Map.h"
#include "Game/PrimTools.h"
#include "Game/Status.h"
#include "Game/Target.h"
#include "Game/Walls.h"
#include "Runtime/String.h"

/* A gull's dropping on its way down (a guess): two sprites close together. On the ground, or on the face of a Snake who looks up out of
 * his own eyes, another effect goes on from there. */

typedef struct GullDropFalling {
    Actor mActor;                   /* 0x000 */
    s32 mMaps;                      /* 0x030 */
    s32 mGrounds;                   /* 0x034 */
    Vec4 mPlace;                    /* 0x038 */
    Vec4 mBefore;                   /* 0x048  in the last frame */
    Angles mAngles;                 /* 0x058 */
    s32 mLeft;                      /* 0x060  frames */
    s32 mLength;                    /* 0x064 */
    f32 mSize;                      /* 0x068 */
    f32 x6c_;                       /* 0x06C  random, -10 to 40; not used */
    s32 mHasGround;                 /* 0x070 */
    s32 mTime;                      /* 0x074 */
    f32 mGround;                    /* 0x078  its height */
    Vec4 mBounds;                   /* 0x07C  of the ground: least x, least z, greatest x, greatest z */
    u8 x8c_[4];
    Target mTarget;                 /* 0x090  the line it falls along */
    TargetDamage mDamage;           /* 0x150 */
    Vec4 mPoints[2];                /* 0x170  the sprites, from mPlace */
    Prim* mPrim;                    /* 0x190 */
    u8 x194_[0xC];
} GullDropFalling;
CHECK_OFFSETOF(GullDropFalling, mTarget, 0x90);
CHECK_SIZEOF(GullDropFalling, 0x1A0);

/* 1: the camera sees the place */
static s32 IsOnScreen(Vec4* place) {
    Vec4 seen;

    ViewGet(0);
    place->w = 1.0f;
    MatrixApply(&gChannels[0].mWorldToScreen, place, &seen);
    if (seen.z < seen.w) {
        return 0;
    }
    if (seen.w < 0.0f) {
        seen.w = -seen.w;
    }
    if (seen.x > seen.w || seen.x < -seen.w) {
        return 0;
    }
    if (seen.y > seen.w || seen.y < -seen.w) {
        return 0;
    }
    return 1;
}

static void GullDropFallingHit(Target* attack, Target* target, void* data) {
    GullDropFalling* self = data;

    if (target == lbl_80580B44) {
        if (SnakeStatus(3, 0) != 0 && IsOnScreen(&attack->mPosition)) {
            NewGullDropOnView(&attack->mPosition, 300);
            self->mPrim->mFlags |= 0x3000;
        }
        ActorEnd(self);
    }
}

static void GullDropFallingAddTarget(GullDropFalling* self) {
    Target* target = &self->mTarget;
    Vec4 push;                      /* never set: the game's mistake */

    TargetInit(target, kTargetAttacks | kTargetLine | kTargetHasParts | kTargetPasses | 0x11, 0, 3, &lbl_7F493220, &lbl_7F493220);
    TargetSetKind(target, 1);
    TargetSetDamage(target, &self->mDamage, 0, 0xFF, 0, 0, &push);
    TargetSetFunc(target, GullDropFallingHit, self);
    TargetSetLine(&self->mTarget, &self->mBefore, &self->mPlace, gTextureSet);
    TargetAdd(target);
}

static void GullDropFallingMove(Prim* prim, Vec4* place, Vec4* steps, Angles* angles, f32 size) {
    Vec4 step;
    Angles turn;
    s32 i;
    Vec4* point = prim->mPoints[prim->mBuffer];
    Vec4* to = steps;
    f32 length, angle;

    for (i = 0; i < 2; i++) {
        *point = *place;
        length = Random01();
        angle = 0.03f * (2.0f * 3.1415937f * Random01());
        step.z = length * SinFolded(1.5707964f + angle);
        step.x = length * SinFolded(angle);
        turn.z = Random() & 0xFFF;
        TransformMake(&lbl_7F493220, &turn);
        TransformDirections(&step, to, 1);
        point++;
        to++;
    }
    TransformMake(place, angles);
    TransformDirections(prim->mPoints[prim->mBuffer], prim->mPoints[prim->mBuffer], 2);
}

static void GullDropFallingUpdate(GullDropFalling* self) {
    ControlWall floors[2];
    s32 kinds[2];
    f32 heights[2];

    self->mPrim->mBuffer ^= 1;
    self->mBefore = self->mPlace;
    self->mPlace.y += -200.0f;
    if (self->mHasGround) {
        if (self->mPlace.y < self->mGround) {
            self->mPlace.y = self->mGround;
            NewGullDropOnGround(&self->mPlace, &self->mBounds);
            ActorEnd(self);
        }
    } else if (self->mPlace.y < self->mGround) {
        ActorEnd(self);
    }
    if (self->mTime % 4 == 0 && fn_7F106A30(MapsGrounds(gTextureSet), &self->mPlace, 1, 0x10) & 1) {
        fn_7F106DDC(floors, kinds);
        fn_7F106FC0(heights);
        QuadBounds((Vec4*)floors, (f32*)&self->mBounds);
        self->mGround = heights[0];
        self->mHasGround = 1;
    }
    self->mLeft--;
    if (self->mLeft == 0) {
        ActorEnd(self);
    }
    GullDropFallingAddTarget(self);
    GullDropFallingMove(self->mPrim, &self->mPlace, self->mPoints, &self->mAngles, self->mSize);
    self->mTime++;
}

static void GullDropFallingEnd(GullDropFalling* self) {
    self->mPrim = PrimEnd(self->mPrim);
}

static s32 GullDropFallingMakePrim(Prim* prim, Texture* texture, u64 alpha, u32 color, Vec4* place, Vec4* steps, Angles* angles, f32 size,
                                   f32 scale, s32 priority) {
    Vec4 step;
    Angles turn;
    s32 i, j;
    Vec4* point;
    Vec4* to;
    PrimSprite* sprite;
    f32 angle, length;

    prim->mPriority = priority;
    PrimSetTexture(prim, texture);
    prim->mAlpha = alpha;
    point = prim->mPoints[0];
    sprite = prim->mVertices[0];
    turn.x = 0;
    to = steps;
    step.y = 0.0f;
    turn.y = 0;
    for (i = 0; i < 1; i++) {
        fn_7F174330((angles->z + i * (rand() % 385 + 128)) & 0xFFF);
        for (j = 0; j < 2; j++) {
            *point = *place;
            length = scale * Random01();
            angle = 0.03f * (2.0f * 3.1415937f * Random01());
            step.z = length * SinFolded(1.5707964f + angle);
            step.x = length * SinFolded(angle);
            turn.z = Random() & 0xFFF;
            TransformMake(&lbl_7F493220, &turn);
            TransformDirections(&step, to, 1);
            angle = 2.0f * 3.1415937f * Random01();
            sprite->mWidth = size * SinFolded(1.5707964f + angle);
            sprite->mHeight = size * SinFolded(angle);
            sprite->u0 = 0;
            sprite->v0 = 0;
            sprite->u1 = 0x1000;
            sprite->v1 = 0x1000;
            sprite->r = 0x8B;
            sprite->g = 0x96;
            sprite->b = 0x73;
            sprite->a = 0x80;
            sprite++;
            point++;
            to++;
        }
    }
    TransformMake(place, angles);
    TransformDirections(prim->mPoints[0], prim->mPoints[0], 2);
    memcpy(prim->mPoints[1], prim->mPoints[0], 2 * sizeof(Vec4));
    memcpy(prim->mVertices[1], prim->mVertices[0], 2 * sizeof(PrimSprite));
    return 1;
}

static s32 GullDropFallingInit(GullDropFalling* self, Vec4* at) {
    ControlWall floors[2];
    s32 kinds[2];
    f32 heights[2];
    Target* target;
    Texture* texture;

    self->mMaps = gTextureSet;
    self->mGrounds = MapsGrounds(self->mMaps);
    self->mPlace = *at;
    self->mBefore = *at;
    self->mLeft = self->mLength = 900;
    self->mAngles = gNoAngles;
    self->mSize = 20.0f;
    self->x6c_ = rand() % 51 - 10;
    self->mHasGround = 0;
    self->mGround = -50000.0f;
    if (fn_7F106A30(MapsGrounds(gTextureSet), &self->mPlace, 1, 0x10) & 1) {
        fn_7F106DDC(floors, kinds);
        fn_7F106FC0(heights);
        QuadBounds((Vec4*)floors, (f32*)&self->mBounds);
        self->mGround = heights[0];
        self->mHasGround = 1;
    }
    target = &self->mTarget;
    TargetInit(target, kTargetAttacks | kTargetLine | kTargetHasParts | 0x11, 0, 3, &lbl_7F493220, &lbl_7F493220);
    TargetSetKind(target, 1);
    self->mPrim = PrimNew(kPrimBlended | kPrimTextured | kPrimSpritesTurned, 1, 2, 0);
    if (self->mPrim == NULL) {
        return -1;
    }
    texture = TextureFind(0x87A2F4);
    GullDropFallingMakePrim(self->mPrim, texture, 0x44, ColorPack(0x8B, 0x96, 0x73, 0x80), &self->mPlace, self->mPoints, &self->mAngles,
                            self->mSize, 1.0f, -100);
    return 0;
}

void* NewGullDrop(Vec4* at) {
    GullDropFalling* self = ActorNew(6, kActorNoLowMemory, sizeof(GullDropFalling), 0);

    if (self != NULL) {
        ActorSetFuncs(self, (ActorFunc)GullDropFallingUpdate, (ActorFunc)GullDropFallingEnd);
        self->mActor.mFlags |= 0x80;
        self->mActor.mSibling = NULL;
        self->mActor.mOwner = NULL;
        self->mActor.mChild = NULL;
        self->mActor.mMessage = ActorDefaultMessage;
        if (GullDropFallingInit(self, at) < 0) {
            ActorEnd(self);
            return NULL;
        }
    }
    return self;
}
