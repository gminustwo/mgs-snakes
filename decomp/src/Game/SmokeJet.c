#include "Engine/Actor.h"
#include "Engine/Matrix.h"
#include "Engine/Memory.h"
#include "Engine/Prim.h"
#include "Engine/System.h"
#include "Engine/Texture.h"
#include "Engine/Transform.h"
#include "Game/SmokeJet.h"
#include "Game/SmokePlume.h"
#include "Runtime/String.h"
#include "Sdk/MTX.h"

/* A jet of smoke along a matrix's y: puffs start for some frames, are slowed down by the air, sink, turn, and go with the wind. Their
 * picture is a film of 30, 8 to a row, as in Game/SmokePuffs.c. There are two kinds: one gets slower through its film and ends sooner,
 * the other one gets darker. */

enum { kPictures = 30, kMostJets = 16 };

#define PI 3.1415937f
#define RADIANS(degrees) (PI * (degrees) / 360.0f)      /* only half of it: the game's mistake */

typedef struct Puff {
    s32 mDelay;                     /* 0x00  frames before it starts */
    Vec4 mStep;                     /* 0x04 */
    f32 mAngle;                     /* 0x14 */
    f32 mSize;                      /* 0x18 */
    f32 mAlpha;                     /* 0x1C  0: it isn't there */
    f32 x20_;                       /* 0x20  2, falls to 0.4; nothing uses it */
    f32 mTurn;                      /* 0x24 */
    s16 mPicture[2];                /* 0x28  for each buffer */
} Puff;
CHECK_SIZEOF(Puff, 0x2C);

typedef struct SmokeJet {
    Actor mActor;                   /* 0x00 */
    Matrix mMatrix;                 /* 0x30 */
    Vec4 mOffset;                   /* 0x70  in the matrix's directions */
    Vec4 mSpeed;                    /* 0x80  y: how fast they sink, z: how fast they start */
    Vec4 mPlace;                    /* 0x90  where the last one started */
    Prim* mPrim;                    /* 0xA0 */
    Texture* mTexture;              /* 0xA4 */
    f32 mFrames;                    /* 0xA8  that new ones still start */
    s32 mCount;                     /* 0xAC */
    s32 mIsNeeded;                  /* 0xB0  made even when there are many */
    f32 mSize;                      /* 0xB4  the most */
    f32 mAlpha;                     /* 0xB8 */
    f32 mPictureStep;               /* 0xBC */
    Vec4 mSpread;                   /* 0xC0 */
    Puff* mPuffs;                   /* 0xD0 */
    f32 mWidth, mHeight;            /* 0xD4  of a picture, 32 x 64 without the last pixel */
    f32 mPixelU, mPixelV;           /* 0xDC */
    void (*mUpdate)(struct SmokeJet* self);     /* 0xE4 */
} SmokeJet;
CHECK_SIZEOF(SmokeJet, 0xE8);

static s32 sJets;                   /* 80580228  how many there are */

