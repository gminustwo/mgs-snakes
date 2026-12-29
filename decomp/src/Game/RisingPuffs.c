#include "Engine/Actor.h"
#include "Engine/Prim.h"
#include "Engine/System.h"
#include "Engine/Texture.h"
#include "Game/CurveTools.h"
#include "Game/RisingPuffs.h"
#include "Game/SmokePlume.h"
#include "Runtime/String.h"

/* Smoke that keeps rising from a place, six puffs at most: Game/SmokeWisps.c with new puffs in place of those that are gone. */

#define PI 3.1415937f                /* so in the game */

enum { kPuffs = 6, kPictures = 30, kPicturesInRow = 8 };

typedef struct RisingPuffs {
    Actor mActor;                   /* 0x000 */
    Prim* mPrim;                    /* 0x030 */
    Texture* mTexture;              /* 0x034 */
    Matrix mPlace;                  /* 0x038 */
    Vec4 mPoints[kPuffs];           /* 0x078  w isn't set */
    f32 mAlphas[kPuffs];            /* 0x0D8  0: free */
    s8 mComes[kPuffs];              /* 0x0F0  0: it goes */
    f32 mSwayX[kPuffs];             /* 0x0F8  degrees */
    f32 mSwayZ[kPuffs];             /* 0x110 */
    f32 mTime;                      /* 0x128  since the last new one */
    f32 mWait;                      /* 0x12C  until the next */
    f32 mSpread;                    /* 0x130  mm */
    f32 mRed, mGreen, mBlue;        /* 0x134 */
    f32 mAlpha;                     /* 0x140  the most */
    f32 mSize;                      /* 0x144  mm */
    s32 mIsOn;                      /* 0x148 */
} RisingPuffs;
CHECK_SIZEOF(RisingPuffs, 0x14C);

/* What the function was for isn't known: a scene calls it (Game/SceneStarts.c). It may have been a file of its own. */
s32 fn_7F403CD8(void) {
    return 0;
}

static void RisingPuffsMove(RisingPuffs* self) {
    s32 i;
    f32 driftX = 0.3f * lbl_7F47ED28.x * lbl_7F47E5D0;
    f32 driftY = 0.3f * lbl_7F47ED28.y * lbl_7F47E5D0;
    f32 driftZ = 0.3f * lbl_7F47ED28.z * lbl_7F47E5D0;

    for (i = 0; i < kPuffs; i++) {
        u16 swayX, swayZ;

        self->mPoints[i].y += 20.0f * lbl_7F47E5D0;
        self->mSwayX[i] += 4.0f * lbl_7F47E5D0;
        self->mSwayZ[i] += 4.0f * lbl_7F47E5D0;
        swayX = self->mSwayX[i];
        swayZ = self->mSwayZ[i];
        self->mPoints[i].x += 10.0f * lbl_7F47E5D0 * SinDegrees(&swayX);
        self->mPoints[i].z += 10.0f * lbl_7F47E5D0 * SinDegrees(&swayZ);
        self->mSwayX[i] = swayX;
        self->mSwayZ[i] = swayZ;
        self->mPoints[i].x += driftX;
        self->mPoints[i].y += driftY;
        self->mPoints[i].z += driftZ;
        if (self->mComes[i]) {
            self->mAlphas[i] += self->mAlpha / 25.6f * lbl_7F47E5D0;
            if (self->mAlphas[i] > self->mAlpha) {
                self->mAlphas[i] = self->mAlpha;
                self->mComes[i] = 0;
            }
        } else {
            self->mAlphas[i] -= self->mAlpha / 21.0f * lbl_7F47E5D0;
            if (self->mAlphas[i] < 0.0f) {
                self->mAlphas[i] = 0.0f;
            }
        }
    }
}

static void RisingPuffsUpdate(RisingPuffs* self) {
    PrimSprite* sprite;
    Vec4* point;
    s32 i, buffer;

    self->mPrim->mBuffer ^= 1;
    buffer = self->mPrim->mBuffer;
    self->mTime += lbl_7F47E5D0;
    if (self->mTime >= self->mWait && self->mIsOn) {
        self->mTime = 0.0f;
        self->mWait = RandomBelow(10) + 5;
        for (i = 0; i < kPuffs; i++) {
            if (0.0f == self->mAlphas[i]) {
                self->mComes[i] = 1;
                self->mAlphas[i] = 0.01f;
                self->mPoints[i].x = self->mPlace.mRow[3].x + self->mSpread * RandomBothWays();
                self->mPoints[i].y = self->mPlace.mRow[3].y + self->mSpread * Random01();
                self->mPoints[i].z = self->mPlace.mRow[3].z + self->mSpread * RandomBothWays();
                self->mSwayX[i] = RandomDegrees();
                self->mSwayZ[i] = RandomDegrees();
                break;
            }
        }
    }
    RisingPuffsMove(self);
    sprite = self->mPrim->mVertices[buffer];
    point = self->mPrim->mPoints[buffer];
    for (i = 0; i < kPuffs; i++) {
        point->x = self->mPoints[i].x;
        point->y = self->mPoints[i].y;
        point->z = self->mPoints[i].z;
        point++;
        sprite->a = self->mAlphas[i];
        sprite->r = self->mRed;
        sprite->g = self->mGreen;
        sprite->b = self->mBlue;
        sprite++;
    }
}

static void RisingPuffsEnd(RisingPuffs* self) {
    self->mPrim = EffectPrimEnd(self->mPrim);
}

