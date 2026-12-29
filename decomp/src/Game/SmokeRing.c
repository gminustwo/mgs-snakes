#include "Game/SmokeRing.h"
#include "Engine/Actor.h"
#include "Engine/Matrix.h"
#include "Engine/Memory.h"
#include "Engine/Prim.h"
#include "Engine/Transform.h"
#include "Game/SmokePlume.h"
#include "Runtime/String.h"

/* A ring of puffs of smoke, brown, red or green. Each shows one of six pictures after the other and turns. */

enum { kMostPuffs = 12, kPictures = 6, kPicturesInRow = 3 };
enum { kBrown = 0, kRed = 1, kGreen = 2 };

/* The first set of numbers near pi is a little off, as in Game/SmokeBurst.c. */
#define kPi 3.1415937f

typedef struct RingPuff {
    s32 x00_;
    Vec4 mWay;                      /* 0x04  mm a frame */
    s32 x14_;
    f32 mSize;                      /* 0x18 */
    f32 mAlpha;                     /* 0x1C */
    f32 x20_;                       /* 0x20  goes down to 0.4, not used here */
    s32 x24_;
    s32 mTurn;                      /* 0x28  times 11 and its number: its angle, 8192 is a full turn */
} RingPuff;
CHECK_SIZEOF(RingPuff, 0x2C);

typedef struct SmokeRing {
    Actor mActor;                   /* 0x00 */
    Matrix* mAt;                    /* 0x30 */
    Vec4 mOffset;                   /* 0x34 */
    Vec4 mWay;                      /* 0x44 */
    Prim* mPrim;                    /* 0x54 */
    Texture* mTexture;              /* 0x58 */
    s32 x5c_;                       /* 0x5C  10, not used here */
    s32 x60_;
    s32 mDegrees;                   /* 0x64  between two puffs (a guess) */
    s32 mCount;                     /* 0x68 */
    s32 mKind;                      /* 0x6C */
    f32 mSize;                      /* 0x70 */
    f32 mPictureSpeed;              /* 0x74  pictures a frame */
    f32 mFade;                      /* 0x78 */
    u8 x7c_[0x10];
    RingPuff* mPuffs;               /* 0x8C */
    f32 mWidth, mHeight;            /* 0x90  of one picture in the texture */
    f32 mPixelU, mPixelV;           /* 0x98 */
    ActorFunc mAct;                 /* 0xA0 */
    s16 mPictures[2][kMostPuffs];   /* 0xA4  for each of the prim's buffers */
} SmokeRing;
CHECK_SIZEOF(SmokeRing, 0xD4);

