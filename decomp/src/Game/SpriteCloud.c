#include "Engine/Actor.h"
#include "Engine/Matrix.h"
#include "Engine/Prim.h"
#include "Engine/Texture.h"
#include "Game/Particles.h"
#include "Game/RayGlow.h"
#include "Runtime/String.h"

/* A cloud of sprites: an actor that moves, turns, colors and draws them, each through the frames of the cloud's kind. */

#define PI 3.1415927f
#define ROOT_2 1.4142135f

enum { kNoMore = 0xFFFF };          /* SpriteFrame.mCell after the last one */

enum {                              /* SpriteKind.mFlags: what the frames change, from one to the next */
    kFrameColor = 1,
    kFrameAlpha = 2,
    kFrameSize = 4
};

typedef struct SpriteFrame {
    u16 mCell;                      /* 0x0  of the texture, row by row */
    s16 mTime;                      /* 0x2  -1: it stays */
    u8 r, g, b, a;                  /* 0x4 */
    f32 mSize;                      /* 0x8 */
} SpriteFrame;
CHECK_SIZEOF(SpriteFrame, 0xC);

typedef struct SpriteKind {
    u16 mFlags;                     /* 0x00 */
    u32 mTexture;                   /* 0x04 */
    u16 mColumns;                   /* 0x08 */
    f32 mCellWidth, mCellHeight;    /* 0x0C  1: the whole texture */
    SpriteFrame* mFrames;           /* 0x14 */
} SpriteKind;
CHECK_SIZEOF(SpriteKind, 0x18);

typedef struct CloudSprite {
    u8 mIsUsed;                     /* 0x00 */
    u8 mIsShown;                    /* 0x01 */
    Vec4 mPlace;                    /* 0x04 */
    Vec4 mSize;                     /* 0x14  only x and y; what is drawn is square, as wide as x */
    Vec4 mGrowth;                   /* 0x24 */
    Vec4 mSpeed;                    /* 0x34 */
    Vec4 mPull;                     /* 0x44 */
    u8 r, g, b;                     /* 0x54 */
    f32 mAlpha;                     /* 0x58  0 to 255; it goes when that falls below 0 */
    f32 mFade;                      /* 0x5C */
    f32 mTurn;                      /* 0x60 */
    f32 mSpin;                      /* 0x64 */
    f32 mTime;                      /* 0x68  of the frame */
    u16 mFrame;                     /* 0x6C */
} CloudSprite;
CHECK_SIZEOF(CloudSprite, 0x70);

typedef struct SpriteCloud {
    Actor mActor;                   /* 0x00 */
    s32 mKind;                      /* 0x30 */
    u16 mCount;                     /* 0x34  room for as many */
    s32 mBlend;                     /* 0x38 */
    f32 mTime;                      /* 0x3C  how many frames an update stands for: only the frames' own time runs by it */
    u8 mFollowsTime;                /* 0x40  or mTime stays 1 */
    CloudSprite* mSprites;          /* 0x44  behind this struct */
    s32* mFree;                     /* 0x48  the numbers of those that went, behind the sprites */
    s32 mFreeCount;                 /* 0x4C */
    s32 mUsed;                      /* 0x50  sprites from here on were never used */
    s32 mPieces;                    /* 0x54 */
    s32 mPoints;                    /* 0x58  all pieces have together */
    Prim* mPrim;                    /* 0x5C */
    Texture* mTexture;              /* 0x60 */
    s32 mMemory;                    /* 0x64  the size of the sprites and the list */
} SpriteCloud;
CHECK_SIZEOF(SpriteCloud, 0x68);

enum { kPiecePoints = 16 };

static s32 SpriteCloudInit(s32 kind, SpriteCloud* self, u16 count, s32 blend, s32 memory);
static void SpriteCloudUpdate(SpriteCloud* self);
static void SpriteCloudEnd(SpriteCloud* self);
static u8 SpriteCloudMakePrim(SpriteCloud* self);
static u8 SpriteCloudReset(SpriteCloud* self);
static u8 SpriteCloudFrame(SpriteCloud* self);
static u8 SpriteCloudDrop(SpriteCloud* self);
static void SpriteCloudDraw(SpriteCloud* self);
static void SpriteReset(CloudSprite* sprite);

