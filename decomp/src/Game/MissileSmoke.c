#include "Game/MissileSmoke.h"
#include "Engine/Actor.h"
#include "Engine/Matrix.h"
#include "Engine/Memory.h"
#include "Engine/Prim.h"
#include "Engine/Transform.h"
#include "Game/SmokePlume.h"
#include "Runtime/String.h"

/* A trail of smoke. Each frame the way that its owner went is filled with up to 100 puffs, from a store of 16 for each piece of the prim. Their
   picture is a film of 30, 8 to a row, as in Game/SmokeJet.c. */

enum { kInPiece = 16, kPictures = 30, kMostNew = 100, kNone = 0xFFFF };
enum { kBlock = 256 };              /* what is set up and copied at once */

#define PI 3.1415937f
#define RADIANS(degrees) (PI * (degrees) / 360.0f)      /* only half of it: the game's mistake */

typedef struct TrailPuff {
    Vec4 mStep;                     /* 0x00  mm a frame */
    f32 mAngle;                     /* 0x10 */
    f32 mSize;                      /* 0x14 */
    f32 mAlpha;                     /* 0x18 */
    f32 x1c_;                       /* 0x1C  2, falls to 0.4; nothing uses it */
    f32 mTurn;                      /* 0x20 */
    s16 mPicture[2];                /* 0x24  for each buffer */
} TrailPuff;
CHECK_SIZEOF(TrailPuff, 0x28);

typedef struct MissileSmoke {
    Actor mActor;                   /* 0x00 */
    Matrix* mAt;                    /* 0x30 */
    Vec4 mOffset;                   /* 0x34  in its directions */
    Vec4 mStep;                     /* 0x44  of a new puff, mm a frame */
    Vec4 mStart;                    /* 0x54 */
    Vec4 mBefore;                   /* 0x64  where it was in the last frame, */
    Vec4 mNow;                      /* 0x74  and where it is */
    Prim* mPrim;                    /* 0x84 */
    Texture* mTexture;              /* 0x88 */
    s32 mPieces;                    /* 0x8C */
    f32 mSize;                      /* 0x90  the most of a new puff */
    f32 mAlpha;                     /* 0x94 */
    f32 mFade;                      /* 0x98  they lose 1 / mFade of their alpha each frame */
    f32 mPictureStep;               /* 0x9C */
    Vec4 mSpread;                   /* 0xA0 */
    TrailPuff* mPuffs;              /* 0xB0 */
    s8* mIsUsed;                    /* 0xB4  for each puff */
    f32 mWidth, mHeight;            /* 0xB8  of a picture, 32 x 64 without the last pixel */
    f32 mPixelU, mPixelV;           /* 0xC0 */
    u8* mState;                     /* 0xC8  its owner's, or NULL */
    s32 xcc_;                       /* 0xCC  0 */
    Vec4 mColor;                    /* 0xD0 */
    u8 mIsEnding;                   /* 0xE0 */
    ActorFunc mAct;                 /* 0xE4 */
} MissileSmoke;
CHECK_SIZEOF(MissileSmoke, 0xE8);

static s32 MissileSmokeFindFree(MissileSmoke* self) {
    s32 i;

    for (i = 0; i < self->mPieces * kInPiece; i++) {
        if (!self->mIsUsed[i]) {
            return i;
        }
    }
    return kNone;
}

static void MissileSmokeSetFree(MissileSmoke* self, s32 puff) {
    self->mIsUsed[puff] = 0;
}

