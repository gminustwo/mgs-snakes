#include "Engine/Actor.h"
#include "Engine/Matrix.h"
#include "Engine/Memory.h"
#include "Engine/Scratchpad.h"
#include "Engine/System.h"
#include "Engine/Transform.h"
#include "Game/SceneTasks.h"

/* A source of turning, fading sprites in a cutscene: they start anywhere in a box, fly off within an angle around its z, fall and grow. The
   sprites live in one list, the free ones in another. */

#define PI 3.1415937f

typedef struct Spark {
    Vec4 mPlace;                    /* 0x00 */
    Vec4 mSpeed;                    /* 0x10 */
    s16 mTurn;                      /* 0x20 */
    s16 mSpin;                      /* 0x22  0 */
    s16 mLife;                      /* 0x24  300 a second */
    s16 mColor;                     /* 0x26  which of the source's 16 */
    f32 mSize;                      /* 0x28 */
    f32 mGrowth;                    /* 0x2C */
    struct Spark* mNext;            /* 0x30 */
} Spark;
CHECK_SIZEOF(Spark, 0x34);

typedef struct SceneSparkle {
    Actor mActor;                   /* 0x00 */
    Matrix mMatrix;                 /* 0x30 */
    Prim* mPrim;                    /* 0x70 */
    Spark* mSparks;                 /* 0x74  the memory of all */
    Spark* mFirst;                  /* 0x78  those that fly */
    Spark* mFree;                   /* 0x7C */
    u32 mColors[16];                /* 0x80 */
    f32 mAlpha;                     /* 0xC0  not used after it is set */
    f32 mFall;                      /* 0xC4 */
    f32 mSizeX, mSizeY, mSizeZ;     /* 0xC8  half of the box */
    s16 mTime;                      /* 0xD4  it makes new ones until that is below 0 */
    s16 mPieces;                    /* 0xD6 */
    s16 mBlend;                     /* 0xD8 */
    s16 mPerPiece;                  /* 0xDA */
    s16 mAngle;                     /* 0xDC */
    s16 mRate;                      /* 0xDE  new ones in each frame */
    s16 mLifeLeast, mLifeMost;      /* 0xE0 */
    f32 mSpeedLeast, mSpeedMost;    /* 0xE4 */
    f32 mSizeLeast, mSizeMost;      /* 0xEC */
    f32 mGrowthLeast, mGrowthMost;  /* 0xF4 */
} SceneSparkle;
CHECK_SIZEOF(SceneSparkle, 0xFC);

static void SparklesMove(SceneSparkle* self) {
    Spark* spark = self->mFirst;
    Spark* before = NULL;
    s32 count = 0;
    PrimSprite* sprite = NULL;
    Vec4* point = NULL;
    Spark* next;
    f32 alpha = 255.0f;

    if (spark != NULL) {
        self->mPrim->mBuffer ^= 1;
        point = self->mPrim->mPoints[self->mPrim->mBuffer];
        sprite = self->mPrim->mVertices[self->mPrim->mBuffer];
    }
    while (spark != NULL) {
        u32 color = self->mColors[spark->mColor];
        f32 angle = PI * spark->mTurn / 2048.0f - PI;

        next = spark->mNext;
        self->mPrim->mFlags &= ~0x3000;
        spark->mPlace.x += spark->mSpeed.x * lbl_7F47E5D0;
        spark->mPlace.y += spark->mSpeed.y * lbl_7F47E5D0;
        spark->mPlace.z += spark->mSpeed.z * lbl_7F47E5D0;
        spark->mSpeed.y += self->mFall * lbl_7F47E5D0;
        spark->mTurn += spark->mSpin * lbl_7F47E5D0;
        spark->mTurn = (s16)((u16)spark->mTurn << 4) >> 4;
        spark->mSize += spark->mGrowth * lbl_7F47E5D0;
        *point = spark->mPlace;
        sprite->r = color;
        sprite->g = color >> 8;
        sprite->b = color >> 16;
        sprite->a = (s32)alpha;
        sprite->mWidth = spark->mSize * cosf(angle);
        sprite->mHeight = spark->mSize * sinf(angle);
        spark->mLife -= 5.0f * lbl_7F47E5D0;
        if (spark->mLife < 0) {
            if (before != NULL) {
                before->mNext = next;
            } else {
                self->mFirst = spark->mNext;
            }
            spark->mNext = self->mFree;
            self->mFree = spark;
        } else {
            before = spark;
        }
        spark = next;
        point++;
        sprite++;
        count++;
    }
    if (count != 0) {
        for (; count < self->mPieces * self->mPerPiece; count++) {
            sprite->r = 0;
            sprite->g = 0;
            sprite->b = 0;
            sprite->a = 0;
            sprite->mWidth = 0;
            sprite->mHeight = 0;
            sprite++;
        }
        self->mPrim->mFlags &= ~0x1000;
    } else {
        self->mPrim->mFlags |= 0x1000;
    }
}

