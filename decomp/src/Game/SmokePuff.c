#include "Engine/Actor.h"
#include "Engine/Prim.h"
#include "Engine/Transform.h"
#include "Engine/Vector.h"
#include "Game/Effects.h"
#include "Runtime/String.h"

/* A puff of 32 sprites that fly off in a narrow cone, slow down and fade: smoke or dust where something hits or breaks. */

enum { kRows = 4, kInRow = 8, kPuffs = kRows * kInRow };

typedef struct SmokePuff {
    Actor mActor;                   /* 0x000 */
    Prim* mPrim;                    /* 0x030 */
    Vec4 mPlace;                    /* 0x034 */
    Vec4 mVelocities[kPuffs];       /* 0x044  w: 0: it hasn't started yet */
    s32 mKind;                      /* 0x244 */
    s32 mLeft;                      /* 0x248  frames */
    s32 mFrames;                    /* 0x24C */
    f32 mLength;                    /* 0x250  of the way that it was given */
} SmokePuff;
CHECK_SIZEOF(SmokePuff, 0x254);

#define kTwoPi (2.0f * 3.1415937f)

static void SmokePuffUpdate(SmokePuff* self) {
    PrimSprite* sprite;
    s32 row;
    s32 alpha;
    Vec4* point;
    Vec4* velocity;
    Vec4* before;
    s32 starts, i;

    alpha = self->mLeft * 64 / self->mFrames;
    if (alpha < 0) {
        alpha = 0;
    }
    velocity = self->mVelocities;
    self->mPrim->mBuffer ^= 1;
    point = self->mPrim->mPoints[self->mPrim->mBuffer];
    before = self->mPrim->mPoints[1 - self->mPrim->mBuffer];
    sprite = self->mPrim->mVertices[self->mPrim->mBuffer];
    for (row = 0; row < kRows; row++) {
        starts = (Random() & 1) + 1;
        for (i = 0; i < kInRow; i++) {
            if (velocity->w == 0.0f && starts >= 0) {
                starts--;
                velocity->w = 1.0f;
                *point = self->mPlace;
            } else {
                velocity->y += 0.66f * kGravity;
                velocity->x *= 0.97f;
                velocity->y *= 0.97f;
                velocity->z *= 0.97f;
                point->x = before->x + velocity->x;
                point->y = before->y + velocity->y;
                point->z = before->z + velocity->z;
            }
            sprite->a = alpha;
            if (alpha == 0) {
                sprite->mWidth = 0;
                sprite->mHeight = 0;
            }
            point++;
            before++;
            sprite++;
            velocity++;
        }
    }
    self->mLeft--;
    if (self->mLeft < -1) {
        ActorEnd(self);
    }
}

static void SmokePuffEnd(SmokePuff* self) {
    self->mPrim = fn_7F1C6BB4(self->mPrim);
}

/* color: red is the lowest byte */
static s32 SmokePuffMakeSprites(SmokePuff* self, Prim* prim, Texture* texture, f32 size, f32 speed, Vec4* place, Angles* turn, u32 color) {
    Vec4 way;
    Angles roll;
    u32 red, green, blue, alpha;
    Vec4* point;
    Vec4* velocity;
    PrimSprite* sprite;
    s32 row, i;
    f32 angle, fast;

    prim->mPriority = 0;
    PrimSetTexture(prim, texture);
    point = prim->mPoints[0];
    velocity = self->mVelocities;
    sprite = prim->mVertices[0];
    way.y = 0.0f;
    roll.y = 0;                     /* x isn't set: the game's mistake */
    red = color & 0xFF;
    green = (color >> 8) & 0xFF;
    blue = (color >> 16) & 0xFF;
    alpha = color >> 24;
    for (row = 0; row < kRows; row++) {
        for (i = 0; i < kInRow; i++) {
            *point = *place;
            fast = speed * Random01();
            angle = 0.06f * (kTwoPi * Random01());
            way.z = fast * cosf(angle);
            way.x = fast * sinf(angle);
            roll.z = Random() & 0xFFF;
            TransformMake(&lbl_7F493220, &roll);
            TransformDirections(&way, velocity, 1);
            angle = kTwoPi * Random01();
            sprite->mWidth = size * cosf(angle);
            sprite->mHeight = size * sinf(angle);
            sprite->u0 = 0;
            sprite->v0 = 0;
            sprite->u1 = 0x1000;
            sprite->v1 = 0x1000;
            sprite->r = red;
            sprite->g = green;
            sprite->b = blue;
            sprite->a = alpha;
            point++;
            velocity++;
            sprite++;
        }
    }
    TransformMake(&lbl_7F493220, turn);
    TransformDirections(self->mVelocities, self->mVelocities, kPuffs);
    memcpy(prim->mPoints[1], prim->mPoints[0], kPuffs * sizeof(Vec4));
    memcpy(prim->mVertices[1], prim->mVertices[0], kPuffs * sizeof(PrimSprite));
    return 1;
}