void* NewSpriteCloud(s32 kind, u16 count, s32 blend) {
    SpriteCloud* self;
    s32 memory;

    memory = count * sizeof(CloudSprite) + count * sizeof(s32);
    self = ActorNew(6, kActorNoLowMemory, sizeof(SpriteCloud) + memory, 0);
    if (self != NULL) {
        ActorSetFuncs(self, (ActorFunc)SpriteCloudUpdate, (ActorFunc)SpriteCloudEnd);
        self->mActor.mFlags |= 0x80;
        self->mActor.mSibling = NULL;
        self->mActor.mOwner = NULL;
        self->mActor.mChild = NULL;
        self->mActor.mMessage = ActorDefaultMessage;
        if (SpriteCloudInit(kind, self, count, blend, memory) < 0) {
            ActorEnd(self);
            return NULL;
        }
    }
    return self;
}

void SpriteCloudFree(void* cloud) {
    if (cloud != NULL) {
        ActorEnd(cloud);
    }
}

void SpriteCloudPlace(void* cloud, const Matrix* place) {
    MatrixTurned(place, &((SpriteCloud*)cloud)->mPrim->mMatrix);
}

void SpriteCloudClear(void* cloud) {
    SpriteCloud* self = cloud;
    s32 i;

    for (i = 0; i < self->mCount; i++) {
        SpriteCloudRemove(self, i);
    }
}

void SpriteCloudRun(void* cloud, s32 on) {
    ((SpriteCloud*)cloud)->mFollowsTime = on;
}

void SpriteCloudShow(void* cloud, u8 isShown) {
    SpriteCloud* self = cloud;

    if (isShown) {
        self->mPrim->mFlags &= ~0x3000;
    } else {
        self->mPrim->mFlags |= 0x3000;
    }
}

s32 SpriteCloudAdd(void* cloud, const Vec4* at, const Vec4* size, s16 alpha) {
    SpriteCloud* self = cloud;
    s32 number;
    CloudSprite* sprite;

    if (self->mFreeCount == 0) {
        if (self->mUsed >= self->mCount) {
            return -1;
        }
        number = self->mUsed++;
    } else {
        number = self->mFree[self->mFreeCount - 1];
        self->mFreeCount--;
    }
    sprite = &self->mSprites[number];
    SpriteReset(sprite);
    sprite->mIsUsed = 1;
    sprite->mPlace = *at;
    sprite->mSize = *size;
    sprite->mAlpha = alpha;
    return number;
}

s32 SpriteCloudRemove(void* cloud, s32 number) {
    SpriteCloud* self = cloud;

    if (self->mSprites[number].mIsUsed) {
        self->mSprites[number].mIsUsed = 0;
        self->mFree[self->mFreeCount] = number;
        self->mFreeCount++;
        return 1;
    }
    return 0;
}

s32 SpriteCloudMove(void* cloud, s32 number, const Vec4* place) {
    SpriteCloud* self = cloud;

    if (self->mSprites[number].mIsUsed) {
        self->mSprites[number].mPlace = *place;
        return 1;
    }
    return 0;
}

s32 SpriteCloudSetSpeed(void* cloud, s32 number, const Vec4* speed) {
    SpriteCloud* self = cloud;

    if (self->mSprites[number].mIsUsed) {
        self->mSprites[number].mSpeed = *speed;
        return 1;
    }
    return 0;
}

s32 SpriteCloudSetPull(void* cloud, s32 number, const Vec4* pull) {
    SpriteCloud* self = cloud;

    if (self->mSprites[number].mIsUsed) {
        self->mSprites[number].mPull = *pull;
        return 1;
    }
    return 0;
}

s32 SpriteCloudSetSize(void* cloud, s32 number, const Vec4* size) {
    SpriteCloud* self = cloud;

    if (self->mSprites[number].mIsUsed) {
        self->mSprites[number].mSize = *size;
        return 1;
    }
    return 0;
}

s32 SpriteCloudSetColor(void* cloud, s32 number, u8 r, u8 g, u8 b) {
    SpriteCloud* self = cloud;

    if (self->mSprites[number].mIsUsed) {
        self->mSprites[number].r = r;
        self->mSprites[number].g = g;
        self->mSprites[number].b = b;
        return 1;
    }
    return 0;
}

s32 SpriteCloudSetAlpha(void* cloud, s32 number, u8 alpha) {
    SpriteCloud* self = cloud;

    if (self->mSprites[number].mIsUsed) {
        self->mSprites[number].mAlpha = alpha;
        return 1;
    }
    return 0;
}

