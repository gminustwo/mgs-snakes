#include "Engine/Actor.h"
#include "Engine/Matrix.h"
#include "Engine/Message.h"
#include "Engine/Prim.h"
#include "Engine/Scratchpad.h"
#include "Engine/Texture.h"
#include "Engine/Transform.h"
#include "Game/BubbleBurst.h"
#include "Game/Effects.h"
#include "Game/PointTools.h"
#include "Game/PrimTools.h"
#include "Game/Situation.h"
#include "Runtime/String.h"
#include "Sdk/MTX.h"

enum { kBubbles = 1024 };

typedef struct BubbleBurst {
    Actor mActor;                   /* 0x00 */
    s32 mName;                      /* 0x30  message 1: it stands still, 0: it goes on */
    s32 x34_;
    Message* mMessages;             /* 0x38 */
    u8 x3c_[0x10];
    Vec4 mPlace;                    /* 0x4C */
    Vec4 mWay;                      /* 0x5C */
    f32 mMinSize, mMaxSize;         /* 0x6C */
    s32 mMinFrames, mMaxFrames;     /* 0x74  how long before a bubble fades */
    s32 mColor;                     /* 0x7C */
    s32 mIsStopped;                 /* 0x80 */
    s32 mPieces, mPoints;           /* 0x84 */
    s32 mIsWide;                    /* 0x8C */
    s32 mCount;                     /* 0x90  bubbles there are by now */
    s32 mTime;                      /* 0x94  left */
    Vec4 mSpeeds[kBubbles];         /* 0x98 */
    s32 mLives[kBubbles];           /* 0x4098 */
    Prim* mPrim;                    /* 0x5098  a point's w is the bubble's size */
} BubbleBurst;
CHECK_OFFSETOF(BubbleBurst, mSpeeds, 0x98);
CHECK_SIZEOF(BubbleBurst, 0x509C);

static void BubbleBurstMessages(BubbleBurst* self) {
    Message* message;
    s32 count, i;

    count = MessagesFor(self->mName, &self->mMessages);
    message = self->mMessages;
    for (i = 0; i < count; i++) {
        switch (message->mWords[0]) {
        case 0:
            self->mIsStopped = 0;
            break;
        case 1:
            self->mIsStopped = 1;
            break;
        }
        message++;
    }
}

static void BubbleBurstUpdate(BubbleBurst* self) {
    Prim* prim;
    Vec4* from;
    PrimSprite* sprite;
    Vec4* point;
    s32* life;
    Vec4* speed;
    Vec4* points;
    s32 count, added;
    f32* noise;
    s32 buffer, old;
    s32 i;

    BubbleBurstMessages(self);
    if (self->mIsStopped) {
        return;
    }
    prim = self->mPrim;
    PrimUseTexture(prim, gTextureSet);
    old = prim->mBuffer;
    prim->mBuffer ^= 1;
    buffer = prim->mBuffer;
    from = prim->mPoints[old];
    points = prim->mPoints[buffer];
    life = self->mLives;
    speed = self->mSpeeds;
    fn_7F1C77B0((f32*)(gScratchpad + 0x3000), 1024);
    noise = (f32*)(gScratchpad + 0x3000);
    count = self->mCount;
    added = rand() % 9 + 28;
    if (count + added > self->mPieces * self->mPoints) {
        added = self->mPieces * self->mPoints - count;
    }
    if (count < self->mPieces * self->mPoints) {
        sprite = prim->mVertices[buffer];
        point = points + count;
        sprite += count;
        memcpy(points, from, self->mCount * sizeof(Vec4));
        if (self->mIsWide) {
            for (i = 0; i < added; i++) {
                point->x = 400.0f * RandomBothWays() + self->mPlace.x - 50.0f;
                point->y = self->mPlace.y - 550.0f * Random01() - 100.0f;
                point->z = 1800.0f * RandomBothWays() + self->mPlace.z;
                point->w = 10.0f * Random01() + 10.0f;
                sprite->a = 0;
                point++;
                sprite++;
            }
        } else {
            for (i = 0; i < added; i++) {
                point->x = 50.0f * RandomBothWays() + self->mPlace.x;
                point->y = 50.0f * RandomBothWays() + self->mPlace.y;
                point->z = 50.0f * RandomBothWays() + self->mPlace.z;
                point->w = 10.0f * Random01() + 10.0f;
                sprite->a = 0;
                point++;
                sprite++;
            }
        }
    } else if (self->mCount != 0) {
        memcpy(points, from, self->mCount * sizeof(Vec4));
    }
    sprite = prim->mVertices[buffer];
    point = points;
    if (self->mIsWide) {
        for (i = 0; i < self->mCount; i++) {
            point->x += speed->x;
            point->y += -kGravity * point->w + speed->y;
            point->z += 0.5f * speed->z;
            if (*life < 24 || self->mTime < 24) {
                if (sprite->a >= 4) {
                    sprite->a -= 4;
                }
            } else if (sprite->a < 0x30) {
                sprite->a += 8;
            }
            PSVEC4Scale(speed, speed, 0.98f);
            speed->y -= 0.1;
            if (*life > 0) {
                --*life;
            }
            speed++;
            life++;
            point++;
            sprite++;
        }
    } else {
        for (i = 0; i < self->mCount; i++) {
            point->x += 0.5f * speed->x + point->w * noise[0];
            point->y += -kGravity / 8.0f * point->w + 0.5f * speed->y;
            point->z += 0.5f * speed->z + point->w * noise[1];
            noise += 2;
            if (point->y >= lbl_80556DEC) {
                f32 size = Random01();      /* at the surface it only becomes invisible */

                size *= size * size;
                point->w = 10.0f * size + 10.0f;
                sprite->a = 0;
            } else if (*life < 32) {
                sprite->a = *life;
            } else {
                sprite->a = 32;
            }
            PSVEC4Scale(speed, speed, 0.98f);
            if (*life > 0) {
                --*life;
            }
            speed++;
            life++;
            point++;
            sprite++;
        }
    }
    self->mCount = count + added;
    if (self->mCount >= self->mPieces * self->mPoints) {
        self->mCount = self->mPieces * self->mPoints;
    }
    if (self->mTime > 0) {
        self->mTime--;
        if (self->mTime == 0) {
            ActorEnd(self);
        }
    }
}