static void SparklesMake(SceneSparkle* self) {
    s32 i;

    for (i = 0; i < self->mRate; i++) {
        Vec4 at;
        Angles angles = {0, 0, 0, 0};
        Spark* spark = self->mFree;
        s16 least;

        if (spark == NULL) {
            break;
        }
        self->mFree = spark->mNext;
        spark->mNext = self->mFirst;
        self->mFirst = spark;
        TransformSet(&self->mMatrix);
        at.x = self->mSizeX * RandomBothWays();
        at.y = self->mSizeY * RandomBothWays();
        at.z = self->mSizeZ * RandomBothWays();
        at.w = 1.0f;
        TransformPoints(&at, &spark->mPlace, 1);
        at.x = 0.0f;
        at.y = 0.0f;
        at.z = self->mSpeedLeast + (self->mSpeedMost - self->mSpeedLeast) * Random01();
        at.w = 0.0f;
        angles.x = self->mAngle * RandomBothWays();
        angles.y = self->mAngle * RandomBothWays();
        TransformTurn(&angles);
        TransformDirections(&at, &spark->mSpeed, 1);
        spark->mTurn = (u32)Random() >> 8 & 0xFFF;
        spark->mSpin = 0;
        spark->mColor = (u32)Random() >> 12 & 0xF;
        least = self->mLifeLeast;
        spark->mLife = least + (self->mLifeMost - least) * Random01();
        spark->mSize = self->mSizeLeast + (self->mSizeMost - self->mSizeLeast) * Random01();
        spark->mGrowth = self->mGrowthLeast + (self->mGrowthMost - self->mGrowthLeast) * Random01();
    }
}

static void SceneSparkleUpdate(SceneSparkle* self) {
    Matrix toScreen;

    if (self->mTime < 0) {
        self->mTime = -1;
    } else {
        SparklesMake(self);
    }
    self->mTime -= 5;
    /* its results are used by nobody */
    PSMTX44Concat(&gChannels[0].mView, &gChannels[0].mProjection, &toScreen);
    TransformSet(&toScreen);
    TransformPoints((Vec4*)gScratchpad, (Vec4*)&gScratchpad[0x1000], self->mPerPiece * self->mPieces);
    SparklesMove(self);
}

static void SceneSparkleEnd(SceneSparkle* self) {
    if (self->mPrim != NULL) {
        PrimDelete(self->mPrim);
    }
    if (self->mSparks != NULL) {
        MemoryFreeLater(self->mSparks);
    }
}

static void SparksChain(Spark* spark, s32 count) {
    s32 i;

    for (i = 0; i < count - 1; i++) {
        spark->mNext = spark + 1;
        spark++;
    }
    spark->mNext = NULL;
}

static void SparklesClear(Prim* prim, void* texture, s32 count) {
    Vec4* points0 = prim->mPoints[0];
    Vec4* points1 = prim->mPoints[1];
    PrimSprite* sprites0 = prim->mVertices[0];
    PrimSprite* sprites1 = prim->mVertices[1];
    s32 i;

    for (i = 0; i < count; i++) {
        *points0++ = lbl_7F493220;
        *points1++ = lbl_7F493220;
        sprites0->r = sprites1->r = 0;
        sprites0->g = sprites1->g = 0;
        sprites0->b = sprites1->b = 0;
        sprites0->a = sprites1->a = 255;
        sprites0->u0 = sprites1->v0 = 0;
        sprites0->v0 = sprites1->v0 = 0;
        sprites0->u1 = sprites1->v1 = 0x1000;
        sprites0->v1 = sprites1->v1 = 0x1000;
        sprites0->mWidth = sprites1->mWidth = 0;
        sprites0->mHeight = sprites1->mHeight = 0;
        sprites0++;
        sprites1++;
    }
}