/* New puffs along a way. */
static void MissileSmokeFill(MissileSmoke* self, Vec4* from, Vec4* to) {
    Vec4* point;
    PrimSprite* sprite;
    TrailPuff* puff;
    s32 i;
    s32 buffer;
    Vec4 place;
    Vec4 way;

    if (to->x + to->y + to->z != 0.0f) {
        buffer = self->mPrim->mBuffer;
        PSVEC4Subtract(to, from, &way);
        PSVEC4Scale(&way, &way, 0.01f);
        place = *from;
        for (i = 0; i < kMostNew; i++) {
            f32 faster, u, v;
            s32 index = MissileSmokeFindFree(self);

            if (index == kNone) {
                break;
            }
            point = self->mPrim->mPoints[buffer];
            point += index;
            sprite = self->mPrim->mVertices[buffer];
            sprite += index;
            puff = &self->mPuffs[index];
            self->mIsUsed[index] = 1;
            *point = place;
            PSVEC4Add(&place, &way, &place);
            point->x += self->mSpread.x * RandomBothWays();
            point->y += self->mSpread.y * RandomBothWays();
            point->z += self->mSpread.z * RandomBothWays();
            puff->mAngle = RADIANS(60.0f * RandomBothWays());
            puff->mTurn = 1.5f * RandomBothWays();
            puff->mSize = self->mSize * Random01() + 12.0f;
            puff->mAlpha = self->mAlpha * Random01();
            puff->x1c_ = 2.0f;
            faster = RandomBothWays();
            if (faster < 0.0f) {
                faster = 1.0f - faster;
            } else {
                faster = 1.0f + faster;
            }
            puff->mStep = self->mStep;
            PSVEC4Scale(&puff->mStep, &puff->mStep, faster);
            puff->mPicture[buffer] = (u32)Random() % kPictures;
            u = puff->mPicture[buffer] % 8 * (32.0f * self->mPixelU) + self->mTexture->mU;
            v = puff->mPicture[buffer] / 8 * (64.0f * self->mPixelV) + self->mTexture->mV;
            sprite->u0 = (s32)(4096.0f * u);
            sprite->v0 = (s32)(4096.0f * v);
            sprite->u1 = (s32)(4096.0f * (self->mWidth + u));
            sprite->v1 = (s32)(4096.0f * (self->mHeight + v));
            sprite->mWidth = puff->mSize * cosf(puff->mAngle);
            sprite->mHeight = puff->mSize * sinf(puff->mAngle);
            sprite->a = puff->mAlpha;
            sprite->r = self->mColor.x;
            sprite->g = self->mColor.y;
            sprite->b = self->mColor.z;
        }
    }
}

