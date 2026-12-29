#include "Engine/Actor.h"
#include "Engine/Channel.h"
#include "Engine/NameHash.h"
#include "Engine/Prim.h"
#include "Engine/Texture.h"
#include "Engine/Transform.h"
#include "Game/SmokeColumn.h"
#include "Game/SmokePlume.h"
#include "Runtime/String.h"
#include "Sdk/MTX.h"

/* Smoke that rises from a place and goes with the wind: 36 puffs in a ring. Whenever the newest one is far enough away, new ones fill the way
 * back to the place. */

enum { kPuffs = 36 };

typedef struct SmokeColumn {
    Actor mActor;                   /* 0x000 */
    Prim* mPrim;                    /* 0x030 */
    Vec4* mPlace;                   /* 0x034  where it comes from: mFrom */
    Vec4 mFrom;                     /* 0x038 */
    Vec4 mWays[kPuffs];             /* 0x048 */
    f32 mSizes[kPuffs];             /* 0x288 */
    f32 mCosines[kPuffs];           /* 0x318  how it is turned: its width and height */
    f32 mSines[kPuffs];             /* 0x3A8 */
    f32 mSize;                      /* 0x438 */
    f32 mSizeNow;                   /* 0x43C  changes by chance, 0.85 to 1.25 times mSize */
    f32 mRise;                      /* 0x440  per frame */
    Vec4 mWind;                     /* 0x444 */
    s32 mNext;                      /* 0x454  the oldest puff */
    s32 mFrames;                    /* 0x458  how long it lasts */
    s32 mTime;                      /* 0x45C */
    s32 mAlpha;                     /* 0x460 */
} SmokeColumn;
CHECK_SIZEOF(SmokeColumn, 0x464);

#define PI 3.1415927f
#define PI_GAME 3.1415937f          /* the game has both */

static void SmokeColumnMove(SmokeColumn* self) {
    Vec4 way;
    f32 z;
    s32 buffer, count;
    f32 angle;
    s32 k, alpha, i, age;
    f32 y, xx;
    s32 newest;
    f32 distance, zz;
    Vec4 last;
    Vec4* point;
    f32 x;
    Vec4 step;
    f32 yy;
    Vec4 wind;
    f32 size;
    Vec4* before;
    PrimSprite* sprite;

    self->mPrim->mBuffer ^= 1;
    buffer = self->mPrim->mBuffer;
    point = self->mPrim->mPoints[buffer];
    before = self->mPrim->mPoints[1 - buffer];
    sprite = self->mPrim->mVertices[buffer];
    PSVEC4Scale(&lbl_7F47ED28, &wind, 20.0f / lbl_7F47ED40);
    wind.y = 0.0f;
    self->mWind.x = 0.98f * self->mWind.x + 0.02f * wind.x;
    self->mWind.y = 0.98f * self->mWind.y + 0.02f * wind.y;
    self->mWind.z = 0.98f * self->mWind.z + 0.02f * wind.z;
    newest = self->mNext - 1;
    if (newest < 0) {
        newest = kPuffs - 1;
    }
    for (i = 0; i < kPuffs; i++) {
        age = self->mNext - 1 - i;
        if (age < 0) {
            age += kPuffs;
        }
        if (age < 12) {
            alpha = self->mAlpha * age / 12;
        } else {
            alpha = self->mAlpha * (kPuffs - age) / kPuffs;
        }
        PSVEC4Scale(&self->mWind, &way, 0.2f * RandomBothWays() + 1.0f);
        PSVEC4Add(&before[i], &way, &point[i]);
        PSVEC4Add(&point[i], &self->mWays[i], &point[i]);
        self->mWays[i].x *= 0.98f;
        self->mWays[i].z *= 0.98f;
        sprite[i].a = alpha;
        if (sprite[i].a != 0) {
            size = self->mSizes[i] * (kPuffs - age) / 36.0f + 2.0f * self->mSizes[i] * age / 36.0f;
            sprite[i].mWidth = size * self->mCosines[i];
            sprite[i].mHeight = size * self->mSines[i];
        } else {
            sprite[i].mWidth = 0;
            sprite[i].mHeight = 0;
        }
        if (i == newest) {
            last = point[i];
        }
    }
    x = last.x - self->mPlace->x;
    y = last.y - self->mPlace->y;
    z = last.z - self->mPlace->z;
    xx = x * x;
    yy = y * y;
    zz = z * z;
    distance = sqrt(xx + yy + zz);
    count = distance / (self->mSize / 3.0f);
    if (count != 0) {
        PSVEC4Subtract(self->mPlace, &last, &step);
        PSVEC4Scale(&step, &step, 1.0f / count);
        self->mSizeNow *= 0.05f * RandomBothWays() + 1.0f;
        if ((u32)Random() % 120 == 0) {
            self->mSizeNow = 1.25f * self->mSize;
        }
        if (self->mSizeNow > 1.25f * self->mSize) {
            self->mSizeNow = 1.25f * self->mSize;
        } else if (self->mSizeNow < 0.85f * self->mSize) {
            self->mSizeNow = 0.85f * self->mSize;
        }
        for (k = 0; k < count; k++) {
            point[self->mNext] = last;
            PSVEC4Scale(&step, &way, k + 1);
            PSVEC4Add(&point[self->mNext], &way, &point[self->mNext]);
            point[self->mNext].x += self->mSize / 4.0f * RandomBothWays();
            point[self->mNext].y += self->mSize / 4.0f * RandomBothWays();
            point[self->mNext].z += self->mSize / 4.0f * RandomBothWays();
            self->mSizes[self->mNext] = self->mSizeNow * (0.2f * RandomBothWays() + 1.0f);
            angle = 2.0f * PI_GAME * RandomBothWays();
            self->mCosines[self->mNext] = SinFolded(PI / 2.0f + angle);
            self->mSines[self->mNext] = SinFolded(angle);
            sprite[self->mNext].mWidth = self->mSizes[self->mNext] * self->mCosines[self->mNext];
            sprite[self->mNext].mHeight = self->mSizes[self->mNext] * self->mSines[self->mNext];
            sprite[self->mNext].a = 0;
            self->mWays[self->mNext].y = self->mRise;
            self->mWays[self->mNext].x = 0.2f * (self->mRise * RandomBothWays());
            self->mWays[self->mNext].z = 0.2f * (self->mRise * RandomBothWays());
            if (++self->mNext >= kPuffs) {
                self->mNext = 0;
            }
        }
    }
    self->mTime++;
}