static void SmokeRingMove(SmokeRing* self) {
    Vec4* point;
    Vec4* before;
    PrimSprite* sprite;
    PrimSprite* other;
    s32 i;
    s32 count;
    s32 gone;
    RingPuff* puff;
    s16* pictures;
    s16* picturesBefore;
    s32 buffer;
    Vec4 wind;

    self->mPrim->mFlags &= ~0x3000;
    PrimUseTexture(self->mPrim, gTextureSet);
    gone = 0;
    self->mPrim->mBuffer ^= 1;
    puff = self->mPuffs;
    buffer = self->mPrim->mBuffer;
    count = self->mCount;
    point = self->mPrim->mPoints[buffer];
    before = self->mPrim->mPoints[1 - buffer];
    sprite = self->mPrim->mVertices[buffer];
    other = self->mPrim->mVertices[1 - buffer];
    pictures = self->mPictures[buffer];
    picturesBefore = self->mPictures[1 - buffer];
    for (i = 0; i < count; i++) {
        if (puff->mAlpha > 0.0f) {
            s32 turn;
            f32 angle, u, v;
            s16 picture;

            PSVEC4Add(before, &puff->mWay, point);
            VecNormalize(&lbl_7F47ED28, &wind);
            PSVEC4Scale(&wind, &wind, 5.0f);
            PSVEC4Add(point, &wind, point);
            puff->mAlpha = puff->mAlpha + -puff->mAlpha / self->mFade;
            puff->mSize += i * 10;
            if (puff->mAlpha < 1.0f) {
                sprite->a = 0;
                sprite->mWidth = 0;
                sprite->mHeight = 0;
                gone++;
                puff++;
                point++;
                before++;
                sprite++;
                other++;
                continue;
            }
            pictures[i] = (s32)self->mPictureSpeed + picturesBefore[i];
            if (pictures[i] >= kPictures) {
                pictures[i] = 0;
            }
            puff->x20_ -= 0.2f;
            if (puff->x20_ < 0.4f) {
                puff->x20_ = 0.4f;
            }
            turn = puff->mTurn * (i * 11);
            angle = kPi * ((turn & 0x7FF) * (turn & 0x800 ? -1 : 1)) / 4096.0f;
            sprite->mWidth = puff->mSize * cosf(angle);
            sprite->mHeight = puff->mSize * sinf(angle);
            puff->mTurn += i;
            puff->mTurn %= 4096;
            picture = pictures[i];
            u = picture % kPicturesInRow * (32.0f * self->mPixelU) + self->mTexture->mU;
            v = picture / kPicturesInRow * (64.0f * self->mPixelV) + self->mTexture->mV;
            sprite->u0 = (s32)(4096.0f * u);
            sprite->v0 = (s32)(4096.0f * v);
            sprite->u1 = (s32)(4096.0f * (self->mWidth + u));
            sprite->v1 = (s32)(4096.0f * (self->mHeight + v));
            sprite->a = puff->mAlpha;
            other->a = puff->mAlpha;
            PSVEC4Scale(&puff->mWay, &puff->mWay, 1.0f / (1.2f + Random01()));
        } else {
            gone++;
        }
        puff++;
        point++;
        before++;
        sprite++;
        other++;
    }
    if (gone >= count) {
        ActorEnd(self);
    }
}

static void SmokeRingUpdate(SmokeRing* self) {
    self->mAct(self);
}

static void SmokeRingEnd(SmokeRing* self) {
    if (self->mPuffs != NULL) {
        MemoryFreeLater(self->mPuffs);
    }
    if (self->mPrim != NULL) {
        self->mPrim = fn_7F1C6BB4(self->mPrim);
    }
}

static s32 SmokeRingMakePrim(SmokeRing* self, Prim* prim, Texture* texture) {
    Matrix at;
    Vec4* point;
    PrimSprite* sprite;
    RingPuff* puff;
    s32 i;

    TransformSet(self->mAt);
    TransformMove(&self->mOffset);
    TransformGet2(&at);
    self->mPuffs = GV_AllocMemory(self->mCount * sizeof(RingPuff));
    if (self->mPuffs == NULL) {
        return -1;
    }
    MemClear(self->mPuffs, self->mCount * sizeof(RingPuff));
    point = prim->mPoints[0];
    sprite = prim->mVertices[0];
    puff = self->mPuffs;
    PrimSetTexture(prim, texture);
    prim->mAlpha = 0x48;
    prim->mPriority = 1100;
    self->mPixelU = texture->mScaleU / 96.0f;
    self->mPixelV = texture->mScaleV / 128.0f;
    self->mWidth = 32.0f * self->mPixelU;
    self->mHeight = 64.0f * self->mPixelV;
    self->mPictureSpeed = 1.0f;
    for (i = 0; i < self->mCount; i++) {
        Angles turn;
        Vec4 along;
        f32 angle, u, v;
        s16 half;

        puff->mTurn = self->mDegrees;
        turn.x = turn.z = 0;
        turn.y = puff->mTurn * (i * 11);
        TransformMake(&lbl_7F493220, &turn);
        PSVEC4Scale(&self->mWay, &along, RandomBothWays());
        TransformDirections(&along, &puff->mWay, 1);
        TransformSet(self->mAt);
        TransformDirections(&puff->mWay, &puff->mWay, 1);
        PSVEC4Add(&at.mRow[3], &puff->mWay, point);
        puff->mSize = self->mSize * Random01() + 200.0f;
        self->mPictures[0][i] = (u32)Random() % kPictures;
        self->mPictures[1][i] = self->mPictures[0][i];
        /* not times 4096, as it is in SmokeRingMove: the first frame shows a corner of the texture */
        u = self->mPictures[0][i] % kPicturesInRow * (32.0f * self->mPixelU) + self->mTexture->mU;
        v = self->mPictures[0][i] / kPicturesInRow * (64.0f * self->mPixelV) + self->mTexture->mV;
        sprite->u0 = (s32)u;
        sprite->v0 = (s32)v;
        sprite->u1 = (s32)(self->mWidth + u);
        sprite->v1 = (s32)(self->mHeight + v);
        half = (turn.y & 0x7FF) * (turn.y & 0x800 ? -1 : 1);
        angle = kPi * half / 4096.0f;
        sprite->mWidth = puff->mSize * cosf(angle);
        sprite->mHeight = puff->mSize * sinf(angle);
        switch (self->mKind) {
        case kBrown:
            sprite->r = 0x10;
            sprite->g = 0xC;
            sprite->b = 0;
            sprite->a = 0;
            puff->mAlpha = 255.0f;
            break;
        case kRed:
            sprite->a = 0;
            sprite->g = 0x48;
            sprite->b = 0x48;
            sprite->r = 0xFF;
            puff->mAlpha = 64.0f;
            break;
        case kGreen:
            sprite->a = 0;
            sprite->b = 0x48;
            sprite->r = 0x48;
            sprite->g = 0xFF;
            puff->mAlpha = 64.0f;
            break;
        }
        point++;
        puff++;
        sprite++;
    }
    memcpy(prim->mPoints[1], prim->mPoints[0], self->mCount * sizeof(Vec4));
    memcpy(prim->mVertices[1], prim->mVertices[0], self->mCount * sizeof(PrimSprite));
    return 1;
}