#define CLAMP(x)            \
    if (x > 255) {          \
        x = 255;            \
    } else if (x < 0) {     \
        x = 0;              \
    }

static s32 SceneSparkleInit(SceneSparkle* self, u32 color, s32 r5, s32 blend) {
    s32 blends[3] = {0x48, 0x42, 0x44};
    s32 i, r, g;
    void* texture;
    s32 b;
    Prim* prim;

    if (self->mPieces * self->mPerPiece < 2) {
        return -1;
    }
    self->mSparks = GV_AllocMemory(self->mPerPiece * (self->mPieces * sizeof(Spark)));
    if (self->mSparks == NULL) {
        return -1;
    }
    SparksChain(self->mSparks, self->mPieces * self->mPerPiece);
    self->mFirst = NULL;
    self->mFree = self->mSparks;
    texture = TextureFind(0xBAD4EE);
    if (texture == NULL) {
        return -1;
    }
    prim = self->mPrim = PrimNew(0xA0005, self->mPieces, self->mPerPiece, 0);
    if (prim == NULL) {
        return -1;
    }
    prim->mFlags |= 0xE000;
    PrimSetTexture(prim, texture);
    prim->mAlpha = blends[blend & 0xF];
    SparklesClear(prim, texture, self->mPieces * self->mPerPiece);
    r = color & 0xFF;
    g = color >> 8 & 0xFF;
    b = color >> 16 & 0xFF;
    for (i = 0; i < 16; i++) {
        s32 r2, g2, b2, more;

        more = ((u32)Random() >> 12) % 65 - 32;
        r2 = r + more;
        g2 = g + more;
        b2 = b + more;

        CLAMP(r2);
        CLAMP(g2);
        CLAMP(b2);
        self->mColors[i] = (b2 & 0xFF) << 16 | (g2 & 0xFF) << 8 | (r2 & 0xFF);
    }
    return 0;
}

/* 0: the message again, how many each frame, for how long, an angle in degrees, the life from, to, 100 times the speed from, to */
static s32 SceneSparkleMessage(SceneSparkle* self, s32 message, s32 value) {
    s32* words = (s32*)value;

    switch (message) {
    case 0:
        self->mRate = words[1];
        self->mTime = words[2];
        self->mAngle = 2048.0f * words[3] / 180.0f;
        self->mLifeLeast = words[4];
        self->mLifeMost = words[5];
        self->mSpeedLeast = words[6] / 100.0f;
        self->mSpeedMost = words[7] / 100.0f;
        if (self->mTime <= 0) {
            self->mTime = 1;
        }
        break;
    case 0x8000:
        self->mMatrix = *(Matrix*)value;
        break;
    default:
        return ActorDefaultMessage(self, message, value);
    }
    return 0;
}

void* NewSceneSparkle(const Matrix* at, s32 count, u32 color, f32 width, f32 height, f32 depth, f32 sizeLeast, f32 sizeMost,
                      f32 growthLeast, f32 growthMost, s32 blend, f32 fall, s32 r7) {
    SceneSparkle* self = ActorNew(9, 0x2000, sizeof(SceneSparkle), 0);

    if (self != NULL) {
        ActorSetFuncs(self, (ActorFunc)SceneSparkleUpdate, (ActorFunc)SceneSparkleEnd);
        self->mActor.mFlags |= 0x80;
        self->mActor.mSibling = NULL;
        self->mActor.mOwner = NULL;
        self->mActor.mChild = NULL;
        self->mActor.mMessage = ActorDefaultMessage;
        self->mSparks = NULL;
        self->mPrim = NULL;
        self->mMatrix = *at;
        self->mSizeX = 0.5f * width;
        self->mSizeY = 0.5f * height;
        self->mSizeZ = 0.5f * depth;
        self->mPieces = (count + 15) / 16;
        self->mPerPiece = 16;
        self->mBlend = blend;
        self->mTime = -1;
        self->mSizeLeast = sizeLeast;
        self->mSizeMost = sizeMost;
        self->mGrowthLeast = growthLeast;
        self->mGrowthMost = growthMost;
        self->mFall = fall;
        self->mAlpha = (s32)(color >> 24);
        if (SceneSparkleInit(self, color, r7, blend) < 0) {
            ActorEnd(self);
            return NULL;
        }
        ActorSetMessage(self, (ActorMessageFunc)SceneSparkleMessage);
    }
    return self;
}
