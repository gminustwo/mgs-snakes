#include "Engine/Actor.h"
#include "Engine/Prim.h"
#include "Engine/System.h"
#include "Engine/Texture.h"
#include "Game/CurveTools.h"
#include "Game/SmokePlume.h"
#include "Game/WindPuffs.h"
#include "Runtime/String.h"

enum { kPuffs = 24 };

#define PUFFS_LIFE 720000.0f        /* frames: more than three hours */

typedef struct WindPuffs {
    Actor mActor;                   /* 0x000 */
    Prim* mPrim;                    /* 0x030 */
    Texture* mTexture;              /* 0x034 */
    f32 mLeft;                      /* 0x038  frames */
    f32 mLife;                      /* 0x03C  the same at first; not used */
    Matrix mPlace;                  /* 0x040 */
    Vec4 mPoints[kPuffs];           /* 0x080  w isn't set */
    f32 mAlphas[kPuffs];            /* 0x200  0: free */
    f32 mSwayX[kPuffs];             /* 0x260  degrees: a wide, slow swing */
    f32 mSwayZ[kPuffs];             /* 0x2C0 */
    f32 mShakeX[kPuffs];            /* 0x320  and a narrow, fast one */
    f32 mShakeZ[kPuffs];            /* 0x380 */
    f32 mClock;                     /* 0x3E0  frames since the last new puff */
    f32 mWait;                      /* 0x3E4  until the next */
    f32 mSpread;                    /* 0x3E8  mm */
    f32 mRed, mGreen, mBlue;        /* 0x3EC */
    f32 mAlpha;                     /* 0x3F8 */
    f32 mSize;                      /* 0x3FC */
    s32 mIsOn;                      /* 0x400 */
} WindPuffs;
CHECK_SIZEOF(WindPuffs, 0x404);

static void WindPuffsMove(WindPuffs* self) {
    s32 i;
    u16 swayX, swayZ, shakeX, shakeZ;
    f32 windX, windY, windZ;

    windX = 0.3f * lbl_7F47ED28.x * lbl_7F47E5D0;
    windY = 0.3f * lbl_7F47ED28.y * lbl_7F47E5D0;
    windZ = 0.3f * lbl_7F47ED28.z * lbl_7F47E5D0;
    for (i = 0; i < kPuffs; i++) {
        self->mPoints[i].y += 10.0f * lbl_7F47E5D0;
        self->mSwayX[i] += 2.0f * lbl_7F47E5D0;
        self->mSwayZ[i] += 2.0f * lbl_7F47E5D0;
        swayX = self->mSwayX[i];
        swayZ = self->mSwayZ[i];
        self->mPoints[i].x += 20.0f * SinDegrees(&swayX);
        self->mPoints[i].z += 20.0f * SinDegrees(&swayZ);
        self->mSwayX[i] = swayX;
        self->mSwayZ[i] = swayZ;
        self->mShakeX[i] += 10.0f * lbl_7F47E5D0;
        self->mShakeZ[i] += 10.0f * lbl_7F47E5D0;
        shakeX = self->mShakeX[i];
        shakeZ = self->mShakeZ[i];
        self->mPoints[i].x += 5.0f * SinDegrees(&shakeX);
        self->mPoints[i].z += 5.0f * SinDegrees(&shakeZ);
        self->mShakeX[i] = shakeX;
        self->mShakeZ[i] = shakeZ;
        self->mPoints[i].x += windX;
        self->mPoints[i].y += windY;
        self->mPoints[i].z += windZ;
        self->mAlphas[i] -= self->mAlpha / 128.0f * lbl_7F47E5D0;
        if (self->mAlphas[i] < 0.0f) {
            self->mAlphas[i] = 0.0f;
        }
    }
}

static void WindPuffsUpdate(WindPuffs* self) {
    PrimSprite* sprite;
    Vec4* point;
    s32 i, buffer;

    self->mPrim->mBuffer ^= 1;
    buffer = self->mPrim->mBuffer;
    self->mClock += lbl_7F47E5D0;
    if (self->mClock >= self->mWait && self->mIsOn) {
        self->mClock = 0.0f;
        self->mWait = RandomBelow(10) + 5;
        for (i = 0; i < kPuffs; i++) {
            if (self->mAlphas[i] == 0.0f) {
                self->mAlphas[i] = self->mAlpha;
                self->mPoints[i].x = self->mSpread * RandomBothWays() + self->mPlace.mRow[3].x;
                self->mPoints[i].y = self->mSpread * RandomBothWays() + self->mPlace.mRow[3].y;
                self->mPoints[i].z = self->mSpread * RandomBothWays() + self->mPlace.mRow[3].z;
                self->mSwayX[i] = RandomDegrees();
                self->mSwayZ[i] = RandomDegrees();
                self->mShakeX[i] = RandomDegrees();
                self->mShakeZ[i] = RandomDegrees();
                break;
            }
        }
    }
    WindPuffsMove(self);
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
    self->mLeft -= lbl_7F47E5D0;
    if (self->mLeft <= 0.0f) {
        ActorEnd(self);
    }
}

