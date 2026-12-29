#include "Engine/Actor.h"
#include "Engine/Message.h"
#include "Engine/NameHash.h"
#include "Engine/Prim.h"
#include "Engine/Texture.h"
#include "Engine/Transform.h"
#include "Engine/Vector.h"
#include "Game/Effects.h"
#include "Game/SmokePlume.h"
#include "Game/SmokeSource.h"
#include "Runtime/String.h"
#include "Sdk/MTX.h"

/* Smoke behind a place that may move, as Game/SmokeStream.c, but it goes on until its owner sets a byte. A ring of puffs, the oldest one
   gives way to the newest. They grow, rise and go with the wind. */

enum { kPuffs = 160 };

typedef struct SmokeSource {
    Actor mActor;                   /* 0x0000 */
    s32 mName;                      /* 0x0030  for messages, 0: none; always 0 here */
    Prim* mPrim;                    /* 0x0034 */
    Matrix* mParent;                /* 0x0038  what mOffset moves with, or NULL; always NULL here */
    Vec4 mOffset;                   /* 0x003C */
    Vec4 mPlace;                    /* 0x004C */
    Vec4* mAt;                      /* 0x005C  mPlace, or a place of somebody else's */
    u8 x60_[0xA00];
    f32 mSizes[kPuffs];             /* 0x0A60 */
    f32 mCosines[kPuffs];           /* 0x0CE0 */
    f32 mSines[kPuffs];             /* 0x0F60 */
    f32 mSize;                      /* 0x11E0 */
    f32 mPuffSize;                  /* 0x11E4  goes up and down around it */
    f32 mRise;                      /* 0x11E8 */
    Vec4 mDrift;                    /* 0x11EC */
    f32 mAlpha;                     /* 0x11FC  of the newest puff */
    f32 mFade;                      /* 0x1200  how fast it goes at the end */
    s8* mState;                     /* 0x1204  not 0: it fades; or NULL */
    s32 mNext;                      /* 0x1208  the oldest puff */
    s32 mGrowTime;                  /* 0x120C  360, not read here */
    s32 mTime;                      /* 0x1210 */
    Message* mMessages;             /* 0x1214 */
} SmokeSource;
CHECK_SIZEOF(SmokeSource, 0x1218);

#define PI 3.14159265f
#define PI_GAME 3.1415937f          /* the game has both */
#define COS(x) SinFolded(PI / 2.0f + (x))

static s32 SmokeSourceIsStopped(SmokeSource* self) {
    Message* message;
    s32 count, i;

    count = MessagesFor(self->mName, &self->mMessages);
    message = self->mMessages;
    for (i = 0; i < count; i++, message++) {
        switch (message->mWords[0]) {
        case 0:
            return 1;
        }
    }
    return 0;
}

static void SmokeSourceUpdate(SmokeSource* self) {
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
    if (self->mParent != NULL) {
        TransformSet(self->mParent);
        TransformPoints(&self->mOffset, &self->mPlace, 1);
    }
    newest = self->mNext - 1;
    if (newest < 0) {
        newest = kPuffs - 1;
    }
    if (self->mState != NULL && *self->mState != 0) {
        if (self->mAlpha > 0.0f) {
            self->mAlpha -= self->mFade;
        } else {
            self->mAlpha = 0.0f;
        }
    }
    for (i = 0; i < kPuffs; i++) {
        age = self->mNext - i;
        if (age < 0) {
            age += kPuffs;
        }
        alpha = self->mAlpha * (kPuffs - age) / 160.0f;
        PSVEC4Scale(&self->mDrift, &step, 0.2f * RandomBothWays() + 1.0f);
        PSVEC4Add(&before[i], &step, &points[i]);
        points[i].y += self->mRise;
        sprites[i].a = alpha;
        if (sprites[i].a != 0) {
            f32 size = self->mSizes[i] * (kPuffs - age) / 160.0f + 2.5f * self->mSizes[i] * age / 160.0f;

            sprites[i].mWidth = size * self->mCosines[i];
            sprites[i].mHeight = size * self->mSines[i];
        } else {
            sprites[i].mWidth = 0;
            sprites[i].mHeight = 0;
        }
        if (i == newest) {
            last = points[i];
        }
    }
    count = VecDistance(&last, self->mAt) / (self->mSize / 3.0f);
    PSVEC4Subtract(self->mAt, &last, &way);
    PSVEC4Scale(&way, &way, 1.0f / (count + 1));
    self->mPuffSize *= 0.1f * RandomBothWays() + 1.0f;
    if ((u32)Random() % 120 == 0) {
        self->mPuffSize = 1.25f * self->mSize;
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
        sprites[self->mNext].a = self->mAlpha;
        if (++self->mNext >= kPuffs) {
            self->mNext = 0;
        }
    }
    self->mTime++;
    if (self->mName == 0) {
        if (self->mAlpha <= 0.0f) {
            ActorEnd(self);
        }
    } else if (SmokeSourceIsStopped(self)) {
        ActorEnd(self);
    }
}

static void SmokeSourceEnd(SmokeSource* self) {
    if (self->mPrim != NULL) {
        self->mPrim = fn_7F1C6BB4(self->mPrim);
    }
}

static s32 SmokeSourceMakePrim(SmokeSource* self, Prim* prim, Texture* texture) {
    s32 i;
    Vec4* point;
    PrimSprite* sprite;

    prim->mPriority = 0;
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
        gray = 32.0f * (0.2f * RandomBothWays() + 1.0f);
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

void fn_7F181FFC(void* actor, f32 fade) {
    SmokeSource* self = actor;

    self->mFade = fade;
}

static s32 SmokeSourceInit(SmokeSource* self, Vec4* at, f32 size) {
    Prim* prim;
    Texture* texture;

    if (self->mParent != NULL) {
        self->mOffset = *at;
        TransformSet(self->mParent);
        TransformPoints(&self->mOffset, &self->mPlace, 1);
        self->mAt = &self->mPlace;
    } else {
        self->mAt = at;
    }
    self->mSize = size;
    self->mPuffSize = size;
    self->mRise = 20.0f * size / 100.0f;
    self->mNext = 0;
    self->mGrowTime = 360;
    self->mTime = 0;
    self->mAlpha = 20.0f;
    self->mFade = 0.2f;
    self->mDrift = lbl_7F493220;
    prim = self->mPrim = PrimNew(0xA0005, 10, 16, 0);
    if (prim == NULL) {
        return -1;
    }
    texture = TextureFind(NameHash("bombgas6_alp"));
    SmokeSourceMakePrim(self, prim, texture);
    return 0;
}

void* fn_7F182160(Vec* at, s8* state, f32 size) {
    SmokeSource* self = ActorNew(9, kActorNoLowMemory, sizeof(SmokeSource), 0);

    if (self != NULL) {
        ActorSetFuncs(self, (ActorFunc)SmokeSourceUpdate, (ActorFunc)SmokeSourceEnd);
        self->mActor.mFlags |= 0x80;
        self->mActor.mSibling = NULL;
        self->mActor.mOwner = NULL;
        self->mActor.mChild = NULL;
        self->mActor.mMessage = ActorDefaultMessage;
        self->mName = 0;
        self->mState = state;
        self->mParent = NULL;
        if (SmokeSourceInit(self, (Vec4*)at, size) < 0) {
            ActorEnd(self);
            return NULL;
        }
    }
    return self;
}
