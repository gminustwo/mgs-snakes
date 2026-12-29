#include "Engine/Actor.h"
#include "Engine/Channel.h"
#include "Engine/Memory.h"
#include "Engine/Message.h"
#include "Engine/Prim.h"
#include "Engine/System.h"
#include "Engine/Texture.h"
#include "Engine/Transform.h"
#include "Engine/Vector.h"
#include "Game/LensDrops.h"
#include "Game/Status.h"
#include "Sdk/MTX.h"

/* Up to four drops of steam that show on the picture, one after the other, while the eye is near a jet; at the end they dry. */

#define DROPS 4
#define DEPTH 51.0f                 /* they hang so far in front of the eye */
#define NEAR 3000.0f

typedef struct LensDrops {
    Actor mActor;                   /* 0x00 */
    s32 mName;                      /* 0x30  for messages; nobody sets it */
    u8 x34_[4];
    Prim* mPrim;                    /* 0x38 */
    Vec4 mEnds[2];                  /* 0x3C  of the jet */
    s32 mFrames;                    /* 0x5C */
    s32 mPeriod;                    /* 0x60  from drop to drop, and until one is whole */
    s32 mLeft;                      /* 0x64 */
    s32 mWait;                      /* 0x68 */
    s32 mAges[DROPS];               /* 0x6C */
    s32 mCount;                     /* 0x7C */
    s32 mIsSteady;                  /* 0x80  1: always seen, until a message comes; not used */
    s32 mIsOver;                    /* 0x84 */
} LensDrops;
CHECK_SIZEOF(LensDrops, 0x88);

static LensDrops* sDrops;

static void LensDropsMessages(LensDrops* self) {
    Message* message;
    s32 count;

    count = MessagesFor(self->mName, &message);
    message += count - 1;
    while (--count >= 0) {
        self->mIsOver = 1;
        message--;
    }
}

static void LensDropsUpdate(LensDrops* self) {
    s32 buffer;
    s32 dry;
    s32 i;
    s32 alpha;
    Vec4* point;
    Vec4* pointBefore;
    PrimSprite* drop;
    PrimSprite* dropBefore;
    s32* age;

    if (self->mIsSteady == 1) {
        LensDropsMessages(self);
    }
    if (self->mIsOver != 0) {
        self->mPrim->mHidden |= 0x3000;
        ActorEnd(self);
        return;
    }
    dry = 0;
    PrimUseTexture(self->mPrim, gTextureSet);
    self->mPrim->mBuffer ^= 1;
    buffer = self->mPrim->mBuffer;
    point = self->mPrim->mPoints[buffer];
    pointBefore = self->mPrim->mPoints[1 - buffer];
    drop = self->mPrim->mVertices[buffer];
    dropBefore = self->mPrim->mVertices[1 - buffer];
    age = self->mAges;
    self->mLeft--;
    if (self->mLeft <= 0) {
        self->mLeft = 0;
        for (i = 0; i < self->mCount; i++) {
            alpha = dropBefore->a;
            if (i == gFrames % (self->mCount + 1)) {
                alpha--;
            }
            if (alpha <= 0) {
                alpha = 0;
                dry++;
            }
            drop->a = alpha;
            drop++;
            dropBefore++;
        }
        if (dry >= self->mCount) {
            ActorEnd(self);
        }
    } else {
        for (i = 0; i < self->mCount; i++) {
            *point = *pointBefore;
            drop->mWidth = dropBefore->mWidth;
            drop->mHeight = dropBefore->mHeight;
            drop->a = dropBefore->a;
            if (self->mIsSteady == 1) {
                drop->a = 64;
            } else {
                if (*age < self->mPeriod) {
                    (*age)++;
                }
                drop->a = *age * 64 / self->mPeriod;
            }
            point++;
            pointBefore++;
            drop++;
            dropBefore++;
            age++;
        }
    }
    if (SnakeStatus(3, 0) != 0 || self->mIsSteady == 1) {
        self->mPrim->mHidden &= ~0x3000;
    } else {
        self->mPrim->mHidden |= 0x3000;
        return;
    }
    if (self->mLeft > 0 && self->mLeft > 2 && SnakeStatus(3, 0) != 0) {
        Vec4 way;
        Vec4 eye;
        f32 x, y, ratio;
        f32 first, second;

        eye = gChannels[0].mCamera.mRow[3];
        PSVEC4Subtract(&self->mEnds[0], &eye, &way);
        first = VecLength(&way);
        PSVEC4Subtract(&self->mEnds[1], &eye, &way);
        second = VecLength(&way);
        if (first < second) {
            second = first;
        }
        if (second < NEAR) {
            self->mWait++;
            if (self->mWait >= self->mPeriod) {
                self->mWait = 0;
                if (self->mCount < DROPS) {
                    point = self->mPrim->mPoints[buffer];
                    drop = self->mPrim->mVertices[buffer];
                    point += self->mCount;
                    drop += self->mCount;
                    ratio = 7.0f / 6.0f * gChannels[0].mWidth / gChannels[0].mHeight;
                    x = DEPTH / gChannels[0].mZoom;
                    y = DEPTH / ratio / gChannels[0].mZoom;
                    x *= 1.2f;
                    y *= 1.2f;
                    point->z = -DEPTH;
                    point->x = x * RandomBothWays();
                    point->y = y * RandomBothWays();
                    drop->mWidth = 51;
                    drop->mHeight = 51;
                    drop->a = 0;
                    self->mAges[self->mCount] = 0;
                    self->mCount++;
                }
            }
        }
    }
}