static void SmokeColumnUpdate(SmokeColumn* self) {
    Vec4 at;
    Vec4 way;                       /* not used, nor are x and y: whether it is in the picture, once */
    f32 x, y;
    s32 left;

    left = self->mFrames - self->mTime;
    if (left < 120) {
        self->mAlpha = left / 3;
    } else {
        self->mAlpha = 40;
    }
    if (self->mTime >= self->mFrames) {
        ActorEnd(self);
    }
    TransformSet(&gChannels[kChannelMain].mWorldToScreen);
    TransformPoints(&self->mFrom, &at, 1);
    x = AbsF(at.x / at.w);
    y = AbsF(at.y / at.w);
    PSVEC4Subtract(&gChannels[kChannelMain].mCamera.mRow[3], &self->mFrom, &way);
    self->mPrim->mFlags &= ~0x3000;
    SmokeColumnMove(self);
}

static void SmokeColumnEnd(SmokeColumn* self) {
    if (self->mPrim != NULL) {
        self->mPrim = fn_7F1C6BB4(self->mPrim);
    }
}

static s32 SmokeColumnMakePrim(SmokeColumn* self, Prim* prim, Texture* texture) {
    s32 i;
    Vec4* point;
    PrimSprite* sprite;
    f32 shade;

    prim->mPriority = 0;
    PrimSetTexture(prim, texture);
    prim->mAlpha = 0x44;
    point = prim->mPoints[0];
    sprite = prim->mVertices[0];
    for (i = 0; i < kPuffs; i++) {
        *point = lbl_7F493220;
        sprite->u0 = 0;
        sprite->v0 = 0;
        sprite->u1 = 0x1000;
        sprite->v1 = 0x1000;
        shade = 64.0f * (1.0f + RandomBothWays());
        sprite->r = shade;
        sprite->g = shade;
        sprite->b = shade;
        sprite->a = 0;
        RandomBothWays();
        RandomBothWays();
        sprite->mWidth = 0;
        sprite->mHeight = 0;
        point++;
        sprite++;
    }
    memcpy(prim->mPoints[1], prim->mPoints[0], kPuffs * sizeof(Vec4));
    memcpy(prim->mVertices[1], prim->mVertices[0], kPuffs * sizeof(PrimSprite));
    prim->mFlags |= 0xE000;
    return 1;
}

static s32 SmokeColumnInit(SmokeColumn* self, Vec4* place, s32 frames, f32 size) {
    Prim* prim;
    Texture* texture;

    self->mFrames = frames;
    self->mTime = 0;
    self->mFrom.x = place->x;
    self->mFrom.y = place->y;
    self->mFrom.z = place->z;
    self->mFrom.w = 1.0f;
    self->mPlace = &self->mFrom;
    self->mSize = size;
    self->mSizeNow = size;
    self->mRise = 0.7f * (20.0f * size / 300.0f);
    self->mNext = 0;
    self->mWind = lbl_7F493220;
    prim = self->mPrim = PrimNew(0xA0005, kPuffs, 1, 0);
    if (prim == NULL) {
        return -1;
    }
    texture = TextureFind(NameHash("bombgas6_alp"));
    SmokeColumnMakePrim(self, prim, texture);
    prim->mPriority = 10000;
    return 0;
}

void* NewSmokeColumn(Vec4* place, s32 frames, f32 size) {
    SmokeColumn* self = ActorNew(9, kActorNoLowMemory, sizeof(SmokeColumn), 0);

    if (self != NULL) {
        ActorSetFuncs(self, (ActorFunc)SmokeColumnUpdate, (ActorFunc)SmokeColumnEnd);
        self->mActor.mFlags |= 0x80;
        self->mActor.mSibling = NULL;
        self->mActor.mOwner = NULL;
        self->mActor.mChild = NULL;
        self->mActor.mMessage = ActorDefaultMessage;
        if (SmokeColumnInit(self, place, frames, size) < 0) {
            ActorEnd(self);
            return NULL;
        }
    }
    return self;
}
