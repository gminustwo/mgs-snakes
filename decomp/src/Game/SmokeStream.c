#include "Engine/Actor.h"
#include "Engine/NameHash.h"
#include "Engine/Prim.h"
#include "Engine/Texture.h"
#include "Game/SmokeStream.h"
#include "Runtime/String.h"
#include "Sdk/MTX.h"

/* A stream of smoke behind a place that may move: a ring of puffs, the oldest one gives way to the newest. They grow, rise and go with
   the wind. */

enum { kPuffs = 64, kGrows = 360, kFades = 300, kEnds = 420 };

typedef struct SmokeStream {
    Actor mActor;                   /* 0x000 */
    Prim* mPrim;                    /* 0x030 */
    Vec4* mAt;                      /* 0x034 */
    u8 x038_[0x410];
    f32 mSizes[kPuffs];             /* 0x448 */
    f32 mCosines[kPuffs];           /* 0x548 */
    f32 mSines[kPuffs];             /* 0x648 */
    f32 mSize;                      /* 0x748 */
    f32 mPuffSize;                  /* 0x74C  goes up and down around it */
    f32 mRise;                      /* 0x750 */
    f32 mAlpha;                     /* 0x754  1, to 0 at the end */
    u8 x758_[0x10];
    Vec4 mDrift;                    /* 0x768 */
    s32 mNext;                      /* 0x778  the oldest one */
    s32 mGrowTime;                  /* 0x77C  kGrows, not read here */
    s32 mTime;                      /* 0x780 */
} SmokeStream;
CHECK_SIZEOF(SmokeStream, 0x784);
CHECK_OFFSETOF(SmokeStream, mDrift, 0x768);

extern s32 lbl_7F47ED40;            /* the wind is divided by it (a guess) */
extern Vec4 lbl_7F47ED28;           /* the wind (a guess) */

#define PI 3.14159265f
#define PI_GAME 3.1415937f          /* the game has both */
#define COS(x) SinFolded(PI / 2.0f + (x))

static void SmokeStreamUpdate(SmokeStream* self) {
    Vec4 step;
    Vec4 last;
    Vec4 way;
    Vec4 wind;
    s32 count, k, i, newest;
    Vec4* points;
    Vec4* before;
    PrimSprite* sprites;
    s32 age, alpha, buffer;

    self->mPrim->mBuffer ^= 1;
    buffer = self->mPrim->mBuffer;
    points = self->mPrim->mPoints[buffer];
    before = self->mPrim->mPoints[1 - buffer];
    sprites = self->mPrim->mVertices[buffer];
    PSVEC4Scale(&lbl_7F47ED28, &wind, 20.0f / lbl_7F47ED40);
    wind.y = 0.0f;
    self->mDrift.x = 0.98f * self->mDrift.x + 0.02f * wind.x;
    self->mDrift.y = 0.98f * self->mDrift.y + 0.02f * wind.y;
    self->mDrift.z = 0.98f * self->mDrift.z + 0.02f * wind.z;
    newest = self->mNext - 1;
    if (newest < 0) {
        newest = kPuffs - 1;
    }
    for (i = 0; i < kPuffs; i++) {
        age = self->mNext - i;
        if (age < 0) {
            age += kPuffs;
        }
        alpha = 20.0f * self->mAlpha * (kPuffs - age) / 64.0f;
        PSVEC4Scale(&self->mDrift, &step, 0.2f * RandomBothWays() + 1.0f);
        PSVEC4Add(&before[i], &step, &points[i]);
        points[i].y += self->mRise * (3.0f * age / 64.0f + 1.0f);
        sprites[i].a = alpha;
        if (sprites[i].a != 0) {
            f32 size = self->mSizes[i] * (kPuffs - age) / 64.0f + 2.0f * self->mSizes[i] * age / 64.0f;

            sprites[i].mWidth = size * self->mCosines[i];
            sprites[i].mHeight = size * self->mCosines[i];
        } else {
            sprites[i].mWidth = 0;
            sprites[i].mHeight = 0;
        }
        if (i == newest) {
            last = points[i];
        }
    }
    if (self->mTime < kGrows) {
        f32 x = (last.x - self->mAt->x) * (last.x - self->mAt->x);
        f32 y = (last.y - self->mAt->y) * (last.y - self->mAt->y);
        f32 z = (last.z - self->mAt->z) * (last.z - self->mAt->z);
        f32 distance = sqrt(x + y + z);

        count = distance / (self->mSize / 2.0f);
        PSVEC4Subtract(self->mAt, &last, &way);
        PSVEC4Scale(&way, &way, 1.0f / (count + 1));
        self->mPuffSize *= 0.1f * RandomBothWays() + 1.0f;
        if ((u32)Random() % 120 == 0) {
            self->mPuffSize = 1.25 * self->mSize;
        }
        if (self->mPuffSize > 1.25f * self->mSize) {
            self->mPuffSize = 1.25f * self->mSize;
        } else if (self->mPuffSize < 0.8f * self->mSize) {
            self->mPuffSize = 0.8f * self->mSize;
        }
        for (k = 0; k < count + 1; k++) {
            f32 angle;

            points[self->mNext] = last;
            PSVEC4Scale(&way, &step, k + 1);
            PSVEC4Add(&points[self->mNext], &step, &points[self->mNext]);
            points[self->mNext].x += self->mSize / 4.0f * RandomBothWays();
            points[self->mNext].y += self->mSize / 4.0f * RandomBothWays();
            points[self->mNext].z += self->mSize / 4.0f * RandomBothWays();
            self->mSizes[self->mNext] = self->mPuffSize * (0.4f * RandomBothWays() + 1.2f);
            angle = 2.0f * PI_GAME * RandomBothWays();
            self->mCosines[self->mNext] = COS(angle);
            self->mSines[self->mNext] = SinFolded(angle);
            sprites[self->mNext].mWidth = self->mSizes[self->mNext] * self->mCosines[self->mNext];
            sprites[self->mNext].mHeight = self->mSizes[self->mNext] * self->mSines[self->mNext];
            sprites[self->mNext].a = (u32)Random() % 10 + 15;
            sprites[self->mNext].a *= self->mAlpha;
            if (++self->mNext >= kPuffs) {
                self->mNext = 0;
            }
        }
    }
    self->mTime++;
    if (self->mTime >= 120) {
        self->mSize *= 0.995f;
        self->mPuffSize *= 0.995f;
    }
    if (self->mTime >= kFades) {
        self->mAlpha = (kEnds - self->mTime) / 120.0f;
    }
    if (self->mTime >= kEnds) {
        ActorEnd(self);
    }
}