static void SmokeJetSlow(SmokeJet* self) {
    Vec4* point;
    Vec4* before;
    PrimSprite* sprite;
    s32 i, count, gone;
    Puff* puff;
    s32 buffer;
    Matrix matrix;
    Vec4 place;
    Vec4 wind;

    self->mPrim->mHidden &= ~0x3000;
    PrimUseTexture(self->mPrim, gTextureSet);
    self->mPrim->mBuffer ^= 1;
    buffer = self->mPrim->mBuffer;
    TransformSet(&self->mMatrix);
    TransformMove(&self->mOffset);
    TransformGet2(&matrix);
    place = matrix.mRow[3];
    puff = self->mPuffs;
    point = self->mPrim->mPoints[buffer];
    before = self->mPrim->mPoints[1 - buffer];
    sprite = self->mPrim->mVertices[buffer];
    gone = 0;
    count = self->mCount;
    for (i = 0; i < count; i++) {
        if (puff->mDelay-- <= 0) {
            if (puff->mAlpha > 0.0f) {
                f32 u, v;

                before->y -= self->mSpeed.y * lbl_7F47E5D0;
                PSVEC4Scale(&puff->mStep, &matrix, lbl_7F47E5D0);
                PSVEC4Add(before, &matrix, point);
                VecNormalize(&lbl_7F47ED28, &wind);
                PSVEC4Scale(&wind, &wind, 5.0f);
                PSVEC4Scale(&wind, &wind, lbl_7F47E5D0);
                PSVEC4Add(point, &wind, point);
                puff->mAlpha += -puff->mAlpha / (26.0f + i);
                if (puff->mAlpha < 1.0f) {
                    sprite->a = 0;
                    sprite->mWidth = 0;
                    sprite->mHeight = 0;
                    gone++;
                    puff++;
                    point++;
                    before++;
                    sprite++;
                    continue;
                }
                puff->mPicture[buffer] = puff->mPicture[1 - buffer] + (s32)self->mPictureStep;
                if (puff->mPicture[buffer] >= kPictures) {
                    puff->mPicture[buffer] = 0;
                }
                puff->x20_ -= 0.2f;
                if (puff->x20_ < 0.4f) {
                    puff->x20_ = 0.4f;
                }
                puff->mSize += 4.0f;
                puff->mAngle += puff->mTurn * RADIANS(6.0f * Random01());
                if (puff->mAngle > PI / 2.0f) {
                    puff->mAngle = -PI / 2.0f;
                }
                if (puff->mAngle < -PI / 2.0f) {
                    puff->mAngle = PI / 2.0f;
                }
                sprite->mWidth = puff->mSize * cosf(puff->mAngle);
                sprite->mHeight = puff->mSize * sinf(puff->mAngle);
                u = puff->mPicture[buffer] % 8 * (32.0f * self->mPixelU) + self->mTexture->mU;
                v = puff->mPicture[buffer] / 8 * (64.0f * self->mPixelV) + self->mTexture->mV;
                sprite->u0 = (s32)(4096.0f * u);
                sprite->v0 = (s32)(4096.0f * v);
                sprite->u1 = (s32)(4096.0f * (self->mWidth + u));
                sprite->v1 = (s32)(4096.0f * (self->mHeight + v));
                sprite->a = (s32)puff->mAlpha;
                PSVEC4Scale(&puff->mStep, &puff->mStep, 1.0f / (1.2f + Random01()));
            } else if (self->mFrames > 0.0f) {
                place.x += lbl_7F47E5D0 * (self->mSpread.x * RandomBothWays());
                place.y += lbl_7F47E5D0 * (self->mSpread.y * RandomBothWays());
                place.z += lbl_7F47E5D0 * (self->mSpread.z * RandomBothWays());
                *point = place;
                puff->mAngle = RADIANS(60.0f * Random01());
                puff->mTurn = 1.5f * RandomBothWays();
                puff->mSize = lbl_7F47E5D0 * (self->mSize * Random01()) + 4.0f;
                puff->mAlpha = self->mAlpha * Random01();
                puff->x20_ = 2.0f;
            } else {
                gone++;
            }
        }
        puff++;
        point++;
        before++;
        sprite++;
    }
    if (gone >= count) {
        ActorEnd(self);
    }
    self->mFrames -= lbl_7F47E5D0;
    self->mPictureStep += -self->mPictureStep / 20.0f;
    if (self->mPictureStep < 0.0f) {
        self->mPictureStep = 0.0f;
    }
    self->mPlace = place;
}