static void MissileSmokeMove(MissileSmoke* self) {
    Vec4* point;
    Vec4* before;
    PrimSprite* sprite;
    s32 i, count, gone;
    TrailPuff* puff;
    s32 buffer;
    Matrix matrix;
    Vec4 wind;

    self->mPrim->mFlags &= ~0x3000;
    PrimUseTexture(self->mPrim, gTextureSet);
    gone = 0;
    self->mPrim->mBuffer ^= 1;
    buffer = self->mPrim->mBuffer;
    count = self->mPieces * kInPiece;
    puff = self->mPuffs;
    point = self->mPrim->mPoints[buffer];
    before = self->mPrim->mPoints[1 - buffer];
    sprite = self->mPrim->mVertices[buffer];
    for (i = 0; i < count; i++) {
        if (puff->mAlpha > 0.0f) {
            PSVEC4Add(before, &puff->mStep, point);
            VecNormalize(&lbl_7F47ED28, &wind);
            PSVEC4Scale(&wind, &wind, 5.0f);
            PSVEC4Add(point, &wind, point);
            puff->mAlpha += -puff->mAlpha / self->mFade;
            if (puff->mAlpha < 1.0f) {
                sprite->a = 0;
                sprite->mWidth = 0;
                sprite->mHeight = 0;
                puff->mAlpha = 0.0f;
                MissileSmokeSetFree(self, i);
                gone++;
                puff++;
                point++;
                before++;
                sprite++;
                continue;
            }
            if (puff->mStep.x + puff->mStep.y + puff->mStep.z > 1.0f) {
                f32 u, v;

                puff->mPicture[buffer] = puff->mPicture[1 - buffer] + (s32)self->mPictureStep;
                if (puff->mPicture[buffer] >= kPictures) {
                    puff->mPicture[buffer] = 0;
                }
                puff->x1c_ -= 0.2f;
                if (puff->x1c_ < 0.4f) {
                    puff->x1c_ = 0.4f;
                }
                u = puff->mPicture[buffer] % 8 * (32.0f * self->mPixelU) + self->mTexture->mU;
                v = puff->mPicture[buffer] / 8 * (64.0f * self->mPixelV) + self->mTexture->mV;
                sprite->u0 = (s32)(4096.0f * u);
                sprite->v0 = (s32)(4096.0f * v);
                sprite->u1 = (s32)(4096.0f * (self->mWidth + u));
                sprite->v1 = (s32)(4096.0f * (self->mHeight + v));
            }
            puff->mSize += 6.0f;
            puff->mAngle += puff->mTurn * RADIANS(0.4f * Random01());
            if (puff->mAngle > PI / 2.0f) {
                puff->mAngle = -PI / 2.0f;
            }
            if (puff->mAngle < -PI / 2.0f) {
                puff->mAngle = PI / 2.0f;
            }
            sprite->mWidth = puff->mSize * cosf(puff->mAngle);
            sprite->mHeight = puff->mSize * sinf(puff->mAngle);
            sprite->a = puff->mAlpha;
            sprite->r = self->mColor.x;
            sprite->g = self->mColor.y;
            sprite->b = self->mColor.z;
            PSVEC4Scale(&puff->mStep, &puff->mStep, 1.0f / (1.2f + Random01()));
        } else {
            sprite->a = 0;
            sprite->mWidth = 0;
            sprite->mHeight = 0;
            sprite->mWidth = 0;
            sprite->mHeight = 0;
            puff->mAlpha = 0.0f;
            MissileSmokeSetFree(self, i);
            gone++;
        }
        puff++;
        point++;
        before++;
        sprite++;
    }
    if (self->mState != NULL && !(*self->mState & 2)) {
        s32 index;

        TransformSet(self->mAt);
        TransformMove(&self->mOffset);
        TransformGet2(&matrix);
        self->mNow = lbl_7F493220;
        index = MissileSmokeFindFree(self);
        if (!(self->mIsEnding & 1) && index != kNone) {
            Vec4* newPoint;
            PrimSprite* newSprite;
            TrailPuff* newPuff;
            f32 faster, u, v;

            newPoint = self->mPrim->mPoints[buffer];
            newPoint += index;
            newSprite = self->mPrim->mVertices[buffer];
            newSprite += index;
            newPuff = &self->mPuffs[index];
            self->mIsUsed[index] = 1;
            *newPoint = matrix.mRow[3];
            self->mNow = *newPoint;
            newPuff->mAngle = RADIANS(60.0f * RandomBothWays());
            newPuff->mTurn = 1.5f * RandomBothWays();
            newPuff->mSize = self->mSize * Random01() + 12.0f;
            newPuff->mAlpha = self->mAlpha * Random01();
            newPuff->x1c_ = 2.0f;
            faster = RandomBothWays();
            if (faster < 0.0f) {
                faster = 1.0f - faster;
            } else {
                faster = 1.0f + faster;
            }
            newPuff->mStep = self->mStep;
            PSVEC4Scale(&newPuff->mStep, &newPuff->mStep, faster);
            u = newPuff->mPicture[buffer] % 8 * (32.0f * self->mPixelU) + self->mTexture->mU;
            v = newPuff->mPicture[buffer] / 8 * (64.0f * self->mPixelV) + self->mTexture->mV;
            newSprite->u0 = (s32)(4096.0f * u);
            newSprite->v0 = (s32)(4096.0f * v);
            newSprite->u1 = (s32)(4096.0f * (self->mWidth + u));
            newSprite->v1 = (s32)(4096.0f * (self->mHeight + v));
            newSprite->mWidth = newPuff->mSize * cosf(newPuff->mAngle);
            newSprite->mHeight = newPuff->mSize * sinf(newPuff->mAngle);
            newSprite->a = newPuff->mAlpha;
            newSprite->r = self->mColor.x;
            newSprite->g = self->mColor.y;
            newSprite->b = self->mColor.z;
        }
        MissileSmokeFill(self, &self->mBefore, &self->mNow);
        self->mBefore = matrix.mRow[3];
    }
    if (self->mState == NULL || *self->mState & 1) {
        self->mIsEnding = 1;
    }
    if (self->mIsEnding & 1 && gone >= count - 1) {
        ActorEnd(self);
    }
}

