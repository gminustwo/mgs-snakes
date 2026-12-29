#include "Game/BubbleStreams.h"
#include "Engine/Actor.h"
#include "Engine/Memory.h"
#include "Engine/Message.h"
#include "Engine/Prim.h"
#include "Engine/Scratchpad.h"
#include "Engine/Texture.h"
#include "Game/Effects.h"
#include "Game/PrimTools.h"
#include "Game/Situation.h"
#include "Runtime/String.h"
#include "Sdk/MTX.h"

/* Bubbles that several moving things leave behind them under water. They rise until they are at its surface, and stay there unseen. */

enum { kBlock = 16 };

typedef struct BubbleStreams {
    Actor mActor;                   /* 0x00 */
    s32 mName;                      /* 0x30  messages to it: 0 shows them, 1 hides them */
    u8 x34_[4];
    Message* mMessages;             /* 0x38 */
    s32 mIsHidden;                  /* 0x3C */
    s32 mCount;                     /* 0x40  streams */
    s32 mBlocks;                    /* 0x44  how many bubbles each has at most, in blocks of 16 */
    s32 mNew;                       /* 0x48  new ones in every frame */
    s16* mUsed;                     /* 0x4C  bubbles of each stream so far */
    Vec4* mBefore;                  /* 0x50  mPlaces of the last frame */
    s16* mFrames;                   /* 0x54 */
    Vec4* mPlaces;                  /* 0x58 */
    Prim* mPrim;                    /* 0x5C */
} BubbleStreams;
CHECK_SIZEOF(BubbleStreams, 0x60);

static void BubbleStreamsMessages(BubbleStreams* self) {
    Message* message;
    s32 i, count;

    count = MessagesFor(self->mName, &self->mMessages);
    message = self->mMessages;
    for (i = 0; i < count; i++, message++) {
        switch (message->mWords[0]) {
        case 0:
            self->mIsHidden = 0;
            break;
        case 1:
            self->mIsHidden = 1;
            break;
        }
    }
}

static void BubbleStreamsUpdate(BubbleStreams* self) {
    Vec4 way;
    f32* randoms;
    PrimSprite* sprite;
    PrimSprite* newSprite;
    Vec4* point;
    s32 n;
    s32 k;
    s32 i;
    s16* used;
    Vec4* before;
    s16* frames;
    Vec4* places;
    Vec4* others;
    Vec4* newPoint;
    Vec4* points;
    PrimSprite* sprites;
    f32 part;
    Prim* prim;

    BubbleStreamsMessages(self);
    if (self->mIsHidden != 0) {
        return;
    }
    prim = self->mPrim;
    PrimUseTexture(prim, gTextureSet);
    prim->mBuffer ^= 1;
    randoms = (f32*)(gScratchpad + 0x3000);
    used = self->mUsed;
    before = self->mBefore;
    frames = self->mFrames;
    places = self->mPlaces;
    others = prim->mPoints[(prim->mBuffer + 1) % 2];
    points = prim->mPoints[prim->mBuffer];
    sprites = prim->mVertices[prim->mBuffer];
    fn_7F1C77B0(randoms, 0x400);
    for (i = 0; i < self->mCount; i++) {
        u8 alpha;
        f32* random;

        alpha = 32;
        if (*frames < 32) {
            alpha = *frames;
        }
        if (*frames > 0) {
            s32 old;
            s32 count;

            random = randoms;
            old = *used;
            *used += self->mNew;
            if (*used > self->mBlocks * kBlock) {
                count = self->mBlocks * kBlock - old;
                *used = self->mBlocks * kBlock;
            } else {
                count = self->mNew;
            }
            PSVEC4Subtract(places, before, &way);
            if (old < self->mBlocks * kBlock) {
                newPoint = points + old;
                newSprite = sprites + old;
                memcpy(points, others, *used * sizeof(Vec4));
                for (k = 0; k < count; k++) {
                    part = Random01();
                    newPoint->x = 50.0f * RandomBothWays() + (way.x * part + before->x);
                    newPoint->y = 50.0f * RandomBothWays() + (way.y * part + before->y);
                    newPoint->z = 50.0f * RandomBothWays() + (way.z * part + before->z);
                    newPoint++;
                    newSprite->a = 0;
                    newSprite++;
                }
            } else if (*used != 0) {
                memcpy(points, others, *used * sizeof(Vec4));
            }
            point = points;
            sprite = sprites;
            for (n = 0; n < *used; n++) {
                point->x += point->w * random[0];
                point->y += 0.22685187f * point->w;
                point->z += point->w * random[1];
                random += 2;
                if (point->y >= lbl_80556DEC) {
                    part = Random01();
                    part *= part * part;
                    point->w = 10.0f * part + 10.0f;
                    sprite->a = 0;
                } else {
                    sprite->a = alpha;
                }
                point++;
                sprite++;
            }
            *before = *places;
            if (*frames == 1) {
                *used = 0;
            }
        }
        used++;
        before++;
        frames++;
        others += self->mBlocks * kBlock;
        places++;
        points += self->mBlocks * kBlock;
        sprites += self->mBlocks * kBlock;
    }
}