s32 SpriteCloudSetGrowth(void* cloud, s32 number, const Vec4* growth) {
    SpriteCloud* self = cloud;

    if (self->mSprites[number].mIsUsed) {
        self->mSprites[number].mGrowth = *growth;
        return 1;
    }
    return 0;
}

s32 SpriteCloudSetFade(void* cloud, s32 number, f32 fade) {
    SpriteCloud* self = cloud;

    if (self->mSprites[number].mIsUsed) {
        self->mSprites[number].mFade = fade;
        return 1;
    }
    return 0;
}

s32 SpriteCloudSetTurn(void* cloud, s32 number, f32 turn) {
    SpriteCloud* self = cloud;

    if (self->mSprites[number].mIsUsed) {
        self->mSprites[number].mTurn = turn;
        return 1;
    }
    return 0;
}

s32 SpriteCloudSetSpin(void* cloud, s32 number, f32 spin) {
    SpriteCloud* self = cloud;

    if (self->mSprites[number].mIsUsed) {
        self->mSprites[number].mSpin = spin;
        return 1;
    }
    return 0;
}

u8 SpriteCloudHas(void* cloud, s32 number) {
    return ((SpriteCloud*)cloud)->mSprites[number].mIsUsed;
}

static s32 SpriteCloudInit(s32 kind, SpriteCloud* self, u16 count, s32 blend, s32 memory) {
    self->mKind = kind;
    self->mCount = count;
    self->mBlend = blend;
    self->mTime = 1.0f;
    self->mFollowsTime = 0;
    self->mSprites = NULL;
    self->mFreeCount = 0;
    self->mUsed = 0;
    self->mPieces = (u32)(self->mCount + kPiecePoints - 1) / kPiecePoints;
    self->mPoints = self->mPieces * kPiecePoints;
    self->mPrim = NULL;
    self->mTexture = NULL;
    self->mMemory = memory;
    self->mSprites = (CloudSprite*)((u8*)self + sizeof(SpriteCloud));
    self->mFree = (s32*)((u8*)self + self->mCount * sizeof(CloudSprite) + sizeof(SpriteCloud));
    if (!SpriteCloudMakePrim(self)) {
        return -1;
    }
    SpriteCloudReset(self);
    return 0;
}

static void SpriteCloudUpdate(SpriteCloud* self) {
    SpriteCloudFrame(self);
}

static void SpriteCloudEnd(SpriteCloud* self) {
    SpriteCloudDrop(self);
}