static void MissileSmokeUpdate(MissileSmoke* self) {
    self->mAct(self);
}

static void MissileSmokeEnd(MissileSmoke* self) {
    if (self->mPuffs != NULL) {
        MemoryFreeLater(self->mPuffs);
    }
    if (self->mIsUsed != NULL) {
        MemoryFreeLater(self->mIsUsed);
    }
    if (self->mPrim != NULL) {
        self->mPrim = fn_7F1C6BB4(self->mPrim);
    }
}

/* Sets up the puffs by blocks of 256 and copies each to the second buffer. After the first block the pointers go on at a wrong place (the
   game's mistake), but nobody makes that many. */
static s32 MissileSmokeMakePrim(MissileSmoke* self, Prim* prim, Texture* texture, s32 kind) {
    s32 block;
    s32 whole;
    s32 blocks;
    TrailPuff* puff;
    Vec4* point;
    u32 j2;
    s32 block2;
    PrimSprite* sprite;
    s32 count;
    u32 j;
    Vec4* pointFrom;
    s32 blocks2;
    s32 done;
    Vec4* pointTo;
    PrimSprite* to;
    s32 n2;
    s32 i;
    s32 n;
    PrimSprite* from;
    Matrix matrix;

    count = self->mPieces * kInPiece;
    TransformSet(self->mAt);
    TransformMove(&self->mOffset);
    TransformGet2(&matrix);
    self->mStart = matrix.mRow[3];
    self->mIsEnding = 0;
    self->mIsUsed = GV_AllocMemory(count);
    if (self->mIsUsed == NULL) {
        self->mPuffs = NULL;
        return -1;
    }
    self->mPuffs = GV_AllocMemory(count * sizeof(TrailPuff));
    if (self->mPuffs == NULL) {
        return -1;
    }
    MemClear(self->mPuffs, count * sizeof(TrailPuff));
    MemClear(self->mIsUsed, count);
    puff = self->mPuffs;
    PrimSetTexture(prim, texture);
    switch (kind) {
    case 2:
        prim->mAlpha = 0x42;
        prim->mPriority = 500;
        break;
    default:
        prim->mAlpha = 0x48;
        prim->mPriority = 1000;
        break;
    }
    MemClear(prim->mPoints[0], self->mPieces * (kInPiece * sizeof(Vec4)));
    MemClear(prim->mPoints[1], self->mPieces * (kInPiece * sizeof(Vec4)));
    self->mBefore = matrix.mRow[3];
    self->xcc_ = 0;
    self->mPixelU = texture->mScaleU / 255.0f;
    self->mPixelV = texture->mScaleV / 255.0f;
    self->mWidth = 31.0f * self->mPixelU;
    self->mHeight = 63.0f * self->mPixelV;
    self->mPictureStep = 3.0f;
    sprite = prim->mVertices[0];
    point = prim->mPoints[0];
    whole = (u32)count / kBlock;
    blocks = whole != 0 ? whole : 1;
    pointTo = prim->mPoints[1];
    pointFrom = prim->mPoints[0];
    n = 0;
    for (block = 0; block < blocks; block++) {
        for (j = 0; j < kBlock; j++, puff++, point++) {
            f32 faster = RandomBothWays();

            if (faster < 0.0f) {
                faster = 1.0f - faster;
            } else {
                faster = 1.0f + faster;
            }
            puff->mStep = self->mStep;
            PSVEC4Scale(&puff->mStep, &puff->mStep, faster);
            *point = self->mStart;
            if (n < count - 1) {
                n++;
            } else {
                puff++;
                n++;
                break;
            }
        }
        done = (u8)(n - 1) + 1;
        memcpy(pointTo, pointFrom, done * sizeof(Vec4));
        pointFrom += done;
        n = 0;
        pointTo += done;
        point = prim->mPoints[0] + done;
    }
    blocks2 = whole != 0 ? whole : 1;
    from = prim->mVertices[0];
    to = prim->mVertices[1];
    puff = self->mPuffs;
    n2 = 0;
    for (block2 = 0; block2 < blocks2; block2++) {
        for (j2 = 0; j2 < kBlock; j2++) {
            f32 u, v;

            puff->mPicture[0] = (u32)Random() % kPictures;
            puff->mPicture[1] = puff->mPicture[0];
            u = puff->mPicture[0] % 8 * (32.0f * self->mPixelU) + self->mTexture->mU;
            v = puff->mPicture[0] / 8 * (64.0f * self->mPixelV) + self->mTexture->mV;
            sprite->u0 = (s32)(4096.0f * u);
            sprite->v0 = (s32)(4096.0f * v);
            sprite->u1 = (s32)(4096.0f * (self->mWidth + u));
            sprite->v1 = (s32)(4096.0f * (self->mHeight + v));
            sprite->mWidth = 0;
            sprite->mHeight = 0;
            sprite->r = self->mColor.x;
            sprite->g = self->mColor.y;
            sprite->b = self->mColor.z;
            sprite->a = self->mColor.w;
            if (n2 < count - 1) {
                n2++;
            } else {
                sprite++;
                n2++;
                break;
            }
            puff++;
            sprite++;
        }
        done = (u8)(n2 - 1) + 1;
        memcpy(to, from, done * sizeof(PrimSprite));
        n2 = 0;
        from += done;
        to += done;
        sprite += done;
    }
    for (i = 0; i < count; i++) {
        MissileSmokeSetFree(self, i);
    }
    return 0;
}

