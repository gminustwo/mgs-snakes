#include "Engine/Actor.h"
#include "Engine/Prim.h"
#include "Engine/System.h"
#include "Engine/Texture.h"
#include "Game/CurveTools.h"
#include "Game/SmokeHaze.h"
#include "Game/SmokePlume.h"
#include "Runtime/String.h"

/* Smoke that keeps rising around a place: 64 puffs, up to two new ones a frame. Each comes within 12 frames, goes in 21, sways and drifts with
   the wind. Its color can be changed, and it can stop making new ones, by messages. */

enum { kPuffs = 64, kPictures = 30, kPicturesInRow = 8 };

typedef struct SmokeHaze {
    Actor mActor;                   /* 0x000 */
    Prim* mPrim;                    /* 0x030 */
    Texture* mTexture;              /* 0x034 */
    s32 mLife;                      /* 0x038  frames that are left, */
    s32 mWholeLife;                 /* 0x03C  and at the start: 200 minutes */
    Matrix mPlace;                  /* 0x040 */
    Vec4 mPoints[kPuffs];           /* 0x080  w isn't set */
    f32 mAlphas[kPuffs];            /* 0x480 */
    s8 mComes[kPuffs];              /* 0x580  0: it goes */
    f32 mSwayX[kPuffs];             /* 0x5C0  degrees */
    f32 mSwayZ[kPuffs];             /* 0x6C0 */
    f32 mPictures[kPuffs];          /* 0x7C0  of the film */
    s8 mTurned[kPuffs];             /* 0x8C0  1: its picture lies on its side (a guess) */
    f32 mWait;                      /* 0x900  frames since the last new ones, */
    f32 mPause;                     /* 0x904  and how many it takes */
    f32 mRange;                     /* 0x908  mm around the place */
    f32 mRed, mGreen, mBlue;        /* 0x90C */
    f32 mAlpha;                     /* 0x918  the most */
    f32 mSize;                      /* 0x91C  mm */
    u8 x920_[8];
    s32 mIsOn;                      /* 0x928  new puffs come */
} SmokeHaze;
CHECK_SIZEOF(SmokeHaze, 0x92C);