static SpriteFrame sFrames0[4] = {{0, 5, 255, 255, 255, 0, 1.0f}, {0, 25, 255, 255, 255, 255, 1.0f}, {0, 0, 255, 255, 255, 0, 1.0f}, {kNoMore}};
static SpriteFrame sFrames1[4] = {{0, 4, 255, 255, 255, 0, 1.0f}, {0, 22, 255, 255, 255, 255, 1.0f}, {0, 0, 255, 255, 255, 0, 1.0f}, {kNoMore}};
static SpriteFrame sFrames2[4] = {{0, 4, 255, 255, 255, 0, 1.0f}, {0, 22, 255, 255, 255, 255, 1.0f}, {0, 0, 255, 255, 255, 0, 1.0f}, {kNoMore}};
static SpriteFrame sFrames3[4] = {{0, 4, 255, 255, 255, 0, 1.0f}, {0, 22, 255, 255, 255, 255, 1.0f}, {0, 0, 255, 255, 255, 0, 1.0f}, {kNoMore}};
static SpriteFrame sFrames4[3] = {{0, 6, 255, 255, 255, 0, 1.0f}, {0, 300, 255, 255, 255, 255, 1.0f}, {kNoMore}};
static SpriteFrame sFrames5[3] = {{0, 6, 255, 255, 255, 0, 1.0f}, {0, -1, 255, 255, 255, 255, 1.0f}, {kNoMore}};
static SpriteFrame sFrames6[4] = {{0, 6, 255, 255, 255, 0, 1.0f}, {0, 90, 255, 255, 255, 255, 1.0f}, {0, 0, 255, 255, 255, 0, 1.0f}, {kNoMore}};
static SpriteFrame sFrames7[4] = {{0, 15, 255, 255, 255, 0, 0.0f}, {0, 15, 255, 255, 255, 255, 1.0f}, {0, 0, 255, 255, 255, 0, 0.0f}, {kNoMore}};
static SpriteFrame sFrames8[4] = {{0, 3, 255, 255, 255, 0, 1.0f}, {0, 25, 255, 255, 255, 255, 1.0f}, {0, 0, 255, 255, 255, 0, 1.0f}, {kNoMore}};
static SpriteFrame sFrames9[4] = {{0, 10, 255, 255, 255, 0, 1.0f}, {0, 55, 255, 255, 255, 255, 1.0f}, {0, 0, 255, 255, 255, 0, 1.0f}, {kNoMore}};
static SpriteFrame sFrames10[4] = {{0, 10, 255, 255, 255, 0, 1.0f}, {0, 65, 255, 255, 255, 255, 1.0f}, {0, 0, 255, 255, 255, 0, 1.0f}, {kNoMore}};
static SpriteFrame sFrames11[2] = {{0, 2, 255, 255, 255, 255, 1.0f}, {kNoMore}};
static SpriteFrame sFrames12[2] = {{0, -1, 255, 255, 255, 255, 1.0f}, {kNoMore}};
static SpriteFrame sFrames13[4] = {{0, 3, 255, 255, 255, 0, 1.0f}, {0, 15, 255, 255, 255, 255, 1.0f}, {0, 0, 255, 255, 255, 0, 1.0f}, {kNoMore}};
static SpriteFrame sFrames14[3] = {{0, 6, 255, 255, 255, 0, 1.0f}, {0, 300, 255, 255, 255, 255, 1.0f}, {kNoMore}};
static SpriteFrame sFrames15[4] = {{0, 3, 255, 255, 255, 0, 1.0f}, {0, 17, 255, 255, 255, 255, 1.0f}, {0, 0, 255, 255, 255, 0, 1.0f}, {kNoMore}};
static SpriteFrame sFrames16[3] = {{0, 4, 255, 255, 255, 0, 1.0f}, {0, -1, 255, 255, 255, 255, 1.0f}, {kNoMore}};
static SpriteFrame sFrames17[2] = {{0, -1, 255, 255, 255, 255, 1.0f}, {kNoMore}};
static SpriteFrame sFrames18[2] = {{0, -1, 255, 255, 255, 255, 1.0f}, {kNoMore}};

static SpriteKind sKinds[19] = {
    {kFrameAlpha, 0xAA773D, 1, 1.0f, 1.0f, sFrames0},
    {kFrameColor | kFrameAlpha, 0x33A4E9, 1, 1.0f, 1.0f, sFrames1},
    {kFrameColor | kFrameAlpha, 0x33D5C6, 1, 1.0f, 1.0f, sFrames2},
    {kFrameColor | kFrameAlpha, 0x33D5C6, 1, 1.0f, 1.0f, sFrames3},
    {kFrameAlpha, 0x9695E3, 1, 1.0f, 1.0f, sFrames4},
    {kFrameAlpha, 0x9695E3, 1, 1.0f, 1.0f, sFrames5},
    {kFrameAlpha, 0xAA773D, 1, 1.0f, 1.0f, sFrames6},
    {kFrameSize, 0xA80643, 1, 1.0f, 1.0f, sFrames7},
    {kFrameAlpha, 0x607FDA, 1, 1.0f, 1.0f, sFrames8},
    {kFrameAlpha, 0xDCEAD2, 1, 1.0f, 1.0f, sFrames9},
    {kFrameAlpha, 0xEEEF64, 1, 1.0f, 1.0f, sFrames10},
    {kFrameAlpha | kFrameSize, 0xA80643, 1, 1.0f, 1.0f, sFrames11},
    {kFrameAlpha, 0xA80643, 1, 1.0f, 1.0f, sFrames12},
    {kFrameAlpha, 0x33D5C6, 1, 1.0f, 1.0f, sFrames13},
    {kFrameAlpha, 0xEEEF64, 1, 1.0f, 1.0f, sFrames14},
    {kFrameAlpha, 0x133522, 1, 1.0f, 1.0f, sFrames15},
    {kFrameAlpha, 0xEEEF64, 1, 1.0f, 1.0f, sFrames16},
    {kFrameAlpha, 0xA80643, 1, 1.0f, 1.0f, sFrames17},
    {kFrameAlpha, 0xA80643, 1, 1.0f, 1.0f, sFrames18}
};