static s32 MissileSmokeInit(MissileSmoke* self, s32 kind) {
    Prim* prim;
    Texture* texture = self->mTexture = TextureFind(0xF7C767);

    prim = self->mPrim = PrimNew(0xA0005, self->mPieces, kInPiece, 0);
    if (prim == NULL) {
        self->mPuffs = NULL;
        self->mIsUsed = NULL;
        return -1;
    }
    if (MissileSmokeMakePrim(self, prim, texture, kind) < 0) {
        return -1;
    }
    prim->mFlags |= 0xE000;
    return 0;
}

static void* NewMissileSmoke(s32 pieces, Matrix* at, Vec4* offset, Vec4* step, Vec4* spread, Vec4* color, u8* state, s32 kind, f32 size,
                             f32 alpha, f32 fade) {
    MissileSmoke* self = ActorNew(9, kActorNoLowMemory, sizeof(MissileSmoke), 0);

    if (self != NULL) {
        ActorSetFuncs(self, (ActorFunc)MissileSmokeUpdate, (ActorFunc)MissileSmokeEnd);
        self->mActor.mFlags |= 0x80;
        self->mActor.mSibling = NULL;
        self->mActor.mOwner = NULL;
        self->mActor.mChild = NULL;
        self->mActor.mMessage = ActorDefaultMessage;
        TransformSet(at);
        TransformDirections(step, &self->mStep, 1);
        self->mAt = at;
        self->mOffset = *offset;
        self->mColor = *color;
        self->mSpread = *spread;
        self->mSize = size;
        self->mPieces = pieces;
        self->mAlpha = alpha;
        self->mFade = fade;
        self->mState = state;
        self->mAct = (ActorFunc)MissileSmokeMove;
        if (MissileSmokeInit(self, kind) < 0) {
            ActorEnd(self);
            return NULL;
        }
    }
    return self;
}

void* fn_7F25ECA4(s32 pieces, Matrix* at, Vec4* offset, Vec4* step, Vec4* color, Vec4* spread, u8* state, f32 size, f32 alpha, f32 fade) {
    return NewMissileSmoke(pieces, at, offset, step, spread, color, state, 0, size, alpha, fade);
}