static void SmokeHazeMove(SmokeHaze* self) {
    s32 i;
    f32 windX = 0.3f * lbl_7F47ED28.x * lbl_7F47E5D0;
    f32 windY = 0.3f * lbl_7F47ED28.y * lbl_7F47E5D0;
    f32 windZ = 0.3f * lbl_7F47ED28.z * lbl_7F47E5D0;
    u16 swayX, swayZ;

    for (i = 0; i < kPuffs; i++) {
        self->mPoints[i].y += 25.0f * lbl_7F47E5D0;
        self->mSwayX[i] += 2.0f * lbl_7F47E5D0;
        self->mSwayZ[i] += 2.0f * lbl_7F47E5D0;
        swayX = (s32)self->mSwayX[i];
        swayZ = (s32)self->mSwayZ[i];
        self->mPoints[i].x += 5.0f * lbl_7F47E5D0 * SinDegrees(&swayX);
        self->mPoints[i].z += 5.0f * lbl_7F47E5D0 * SinDegrees(&swayZ);
        self->mSwayX[i] = swayX;
        self->mSwayZ[i] = swayZ;
        self->mPoints[i].x += windX;
        self->mPoints[i].y += windY;
        self->mPoints[i].z += windZ;
        if (self->mComes[i]) {
            self->mAlphas[i] += self->mAlpha / 12.0f * lbl_7F47E5D0;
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

static void SmokeHazeUpdate(SmokeHaze* self) {
    s32 i, buffer;
    PrimSprite* sprite;
    Vec4* point;
    s32 made;
    Texture* texture = self->mTexture;
    f32 u, v, pixelU, pixelV, width, height;

    self->mPrim->mBuffer ^= 1;
    buffer = self->mPrim->mBuffer;
    self->mWait += lbl_7F47E5D0;
    if (self->mWait >= self->mPause && self->mIsOn) {
        self->mWait = 0.0f;
        self->mPause = 1.0f;
        made = 0;
        for (i = 0; i < kPuffs; i++) {
            if (self->mAlphas[i] == 0.0f) {
                made++;
                self->mComes[i] = 1;
                self->mAlphas[i] = 0.01f;
                self->mPoints[i].x = self->mPlace.mRow[3].x + self->mRange * RandomBothWays();
                self->mPoints[i].y = self->mPlace.mRow[3].y + self->mRange * RandomBothWays();
                self->mPoints[i].z = self->mPlace.mRow[3].z + self->mRange * RandomBothWays();
                self->mSwayX[i] = RandomDegrees();
                self->mSwayZ[i] = RandomDegrees();
            }
            if (made >= 2) {
                break;
            }
        }
    }
    SmokeHazeMove(self);
    sprite = self->mPrim->mVertices[buffer];
    point = self->mPrim->mPoints[buffer];
    for (i = 0; i < kPuffs; i++) {
        point->x = self->mPoints[i].x;
        point->y = self->mPoints[i].y;
        point->z = self->mPoints[i].z;
        self->mPictures[i] += lbl_7F47E5D0;
        if (self->mPictures[i] >= (f32)kPictures) {
            self->mPictures[i] = 0.0f;
        }
        u = (s32)self->mPictures[i] % kPicturesInRow * (32.0f * (pixelU = texture->mScaleU / 255.0f)) + texture->mU;
        v = (s32)self->mPictures[i] / kPicturesInRow * (64.0f * (pixelV = texture->mScaleV / 255.0f)) + texture->mV;
        width = 31.0f * pixelU;
        height = 63.0f * pixelV;
        if (!self->mTurned[i]) {
            sprite->u0 = ToTexCoord(u);
            sprite->v0 = ToTexCoord(v);
            sprite->u1 = ToTexCoord(width + u);
            sprite->v1 = ToTexCoord(height + v);
        } else {
            sprite->u0 = ToTexCoord(u);
            sprite->v0 = ToTexCoord(height + v);
            sprite->u1 = ToTexCoord(width + u);
            sprite->v1 = ToTexCoord(v);
        }
        sprite->a = self->mAlphas[i];
        sprite->r = self->mRed;
        sprite->g = self->mGreen;
        sprite->b = self->mBlue;
        point++;
        sprite++;
    }
    self->mLife--;
    if (self->mLife <= 0) {
        ActorEnd(self);
    }
}

static void SmokeHazeEnd(SmokeHaze* self) {
    self->mPrim = EffectPrimEnd(self->mPrim);
}

static s32 SmokeHazeInit(SmokeHaze* self, const Matrix* place, u32 color, f32 size, f32 range) {
    s32 i;

    self->mLife = 12 * 60000;
    self->mWholeLife = 12 * 60000;
    self->mPlace = *place;
    for (i = 0; i < kPuffs; i++) {
        self->mPoints[i].x = place->mRow[3].x;
        self->mPoints[i].y = place->mRow[3].y;
        self->mPoints[i].z = place->mRow[3].z;
        self->mAlphas[i] = 0.0f;
        self->mSwayX[i] = 0.0f;
        self->mSwayZ[i] = 0.0f;
        self->mComes[i] = 0;
        self->mPictures[i] = RandomBelow(kPictures);
        self->mTurned[i] = RandomBelow(2);
    }
    self->mWait = 0.0f;
    self->mPause = 0.0f;
    self->mRange = range;
    self->mSize = 100.0f * size;
    self->mRed = (s32)(color & 0xFF);
    self->mGreen = (s32)(color >> 8 & 0xFF);
    self->mBlue = (s32)(color >> 16 & 0xFF);
    self->mAlpha = (s32)(color >> 24);
    self->mIsOn = 1;
    return 0;
}

static s32 SmokeHazeMakeVertices(Prim* prim, Texture* texture, SmokeHaze* self) {
    Vec4* point;
    PrimSprite* sprite;
    s32 i;

    prim->mPriority = 0;
    PrimSetTexture(prim, texture);
    prim->mAlpha = 0x48;
    point = prim->mPoints[0];
    sprite = prim->mVertices[0];
    for (i = 0; i < kPuffs; i++) {
        point->x = 0.0f;
        point->y = 0.0f;
        point->z = 0.0f;
        sprite->mWidth = self->mSize;
        sprite->mHeight = self->mSize;
        sprite->u0 = 0;
        sprite->v0 = 0;
        sprite->u1 = 0x1000;
        sprite->v1 = 0x1000;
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

static s32 SmokeHazeMakePrim(SmokeHaze* self) {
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
    SmokeHazeMakeVertices(prim, texture, self);
    prim->mFlags |= 0xE000;
    return 0;
}

#define CLAMP_BYTE(x)     \
    if (x > 255) {        \
        x = 255;          \
    } else if (x < 0) {   \
        x = 0;            \
    }

/* 1: another color, words[1] to [4], alpha of 128. 4: new puffs come, 5: no more. */
static s32 SmokeHazeMessage(SmokeHaze* self, s32 message, s32* words) {
    s32 r, g, b, a;

    switch (message) {
    case 1:
        r = words[1];
        g = words[2];
        b = words[3];
        a = words[4] * 2;
        CLAMP_BYTE(r);
        CLAMP_BYTE(g);
        CLAMP_BYTE(b);
        CLAMP_BYTE(a);
        self->mRed = r;
        self->mGreen = g;
        self->mBlue = b;
        self->mAlpha = a;
        break;
    case 4:
        self->mIsOn = 1;
        break;
    case 5:
        self->mIsOn = 0;
        break;
    default:
        return ActorDefaultMessage(self, message, (s32)words);
    }
    return 0;
}

void* NewSmokeHaze(const Matrix* place, u32 color, f32 size, f32 range) {
    SmokeHaze* self = ActorNew(6, kActorNoLowMemory, sizeof(SmokeHaze), 0);

    if (self != NULL) {
        ActorSetFuncs(self, (ActorFunc)SmokeHazeUpdate, (ActorFunc)SmokeHazeEnd);
        self->mActor.mFlags |= 0x80;
        self->mActor.mSibling = NULL;
        self->mActor.mOwner = NULL;
        self->mActor.mChild = NULL;
        self->mActor.mMessage = ActorDefaultMessage;
        if (SmokeHazeInit(self, place, color, size, range) < 0) {
            return NULL;
        }
        if (SmokeHazeMakePrim(self) < 0) {
            ActorEnd(self);
            return NULL;
        }
        ActorSetMessage(self, (ActorMessageFunc)SmokeHazeMessage);
    }
    return self;
}