static u8 SpriteCloudMakePrim(SpriteCloud* self) {
    PrimSprite* vertex;
    s32 i;
    u32 left;

    self->mPrim = PrimNew(kPrimTextured | kPrimBlended | kPrimNoCull | kPrimSpritesTurned, self->mPieces, kPiecePoints, 0);
    if (self->mPrim == NULL) {
        return 0;
    }
    self->mTexture = TextureFind(sKinds[self->mKind].mTexture);
    self->mPrim->mPriority = 0;
    PrimSetTexture(self->mPrim, self->mTexture);
    self->mPrim->mAlpha = BlendMode(self->mBlend);
    self->mPrim->mFlags &= ~0x3000;
    vertex = self->mPrim->mVertices[0];
    memset(self->mPrim->mPoints[0], 0, self->mPoints * sizeof(Vec4));
    memset(self->mPrim->mPoints[1], 0, self->mPoints * sizeof(Vec4));
    for (i = 0; i < self->mCount; i++) {
        vertex->mWidth = 0;
        vertex->mHeight = 0;
        vertex->u0 = 0;
        vertex->v0 = 0;
        vertex->u1 = (s32)(4096.0f * sKinds[self->mKind].mCellWidth);
        vertex->v1 = (s32)(4096.0f * sKinds[self->mKind].mCellHeight);
        vertex->r = 128;
        vertex->g = 128;
        vertex->b = 128;
        vertex->a = 0;
        vertex++;
    }
    memcpy(self->mPrim->mVertices[1], self->mPrim->mVertices[0], self->mCount * sizeof(PrimSprite));
    left = (self->mPoints - self->mCount) * sizeof(PrimSprite);
    memset((PrimSprite*)self->mPrim->mVertices[0] + self->mCount, 0, left);
    memset((PrimSprite*)self->mPrim->mVertices[1] + self->mCount, 0, left);
    self->mPrim->mFlags |= 0xE000;
    return 1;
}

static u8 SpriteCloudReset(SpriteCloud* self) {
    s32 i;

    for (i = 0; i < self->mCount; i++) {
        SpriteReset(&self->mSprites[i]);
    }
    return 1;
}

static u8 SpriteCloudFrame(SpriteCloud* self) {
    if (self->mFollowsTime) {
        self->mTime = FrameTime();
    }
    SpriteCloudDraw(self);
    return 1;
}

static u8 SpriteCloudDrop(SpriteCloud* self) {
    self->mPrim = fn_7F1C6BB4(self->mPrim);
    return 1;
}