static void SmokeStreamEnd(SmokeStream* self) {
    if (self->mPrim != NULL) {
        self->mPrim = fn_7F1C6BB4(self->mPrim);
    }
}

static s32 SmokeStreamMakePrim(SmokeStream* self, Prim* prim, Texture* texture) {
    s32 i;
    Vec4* point;
    PrimSprite* sprite;

    prim->mPriority = -10000;
    PrimSetTexture(prim, texture);
    prim->mAlpha = 0x44;
    point = prim->mPoints[0];
    sprite = prim->mVertices[0];
    for (i = 0; i < kPuffs; i++) {
        f32 gray, size, angle;

        *point = *self->mAt;
        sprite->u0 = 0;
        sprite->v0 = 0;
        sprite->u1 = 0x1000;
        sprite->v1 = 0x1000;
        gray = 64.0f * (RandomBothWays() + 1.0f);
        sprite->r = gray;
        sprite->g = gray;
        sprite->b = gray;
        sprite->a = 0;
        size = self->mSize * (0.7f * RandomBothWays() + 1.2f);
        angle = 2.0f * PI_GAME * RandomBothWays();
        sprite->mWidth = size * COS(angle);
        sprite->mHeight = size * SinFolded(angle);
        point++;
        sprite++;
    }
    memcpy(prim->mPoints[1], prim->mPoints[0], kPuffs * sizeof(Vec4));
    memcpy(prim->mVertices[1], prim->mVertices[0], kPuffs * sizeof(PrimSprite));
    prim->mFlags |= 0xE000;
    return 1;
}

static s32 SmokeStreamInit(SmokeStream* self, Vec4* at, f32 size) {
    Prim* prim;
    Texture* texture;

    self->mGrowTime = kGrows;
    self->mTime = 0;
    self->mAt = at;
    self->mSize = size;
    self->mPuffSize = size;
    self->mRise = 20.0f * size * (0.2f * RandomBothWays() + 0.8f) / 300.0f;
    self->mNext = 0;
    self->mAlpha = 1.0f;
    self->mDrift = lbl_7F493220;
    prim = self->mPrim = PrimNew(0xA0005, 8, 8, 0);
    if (prim == NULL) {
        return -1;
    }
    texture = TextureFind(NameHash("bombgas6_alp"));
    SmokeStreamMakePrim(self, prim, texture);
    return 0;
}

void* NewSmokeStream(Vec4* at, f32 size) {
    SmokeStream* self = ActorNew(9, kActorNoLowMemory, sizeof(SmokeStream), 0);

    if (self != NULL) {
        ActorSetFuncs(self, (ActorFunc)SmokeStreamUpdate, (ActorFunc)SmokeStreamEnd);
        self->mActor.mFlags |= 0x80;
        self->mActor.mSibling = NULL;
        self->mActor.mOwner = NULL;
        self->mActor.mChild = NULL;
        self->mActor.mMessage = ActorDefaultMessage;
        if (SmokeStreamInit(self, at, size) < 0) {
            ActorEnd(self);
            return NULL;
        }
    }
    return self;
}