static void BubbleBurstEnd(BubbleBurst* self) {
    self->mPrim = PrimEnd(self->mPrim);
}

static s32 BubbleBurstMakePrim(BubbleBurst* self, Prim* prim, Texture* texture, s32 color) {
    Vec4 direction;
    Vec4 at;
    Angles angles;
    Angles turn;                    /* never set before it is added to: the game's mistake, angles was meant */
    Vec4* point;
    Vec4* points;
    Vec4* points2;
    PrimSprite* sprites;
    PrimSprite* sprites2;
    PrimSprite* sprite;
    s32 i, spread;
    s32 r, g, b;
    f32 part;

    prim->mPriority = -10000;
    PrimSetTexture(prim, texture);
    points = prim->mPoints[0];
    points2 = prim->mPoints[1];
    sprites = prim->mVertices[0];
    sprites2 = prim->mVertices[1];
    VecNormalize(&self->mWay, &direction);
    WayLength(&self->mWay);
    fn_7F22F628(&angles, &direction);
    point = points;
    for (i = 0; i < self->mPieces * self->mPoints; i++) {
        spread = rand() % 33 - 16;
        part = Random01();
        part *= part * part;
        self->mLives[i] = self->mMinFrames + rand() % (self->mMaxFrames - self->mMinFrames + 1);
        point->w = part * (self->mMaxSize - self->mMinSize) + self->mMinSize;
        turn.x += spread;
        turn.y += spread;
        turn.z = 0;
        TransformMake(&lbl_7F493220, &turn);
        PSVEC4Scale(&self->mWay, &at,
                    0.5f + (1.0f - 0.5f * ((point->w - self->mMinSize) / (self->mMaxSize - self->mMinSize))));
        TransformDirections(&at, &self->mSpeeds[i], 1);
        point++;
    }
    memcpy(points2, points, self->mPieces * self->mPoints * sizeof(Vec4));
    sprite = sprites;
    point = points;
    r = color >> 24;
    g = (color >> 16) & 0xFF;
    b = (color >> 8) & 0xFF;
    for (i = 0; i < self->mPieces * self->mPoints; i++) {
        sprite->mHeight = sprite->mWidth = point->w;
        sprite->u0 = 0;
        sprite->v0 = 0;
        sprite->u1 = 0x1000;
        sprite->v1 = 0x1000;
        sprite->r = r;
        sprite->g = g;
        sprite->b = b;
        sprite->a = 0;
        sprite++;
        point++;
    }
    memcpy(sprites2, sprites, self->mPieces * self->mPoints * sizeof(PrimSprite));
    return 1;
}

static s32 BubbleBurstInit(BubbleBurst* self) {
    Prim* prim;
    Texture* texture;

    self->mCount = 0;
    self->mIsStopped = 0;
    prim = self->mPrim = PrimNew(kPrimBlended | kPrimTextured | kPrimSprites, self->mPieces, self->mPoints, 0);
    if (prim == NULL) {
        return -1;
    }
    if (self->mIsWide) {
        texture = TextureFind(0xBC98FB);
    } else {
        texture = TextureFind(0x36D73B);
    }
    BubbleBurstMakePrim(self, prim, texture, self->mColor);
    if (self->mIsWide) {
        prim->mAlpha = 0x44;
    } else {
        prim->mAlpha = 0x48;
    }
    return 0;
}

void* NewBubbleBurst(s32 name, Vec4* place, Vec4* way, f32 minSize, f32 maxSize, s32 minFrames, s32 maxFrames, s32 color, s32 pieces,
                     s32 points, s32 isWide) {
    BubbleBurst* self = ActorNew(9, kActorNoLowMemory, sizeof(BubbleBurst), 0);

    if (self != NULL) {
        ActorSetFuncs(self, (ActorFunc)BubbleBurstUpdate, (ActorFunc)BubbleBurstEnd);
        self->mActor.mFlags |= 0x80;
        self->mActor.mSibling = NULL;
        self->mActor.mOwner = NULL;
        self->mActor.mChild = NULL;
        self->mActor.mMessage = ActorDefaultMessage;
        self->mName = name;
        self->mPlace = *place;
        self->mWay = *way;
        self->mMinSize = minSize;
        self->mMaxSize = maxSize;
        self->mMinFrames = minFrames;
        self->mMaxFrames = maxFrames;
        self->mColor = color;
        self->mPieces = pieces;
        self->mPoints = points;
        self->mIsWide = isWide;
        if (self->mIsWide) {
            self->mTime = maxFrames;
        } else {
            self->mTime = maxFrames + 180;
        }
        if (BubbleBurstInit(self) < 0) {
            ActorEnd(self);
            return NULL;
        }
    }
    return self;
}