static void WindPuffsEnd(WindPuffs* self) {
    self->mPrim = EffectPrimEnd(self->mPrim);
}

static s32 WindPuffsInit(WindPuffs* self, const Matrix* place, u32 color, f32 size, f32 spread) {
    s32 i;

    self->mLife = self->mLeft = PUFFS_LIFE;
    self->mPlace = *place;
    for (i = 0; i < kPuffs; i++) {
        self->mPoints[i].x = place->mRow[3].x;
        self->mPoints[i].y = place->mRow[3].y;
        self->mPoints[i].z = place->mRow[3].z;
        self->mAlphas[i] = 0.0f;
        self->mSwayX[i] = 0.0f;
        self->mSwayZ[i] = 0.0f;
    }
    self->mClock = 0.0f;
    self->mWait = 0.0f;
    self->mSpread = spread;
    self->mSize = 12.5f * size;
    self->mRed = (s32)(color & 0xFF);
    self->mGreen = (s32)(0xFF & color >> 8);
    self->mBlue = (s32)(0xFF & color >> 16);
    self->mAlpha = (s32)(color >> 24);
    self->mIsOn = 1;
    return 0;
}

static s32 WindPuffsMakeVertices(Prim* prim, Texture* texture, WindPuffs* self) {
    Vec4* point;
    PrimSprite* sprite;
    s32 i;
    f32 angle;

    prim->mPriority = 0;
    PrimSetTexture(prim, texture);
    prim->mAlpha = 0x48;
    point = prim->mPoints[0];
    sprite = prim->mVertices[0];
    for (i = 0; i < kPuffs; i++) {
        point->x = 0.0f;
        point->y = 0.0f;
        point->z = 0.0f;
        angle = 6.2831874f * Random01();
        sprite->mWidth = self->mSize * cosf(angle);
        sprite->mHeight = self->mSize * sinf(angle);
        sprite->u0 = 0;
        sprite->v0 = 0;
        sprite->u1 = 0xE66;
        sprite->v1 = 0xE66;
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

static s32 WindPuffsMakePrim(WindPuffs* self) {
    Prim* prim;
    Texture* texture;

    prim = self->mPrim = PrimNew(0xA0005, kPuffs, 1, 0);
    if (prim == NULL) {
        return -1;
    }
    texture = self->mTexture = TextureFind(0x68CB18);
    if (texture == NULL) {
        return -1;
    }
    WindPuffsMakeVertices(prim, texture, self);
    prim->mFlags |= 0xE000;
    return 0;
}

static s32 WindPuffsMessage(WindPuffs* self, s32 message, s32 value) {
    s32* values = (s32*)value;
    s32 r, g, b, a;

    switch (message) {
        case 2:
            r = values[1];
            g = values[2];
            b = values[3];
            a = values[4] * 2;
            if (r > 255) {
                r = 255;
            } else if (r < 0) {
                r = 0;
            }
            if (g > 255) {
                g = 255;
            } else if (g < 0) {
                g = 0;
            }
            if (b > 255) {
                b = 255;
            } else if (b < 0) {
                b = 0;
            }
            if (a > 255) {
                a = 255;
            } else if (a < 0) {
                a = 0;
            }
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
            return ActorDefaultMessage(self, message, value);
    }
    return 0;
}

void* NewWindPuffs(const Matrix* place, u32 color, f32 size, f32 spread) {
    WindPuffs* self = ActorNew(6, kActorNoLowMemory, sizeof(WindPuffs), 0);

    if (self != NULL) {
        ActorSetFuncs(self, (ActorFunc)WindPuffsUpdate, (ActorFunc)WindPuffsEnd);
        self->mActor.mFlags |= 0x80;
        self->mActor.mSibling = NULL;
        self->mActor.mOwner = NULL;
        self->mActor.mChild = NULL;
        self->mActor.mMessage = ActorDefaultMessage;
        if (WindPuffsInit(self, place, color, size, spread) < 0) {
            return NULL;
        }
        if (WindPuffsMakePrim(self) < 0) {
            ActorEnd(self);
            return NULL;
        }
        ActorSetMessage(self, (ActorMessageFunc)WindPuffsMessage);
    }
    return self;
}