static void SpriteCloudDraw(SpriteCloud* self) {
    SpriteKind* kind;
    SpriteFrame* frame;
    SpriteFrame* next;
    CloudSprite* sprite;
    Vec4* point;
    PrimSprite* vertex;
    s32 filled;
    s32 i;
    u8 r, g, b, a;
    s32 width, height;
    s32 left;
    f32 radius, part;
    f32 u0, v0, u1, v1;
    Vec4 middle;

    self->mPrim->mBuffer ^= 1;
    point = self->mPrim->mPoints[self->mPrim->mBuffer];
    vertex = self->mPrim->mVertices[self->mPrim->mBuffer];
    kind = &sKinds[self->mKind];
    middle = lbl_7F493220;
    sprite = self->mSprites;
    filled = 0;
    for (i = 0; i < self->mCount; i++) {
        if (sprite->mIsUsed) {
            s32 column, row;

            frame = &kind->mFrames[sprite->mFrame];
            next = &kind->mFrames[sprite->mFrame + 1];
            sprite->mTurn = TurnWithin(sprite->mTurn + sprite->mSpin);
            if (!(kind->mFlags & kFrameSize)) {
                radius = ROOT_2 * (0.5f * sprite->mSize.x);
            } else if (next->mCell != kNoMore) {
                part = sprite->mTime / (f32)frame->mTime;
                radius = ROOT_2 * (0.5f * sprite->mSize.x) * (part * (next->mSize - frame->mSize) + frame->mSize);
            } else {
                radius = ROOT_2 * (0.5f * sprite->mSize.x) * frame->mSize;
            }
            width = radius * cosf(sprite->mTurn);
            height = radius * sinf(sprite->mTurn);
            sprite->mPlace.x += sprite->mSpeed.x;
            sprite->mPlace.y += sprite->mSpeed.y;
            sprite->mPlace.z += sprite->mSpeed.z;
            sprite->mSpeed.x += sprite->mPull.x;
            sprite->mSpeed.y += sprite->mPull.y;
            sprite->mSpeed.z += sprite->mPull.z;
            sprite->mAlpha += sprite->mFade;
            if (sprite->mAlpha < 0.0f) {
                sprite->mAlpha = 0.0f;
                SpriteCloudRemove(self, i);
                sprite++;
                continue;
            } else if (sprite->mAlpha > 255.0f) {
                sprite->mAlpha = 255.0f;
            }
            sprite->mSize.x += sprite->mGrowth.x;
            sprite->mSize.y += sprite->mGrowth.y;
            if (!(kind->mFlags & kFrameColor)) {
                r = sprite->r;
                g = sprite->g;
                b = sprite->b;
            } else if (next->mCell != kNoMore) {
                part = sprite->mTime / (f32)frame->mTime;
                r = sprite->r * (s32)(part * ((f32)next->r - (f32)frame->r) + (f32)frame->r) / 255;
                g = sprite->g * (s32)(part * ((f32)next->g - (f32)frame->g) + (f32)frame->g) / 255;
                b = sprite->b * (s32)(part * ((f32)next->b - (f32)frame->b) + (f32)frame->b) / 255;
            } else {
                r = sprite->r * frame->r / 255;
                g = sprite->g * frame->g / 255;
                b = sprite->b * frame->b / 255;
            }
            if (!(kind->mFlags & kFrameAlpha)) {
                a = sprite->mAlpha;
            } else if (next->mCell != kNoMore) {
                part = sprite->mTime / (f32)frame->mTime;
                a = (s32)sprite->mAlpha * (s32)(part * ((f32)next->a - (f32)frame->a) + (f32)frame->a) / 255;
            } else {
                a = (s32)sprite->mAlpha * frame->a / 255;
            }
            row = frame->mCell / kind->mColumns;
            column = frame->mCell % kind->mColumns;
            u0 = kind->mCellWidth * column;
            v0 = kind->mCellHeight * row;
            u1 = u0 + kind->mCellWidth;
            v1 = v0 + kind->mCellHeight;
            if (frame->mTime != -1) {
                sprite->mTime += self->mTime;
                if ((s32)sprite->mTime >= frame->mTime) {
                    sprite->mTime = 0.0f;
                    sprite->mFrame++;
                    if (kind->mFrames[sprite->mFrame].mCell == kNoMore) {
                        SpriteCloudRemove(self, i);
                    }
                }
            }
            if (sprite->mIsShown) {
                point->x = sprite->mPlace.x;
                point->y = sprite->mPlace.y;
                point->z = sprite->mPlace.z;
                middle.x += point->x;
                middle.y += point->y;
                middle.z += point->z;
                vertex->r = r;
                vertex->g = g;
                vertex->b = b;
                vertex->a = a;
                vertex->mWidth = width;
                vertex->mHeight = height;
                vertex->u0 = 4096.0f * u0;
                vertex->v0 = 4096.0f * v0;
                vertex->u1 = 4096.0f * u1;
                vertex->v1 = 4096.0f * v1;
                point++;
                vertex++;
                filled++;
            }
        }
        sprite++;
    }
    left = self->mPieces * kPiecePoints - filled;
    if (filled > 0) {
        middle.x /= (f32)filled;
        middle.y /= (f32)filled;
        middle.z /= (f32)filled;
    }
    memset(vertex, 0, left * sizeof(PrimSprite));
    for (i = 0; i < left; i++) {
        *point++ = middle;
    }
}

static void SpriteReset(CloudSprite* sprite) {
    sprite->mIsUsed = 0;
    sprite->mIsShown = 1;
    sprite->mPlace = lbl_7F493220;
    sprite->mSize = lbl_7F493220;
    sprite->mGrowth = lbl_7F493220;
    sprite->mSpeed = lbl_7F493220;
    sprite->mPull = lbl_7F493220;
    sprite->mAlpha = 255.0f;
    sprite->r = 255;
    sprite->g = 255;
    sprite->b = 255;
    sprite->mFade = 0.0f;
    sprite->mTurn = 0.0f;
    sprite->mSpin = 0.0f;
    sprite->mTime = 0.0f;
    sprite->mFrame = 0;
}