static void BubbleStreamsEnd(BubbleStreams* self) {
    self->mPrim = PrimEnd(self->mPrim);
    if (self->mBefore != NULL) {
        GV_FreeMemory(self->mBefore);
    }
    if (self->mUsed != NULL) {
        GV_FreeMemory(self->mUsed);
    }
}

static s32 BubbleStreamsMakePrim(BubbleStreams* self, Prim* prim, Texture* texture, u32 color) {
    Vec4* point;
    Vec4* points;
    Vec4* points1;
    PrimSprite* sprites;
    PrimSprite* sprites1;
    s32 i;
    s32 k;
    PrimSprite* sprite;

    prim->mPriority = -10000;
    PrimSetTexture(prim, texture);
    points = prim->mPoints[0];
    points1 = prim->mPoints[1];
    sprites = prim->mVertices[0];
    sprites1 = prim->mVertices[1];
    for (i = 0; i < self->mCount; i++) {
        point = points;
        for (k = 0; k < self->mBlocks * kBlock; k++) {
            f32 part = Random01();

            point->w = 10.0f * (part * (part * part)) + 10.0f;
            point++;
        }
        memcpy(points1, points, self->mBlocks * (kBlock * sizeof(Vec4)));
        sprite = sprites;
        point = points;
        for (k = 0; k < self->mBlocks * kBlock; k++) {
            sprite->mHeight = sprite->mWidth = point->w;
            sprite->u0 = 0;
            sprite->v0 = 0;
            sprite->u1 = 0x1000;
            sprite->v1 = 0x1000;
            sprite->r = color >> 24;
            sprite->g = (color >> 16) & 0xFF;
            sprite->b = (color >> 8) & 0xFF;
            sprite->a = 0;
            point++;
            sprite++;
        }
        memcpy(sprites1, sprites, self->mBlocks * (kBlock * sizeof(PrimSprite)));
        points += self->mBlocks * kBlock;
        points1 += self->mBlocks * kBlock;
        sprites += self->mBlocks * kBlock;
        sprites1 += self->mBlocks * kBlock;
    }
    return 1;
}

static s32 BubbleStreamsInit(BubbleStreams* self, s32 name, Vec4* places, s16* frames, s32 count, s32 r8) {
    Prim* prim;
    Texture* texture;
    s32 i;
    s16* used;
    Vec4* before;
    Vec4* place;

    self->mName = name;
    self->mCount = count;
    self->mPlaces = places;
    self->mFrames = frames;
    self->mIsHidden = 0;
    if ((self->mBefore = GV_AllocMemory(self->mCount * sizeof(Vec4))) == NULL) {
        return -1;
    }
    MemClear(self->mBefore, self->mCount * sizeof(Vec4));
    if ((self->mUsed = GV_AllocMemory(self->mCount * sizeof(s16))) == NULL) {
        return -1;
    }
    MemClear(self->mUsed, self->mCount * sizeof(s16));
    used = self->mUsed;
    before = self->mBefore;
    place = self->mPlaces;
    for (i = 0; i < self->mCount; i++) {
        *before++ = *place++;
        *used++ = 0;
    }
    prim = self->mPrim = PrimNew(0xA0004, self->mBlocks * self->mCount, kBlock, 0);
    if (prim == NULL) {
        return -1;
    }
    texture = TextureFind(0x36D73B);
    BubbleStreamsMakePrim(self, prim, texture, ColorPack(0x80, 0x7A, 0x80, 0x20));
    prim->mAlpha = 0x48;
    return 0;
}

void* NewBubbleStreams(s32 name, Vec4* places, s16* frames, s32 count, s32 r7, s32 blocks, s32 each) {
    BubbleStreams* self = ActorNew(9, kActorNoLowMemory, sizeof(BubbleStreams), 0);

    if (self != NULL) {
        ActorSetFuncs(self, (ActorFunc)BubbleStreamsUpdate, (ActorFunc)BubbleStreamsEnd);
        self->mActor.mFlags |= 0x80;
        self->mActor.mSibling = NULL;
        self->mActor.mOwner = NULL;
        self->mActor.mChild = NULL;
        self->mActor.mMessage = ActorDefaultMessage;
        self->mBlocks = blocks;
        self->mNew = each;
        if (BubbleStreamsInit(self, name, places, frames, count, r7) < 0) {
            ActorEnd(self);
            return NULL;
        }
    }
    return self;
}