static s32 RisingPuffsInit(RisingPuffs* self, const Matrix* place, u32 color, f32 size, f32 spread) {
    s32 i;

    self->mPlace = *place;
    for (i = 0; i < kPuffs; i++) {
        self->mPoints[i].x = place->mRow[3].x;
        self->mPoints[i].y = place->mRow[3].y;
        self->mPoints[i].z = place->mRow[3].z;
        self->mAlphas[i] = 0.0f;
        self->mSwayX[i] = 0.0f;
        self->mSwayZ[i] = 0.0f;
        self->mComes[i] = 0;
    }
    self->mTime = 0.0f;
    self->mWait = 0.0f;
    self->mSpread = spread;
    self->mSize = 500.0f * size;
    self->mRed = (s32)(color & 0xFF);
    self->mGreen = (s32)(color >> 8 & 0xFF);
    self->mBlue = (s32)(color >> 16 & 0xFF);
    self->mAlpha = (s32)(color >> 24);
    self->mIsOn = 1;
    return 0;
}

static s32 RisingPuffsMakeVertices(Prim* prim, Texture* texture, RisingPuffs* self, s32 isDark) {
    Vec4* point;
    PrimSprite* sprite;
    s32 i;
    f32 angle, u, v, picture, width, height;

    prim->mPriority = 0;
    PrimSetTexture(prim, texture);
    if (isDark) {
        prim->mAlpha = 0x42;
    } else {
        prim->mAlpha = 0x44;
    }
    point = prim->mPoints[0];
    sprite = prim->mVertices[0];
    for (i = 0; i < kPuffs; i++) {
        point->x = 0.0f;
        point->y = 0.0f;
        point->z = 0.0f;
        angle = 2.0f * PI * Random01();
        sprite->mWidth = self->mSize * cosf(angle);
        sprite->mHeight = self->mSize * sinf(angle);
        picture = RandomBelow(kPictures);
        u = (s32)picture % kPicturesInRow * (32.0f * (texture->mScaleU / 255.0f)) + texture->mU;
        v = (s32)picture / kPicturesInRow * (64.0f * (texture->mScaleV / 255.0f)) + texture->mV;
        width = 31.0f * (texture->mScaleU / 255.0f);
        height = 63.0f * (texture->mScaleV / 255.0f);
        sprite->u0 = ToTexCoord(u);
        sprite->v0 = ToTexCoord(v);
        sprite->u1 = ToTexCoord(width + u);
        sprite->v1 = ToTexCoord(height + v);
        sprite->r = self->mRed;
        sprite->g = self->mGreen;
        sprite->b = self->mBlue;
        sprite->a = self->mAlpha;
        point++;
        sprite++;
    }
    memcpy(prim->mPoints[1], prim->mPoints[0], kPuffs * sizeof(Vec4));
    memcpy(prim->mVertices[1], prim->mVertices[0], kPuffs * sizeof(PrimSprite));
    return 1;
}

static s32 RisingPuffsMakePrim(RisingPuffs* self, s32 isDark) {
    Prim* prim;
    Texture* texture;

    prim = self->mPrim = PrimNew(0xA0005, kPuffs, 1, 0);
    if (prim == NULL) {
        return -1;
    }
    texture = self->mTexture = TextureFind(0xF7C767);
    if (texture == NULL) {
        return -1;
    }
    RisingPuffsMakeVertices(prim, texture, self, isDark);
    prim->mFlags |= 0xE000;
    return 0;
}

#define CLAMP_BYTE(x) \
    if (x > 255) {    \
        x = 255;      \
    } else if (x < 0) { \
        x = 0;        \
    }

static s32 RisingPuffsMessage(RisingPuffs* self, s32 message, s32 value) {
    s32 r, g, b, a;

    switch (message) {
    case kPuffsColor:
        r = ((s32*)value)[1];
        g = ((s32*)value)[2];
        b = ((s32*)value)[3];
        a = ((s32*)value)[4] * 2;
        CLAMP_BYTE(r);
        CLAMP_BYTE(g);
        CLAMP_BYTE(b);
        CLAMP_BYTE(a);
        self->mRed = r;
        self->mGreen = g;
        self->mBlue = b;
        self->mAlpha = a;
        break;
    case kPuffsOn:
        self->mIsOn = 1;
        break;
    case kPuffsOff:
        self->mIsOn = 0;
        break;
    default:
        return ActorDefaultMessage(self, message, value);
    }
    return 0;
}

void* NewRisingPuffs(const Matrix* place, u32 color, s32 isDark, f32 size, f32 spread) {
    RisingPuffs* self = ActorNew(6, kActorNoLowMemory, sizeof(RisingPuffs), 0);

    if (self != NULL) {
        ActorSetFuncs(self, (ActorFunc)RisingPuffsUpdate, (ActorFunc)RisingPuffsEnd);
        self->mActor.mFlags |= 0x80;
        self->mActor.mSibling = NULL;
        self->mActor.mOwner = NULL;
        self->mActor.mChild = NULL;
        self->mActor.mMessage = ActorDefaultMessage;
        if (RisingPuffsInit(self, place, color, size, spread) < 0) {
            return NULL;
        }
        if (RisingPuffsMakePrim(self, isDark) < 0) {
            ActorEnd(self);
            return NULL;
        }
        ActorSetMessage(self, (ActorMessageFunc)RisingPuffsMessage);
    }
    return self;
}