static void LensDropsEnd(LensDrops* self) {
    self->mPrim = fn_7F1C6BB4(self->mPrim);
    sDrops = NULL;
}

static s32 LensDropsMakePrim(LensDrops* self, Prim* prim, void* texture) {
    PrimSprite* drop;
    PrimSprite* drop2;
    s32 i;

    prim->mPriority = 60000;
    PrimSetTexture(prim, texture);
    prim->mAlpha = 0x48;
    drop = prim->mVertices[0];
    drop2 = prim->mVertices[1];
    for (i = 0; i < DROPS; i++) {
        self->mAges[i] = self->mPeriod;
        drop->u0 = drop2->u0 = 0;
        drop->v0 = drop2->v0 = 0;
        drop->u1 = drop2->u1 = 0x1000;
        drop->v1 = drop2->v1 = 0x1000;
        drop->mWidth = drop2->mWidth = 0;
        drop->mHeight = drop2->mHeight = 0;
        drop->r = drop2->r = 128;
        drop->g = drop2->g = 128;
        drop->b = drop2->b = 128;
        drop->a = drop2->a = 64;
        drop++;
        drop2++;
    }
    MemClear(prim->mPoints[0], DROPS * sizeof(Vec4));
    MemClear(prim->mPoints[1], DROPS * sizeof(Vec4));
    return 1;
}

static s32 LensDropsInit(LensDrops* self) {
    Prim* prim;
    void* texture;

    self->mIsOver = 0;
    self->mCount = 0;
    self->mWait = 0;
    texture = TextureFind(0xBAD4EE);
    prim = self->mPrim = PrimNew(kPrimSprites | kPrimInView | kPrimTextured | kPrimBlended, 1, DROPS, 0);
    if (prim == NULL) {
        return -1;
    }
    if (LensDropsMakePrim(self, prim, texture) == 0) {
        return -1;
    }
    prim->mHidden |= 0xE000;        /* only in the first channel */
    return 0;
}

#define PLACE(self)                                         \
    self->mEnds[0].x = 0.0f;                                \
    self->mEnds[0].y = 0.0f;                                \
    self->mEnds[0].z = 0.0f;                                \
    self->mEnds[1].x = 0.0f;                                \
    self->mEnds[1].y = 0.0f;                                \
    self->mEnds[1].z = -length;                             \
    TransformMake(at, angles);                              \
    TransformPoints(self->mEnds, self->mEnds, 2);           \
    self->mFrames = frames;                                 \
    self->mLeft = frames;                                   \
    self->mPeriod = frames / 4;                             \
    if (self->mPeriod <= 0) {                               \
        self->mPeriod = 1;                                  \
    }

void* NewLensDrops(Vec4* at, const Angles* angles, s32 frames, f32 length) {
    LensDrops* self = sDrops;
    s32 i;
    PrimSprite* drop;

    if (self != NULL) {
        PLACE(self);
        drop = self->mPrim->mVertices[0];
        for (i = 0; i < self->mCount; i++) {
            self->mAges[i] = drop->a * self->mPeriod / 64;
            drop++;
        }
        return NULL;
    }
    self = ActorNew(6, kActorNoLowMemory, sizeof(LensDrops), 0);
    if (self != NULL) {
        ActorSetFuncs(self, (ActorFunc)LensDropsUpdate, (ActorFunc)LensDropsEnd);
        self->mActor.mFlags |= 0x80;
        self->mActor.mSibling = NULL;
        self->mActor.mOwner = NULL;
        self->mActor.mChild = NULL;
        self->mActor.mMessage = ActorDefaultMessage;
        PLACE(self);
        if (LensDropsInit(self) < 0) {
            ActorEnd(self);
            return NULL;
        }
    }
    self->mIsSteady = 0;            /* the game's mistake: without memory self is NULL here */
    sDrops = self;
    return self;
}