static void SmokeJetDarken(SmokeJet* self) {
    Vec4* point;
    Vec4* before;
    PrimSprite* sprite;
    PrimSprite* spriteBefore;
    s32 i, count, gone;
    Puff* puff;
    s32 buffer;
    Matrix matrix;
    Vec4 place;
    Vec4 way;
    Vec4 wind;

    self->mPrim->mHidden &= ~0x3000;
    PrimUseTexture(self->mPrim, gTextureSet);
    self->mPrim->mBuffer ^= 1;
    buffer = self->mPrim->mBuffer;
    TransformSet(&self->mMatrix);
    TransformMove(&self->mOffset);
    TransformGet2(&matrix);
    place = matrix.mRow[3];
    PSVEC4Subtract(&place, &self->mPlace, &way);
    puff = self->mPuffs;
    point = self->mPrim->mPoints[buffer];
    before = self->mPrim->mPoints[1 - buffer];
    sprite = self->mPrim->mVertices[buffer];
    spriteBefore = self->mPrim->mVertices[1 - buffer];
    gone = 0;
    count = self->mCount;
    for (i = 0; i < count; i++) {
        if (puff->mAlpha > 0.0f) {
            f32 u, v;

            before->y -= self->mSpeed.y * lbl_7F47E5D0;
            PSVEC4Scale(&puff->mStep, &matrix, lbl_7F47E5D0);
            PSVEC4Add(before, &matrix, point);
            VecNormalize(&lbl_7F47ED28, &wind);
            PSVEC4Scale(&wind, &wind, 5.0f);
            PSVEC4Scale(&wind, &wind, lbl_7F47E5D0);
            PSVEC4Add(point, &wind, point);
            puff->mAlpha += -puff->mAlpha / (60.0f * Random01() + 40.0f);
            if (puff->mAlpha < 1.0f) {
                sprite->a = 0;
                sprite->mWidth = 0;
                sprite->mHeight = 0;
                gone++;
                puff++;
                point++;
                before++;
                spriteBefore++;
                sprite++;
                continue;
            }
            puff->mPicture[buffer] = puff->mPicture[1 - buffer] + 1;
            if (puff->mPicture[buffer] >= kPictures) {
                puff->mPicture[buffer] = 0;
            }
            puff->mSize += lbl_7F47E5D0 * (4.0f * (10.0f * Random01()));
            puff->mAngle += lbl_7F47E5D0 * (puff->mTurn * RADIANS(6.0f * Random01()));
            if (puff->mSize > 255.0f) {
                puff->mSize = 255.0f;
            }
            if (puff->mAngle > PI / 2.0f) {
                puff->mAngle = -PI / 2.0f;
            }
            if (puff->mAngle < -PI / 2.0f) {
                puff->mAngle = PI / 2.0f;
            }
            sprite->mWidth = puff->mSize * cosf(puff->mAngle);
            sprite->mHeight = puff->mSize * sinf(puff->mAngle);
            u = puff->mPicture[buffer] % 8 * (32.0f * self->mPixelU) + self->mTexture->mU;
            v = puff->mPicture[buffer] / 8 * (64.0f * self->mPixelV) + self->mTexture->mV;
            sprite->u0 = (s32)(4096.0f * u);
            sprite->v0 = (s32)(4096.0f * v);
            sprite->u1 = (s32)(4096.0f * (self->mWidth + u));
            sprite->v1 = (s32)(4096.0f * (self->mHeight + v));
            if (spriteBefore->r - 1 < 0) {
                sprite->r = 0;
            } else {
                sprite->r = spriteBefore->r - 1;
            }
            if (spriteBefore->g - 1 < 0) {
                sprite->g = 0;
            } else {
                sprite->g = spriteBefore->g - 1;
            }
            if (spriteBefore->b - 1 < 0) {
                sprite->b = 0;
            } else {
                sprite->b = spriteBefore->b - 1;
            }
            sprite->a = (s32)puff->mAlpha;
            PSVEC4Scale(&puff->mStep, &puff->mStep, 1.0f / (1.2f + Random01()));
        } else if (self->mFrames > 0.0f) {
            place.x += lbl_7F47E5D0 * (self->mSpread.x * RandomBothWays());
            place.y += lbl_7F47E5D0 * (self->mSpread.y * RandomBothWays());
            place.z += lbl_7F47E5D0 * (self->mSpread.z * RandomBothWays());
            *point = place;
            puff->mAngle = RADIANS(60.0f * RandomBothWays());
            puff->mTurn = 1.5f * RandomBothWays();
            puff->mSize = self->mSize * Random01() + 4.0f;
            puff->mAlpha = self->mAlpha * Random01();
            puff->x20_ = 2.0f;
        } else {
            gone++;
        }
        puff++;
        point++;
        before++;
        sprite++;
        spriteBefore++;
    }
    if (gone >= self->mCount) {
        ActorEnd(self);
    }
    self->mFrames -= lbl_7F47E5D0;
    self->mPlace = place;
}

static void SmokeJetUpdate(SmokeJet* self) {
    self->mUpdate(self);
}

static void SmokeJetEnd(SmokeJet* self) {
    if (self->mPuffs != NULL) {
        MemoryFreeLater(self->mPuffs);
    }
    if (self->mPrim != NULL) {
        self->mPrim = fn_7F1C6BB4(self->mPrim);
    }
    sJets--;
}