static s32 SmokeRingInit(SmokeRing* self) {
    Prim* prim;
    Texture* texture = self->mTexture = TextureFind(0x4A097A);

    self->mCount = 360 / self->mDegrees + 1;
    if (self->mCount <= 0) {
        self->mPrim = NULL;
        self->mPuffs = NULL;
        return -1;
    }
    if (self->mCount > kMostPuffs) {
        self->mCount = kMostPuffs;
    }
    prim = self->mPrim = PrimNew(0xA0005, self->mCount, 1, 0);
    if (prim == NULL) {
        self->mPuffs = NULL;
        return -1;
    }
    if (SmokeRingMakePrim(self, prim, texture) < 0) {
        return -1;
    }
    prim->mFlags |= 0xE000;
    return 0;
}

static void* SmokeRingNew(Matrix* at, Vec4* offset, Vec4* way, s32 r6, f32 size, f32 fade, s32 degrees, s32 kind) {
    SmokeRing* self = ActorNew(6, kActorNoLowMemory, sizeof(SmokeRing), 0);

    if (self != NULL) {
        ActorSetFuncs(self, (ActorFunc)SmokeRingUpdate, (ActorFunc)SmokeRingEnd);
        self->mActor.mFlags |= 0x80;
        self->mActor.mSibling = NULL;
        self->mActor.mOwner = NULL;
        self->mActor.mChild = NULL;
        self->mActor.mMessage = ActorDefaultMessage;
        self->mAt = at;
        self->mOffset = *offset;
        self->mWay = *way;
        self->x5c_ = r6;
        self->mSize = size;
        self->mFade = fade;
        self->mDegrees = degrees;
        self->mKind = kind;
        self->mAct = (ActorFunc)SmokeRingMove;
        if (SmokeRingInit(self) < 0) {
            ActorEnd(self);
            return NULL;
        }
    }
    return self;
}

void* NewSmokeRingBrown(Matrix* at, Vec4* offset, Vec4* way, s32 r6, f32 size, f32 fade, s32 degrees) {
    return SmokeRingNew(at, offset, way, r6, size, fade, degrees, kBrown);
}

void* NewSmokeRingRed(Matrix* at, Vec4* offset, Vec4* way, s32 r6, f32 size, f32 fade, s32 degrees) {
    return SmokeRingNew(at, offset, way, r6, size, fade, degrees, kRed);
}

void* NewSmokeRingGreen(Matrix* at, Vec4* offset, Vec4* way, s32 r6, f32 size, f32 fade, s32 degrees) {
    return SmokeRingNew(at, offset, way, r6, size, fade, degrees, kGreen);
}