static s32 SmokePuffInit(SmokePuff* self, Vec4* place, Vec4* way, s32 kind) {
    Angles turn;
    Prim* prim;
    Texture* texture;

    self->mPlace = *place;
    self->mLength = VecLength(way);
    if (self->mLength != 0.0f) {
        fn_7F1C6BF4(&lbl_7F493220, way, &turn);
    } else {
        turn.x = 0;
        turn.y = 0;
        turn.z = 0;
    }
    prim = self->mPrim = PrimNew(kPrimBlended | kPrimTextured | kPrimSpritesTurned, kRows, kInRow, 0);
    if (prim == NULL) {
        return -1;
    }
    self->mKind = kind;
    switch (self->mKind) {
    case 0:
    default:
        texture = TextureFind(0xB99661);
        self->mFrames = self->mLeft = 30;
        SmokePuffMakeSprites(self, prim, texture, 100.0f, 60.0f, place, &turn, 0x40808080);
        prim->mAlpha = 0x44;
        break;
    case 1:
        texture = TextureFind(0x65FFA1);
        self->mFrames = self->mLeft = 30;
        SmokePuffMakeSprites(self, prim, texture, 190.0f, 100.0f, place, &turn, 0x40806070);
        prim->mAlpha = 0x44;
        break;
    case 2:
        texture = TextureFind(0x65FFA1);
        self->mFrames = self->mLeft = 10;
        SmokePuffMakeSprites(self, prim, texture, 120.0f, 50.0f, place, &turn, 0x700A0040);
        prim->mAlpha = 0x44;
        break;
    case 3:
        texture = TextureFind(0xE5AECE);
        self->mFrames = self->mLeft = 25;
        SmokePuffMakeSprites(self, prim, texture, 120.0f, 50.0f, place, &turn, 0x40808080);
        prim->mAlpha = 0x44;
        break;
    case 4:
        texture = TextureFind(0x7F3465);
        self->mFrames = self->mLeft = 60;
        SmokePuffMakeSprites(self, prim, texture, 200.0f, -180.0f, place, &turn, 0x40808080);
        prim->mAlpha = 0x44;
        break;
    }
    prim->mHidden |= 0xE000;
    return 0;
}

void* fn_7F1EDD18(const void* at, const Vec4* way, s32 kind) {
    SmokePuff* self = ActorNew(6, kActorNoLowMemory, sizeof(SmokePuff), 0);

    if (self != NULL) {
        ActorSetFuncs(self, (ActorFunc)SmokePuffUpdate, (ActorFunc)SmokePuffEnd);
        self->mActor.mFlags |= 0x80;
        self->mActor.mSibling = NULL;
        self->mActor.mOwner = NULL;
        self->mActor.mChild = NULL;
        self->mActor.mMessage = ActorDefaultMessage;
        if (SmokePuffInit(self, (Vec4*)at, (Vec4*)way, kind) < 0) {
            ActorEnd(self);
            return NULL;
        }
    }
    return self;
}