static s32 SmokeJetMakePuffs(SmokeJet* self, Prim* prim, Texture* texture) {
    Vec4* point;
    PrimSprite* sprite;
    PrimSprite* sprite2;
    Puff* puff;
    s32 count = self->mCount;
    s32 i;
    Matrix matrix;

    TransformSet(&self->mMatrix);
    TransformMove(&self->mOffset);
    TransformGet2(&matrix);
    self->mPlace = matrix.mRow[3];
    self->mPuffs = GV_AllocMemory(count * sizeof(Puff));
    if (self->mPuffs == NULL) {
        return -1;
    }
    MemClear(self->mPuffs, count * sizeof(Puff));
    puff = self->mPuffs;
    puff->mStep.x = self->mMatrix.mRow[2].x;
    puff->mStep.y = self->mMatrix.mRow[2].y;
    puff->mStep.z = self->mMatrix.mRow[2].z;
    point = prim->mPoints[0];
    sprite = prim->mVertices[0];
    sprite2 = prim->mVertices[1];
    PrimSetTexture(prim, texture);
    prim->mAlpha = 0x48;
    prim->mPriority = 1000;
    self->mPixelU = texture->mScaleU / 255.0f;
    self->mPixelV = texture->mScaleV / 255.0f;
    self->mWidth = 31.0f * self->mPixelU;
    self->mHeight = 63.0f * self->mPixelV;
    self->mPictureStep = 3.0f;
    for (i = 0; i < count; i++) {
        f32 u, v, faster;

        puff->mDelay = i / 4;
        faster = RandomBothWays();
        if (faster < 0.0f) {
            faster = 1.0f - faster;
        } else {
            faster = 1.0f + faster;
        }
        PSVEC4Scale(&self->mMatrix.mRow[1], &puff->mStep, self->mSpeed.z);
        PSVEC4Scale(&puff->mStep, &puff->mStep, faster);
        *point = self->mPlace;
        puff->mPicture[0] = (u32)Random() % kPictures;
        puff->mPicture[1] = puff->mPicture[0];
        /* Without the 4096 for the whole picture: the game's mistake. The first update sets them right. */
        u = puff->mPicture[0] % 8 * (32.0f * self->mPixelU) + self->mTexture->mU;
        v = puff->mPicture[0] / 8 * (64.0f * self->mPixelV) + self->mTexture->mV;
        sprite->u0 = sprite2->u0 = u;
        sprite->v0 = sprite2->v0 = v;
        sprite->u1 = sprite2->u1 = (self->mWidth + u);
        sprite->v1 = sprite2->v1 = (self->mHeight + v);
        sprite->mWidth = sprite2->mWidth = 0;
        sprite->mHeight = sprite2->mHeight = 0;
        sprite->a = sprite2->a = 0;
        sprite2->r = sprite2->g = sprite2->b = 255;
        sprite->r = sprite->g = sprite->b = 255;
        puff++;
        point++;
        sprite2++;
        sprite++;
    }
    memcpy(prim->mPoints[1], prim->mPoints[0], count * sizeof(Vec4));
    return 1;
}

static s32 SmokeJetInit(SmokeJet* self) {
    Prim* prim;
    Texture* texture;

    texture = self->mTexture = TextureFind(0xF7C767);
    prim = self->mPrim = PrimNew(0xA0005, self->mCount, 1, 0);
    if (prim == NULL) {
        self->mPuffs = NULL;
        return -1;
    }
    if (SmokeJetMakePuffs(self, prim, texture) < 0) {
        return -1;
    }
    prim->mHidden |= 0xE000;
    return 0;
}

static void* NewSmokeJet(s32 count, Matrix* at, Vec4* offset, Vec4* speed, s32 frames, Vec4* spread, f32 size, f32 alpha, s32 kind,
                         s32 isNeeded) {
    SmokeJet* self;

    if (!isNeeded && sJets > kMostJets) {
        return NULL;
    }
    self = ActorNew(6, kActorNoLowMemory, sizeof(SmokeJet), 0);
    if (self != NULL) {
        ActorSetFuncs(self, (ActorFunc)SmokeJetUpdate, (ActorFunc)SmokeJetEnd);
        self->mActor.mFlags |= 0x80;
        self->mActor.mSibling = NULL;
        self->mActor.mOwner = NULL;
        self->mActor.mChild = NULL;
        self->mActor.mMessage = ActorDefaultMessage;
        self->mMatrix = *at;
        self->mOffset = *offset;
        self->mSpeed = *speed;
        self->mSpread = *spread;
        self->mFrames = frames;
        self->mSize = size;
        self->mCount = count;
        self->mAlpha = alpha;
        self->mIsNeeded = isNeeded;
        switch (kind) {
        case 1:
            self->mUpdate = SmokeJetDarken;
            break;
        default:
            self->mUpdate = SmokeJetSlow;
            break;
        }
        if (SmokeJetInit(self) < 0) {
            ActorEnd(self);
            return NULL;
        }
        sJets++;
    }
    return self;
}

void* fn_7F2600FC(s32 count, Matrix* at, Vec4* offset, Vec4* speed, s32 frames, f32 size, Vec4* spread, f32 alpha) {
    return NewSmokeJet(count, at, offset, speed, frames, spread, size, alpha, 0, 1);
}

void* fn_7F260124(s32 count, Matrix* at, Vec4* offset, Vec4* speed, s32 frames, f32 size, Vec4* spread, f32 alpha) {
    return NewSmokeJet(count, at, offset, speed, frames, spread, size, alpha, 1, 1);
}

void* fn_7F26014C(s32 count, Matrix* at, Vec4* offset, Vec4* speed, s32 frames, f32 size, Vec4* spread, f32 alpha) {
    return NewSmokeJet(count, at, offset, speed, frames, spread, size, alpha, 1, 0);
}
