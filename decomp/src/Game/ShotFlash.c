#include "Game/ShotFlash.h"
#include "Engine/Actor.h"
#include "Engine/Light.h"
#include "Engine/Prim.h"
#include "Engine/Resource.h"
#include "Engine/System.h"
#include "Game/ShotTracers.h"
#include "Game/StreakMath.h"
#include "Runtime/String.h"
#include "Sdk/MTX.h"

/* Four turned sprites one behind the other along the matrix' z. They flare up, fade and light what is around them. */

enum { kSprites = 4 };

/* What a sprite does: flares up, fades, is dark for a frame, is over. */
enum { kFlares, kFades, kIsDark, kIsOver };

typedef struct ShotFlash {
    Actor mActor;                   /* 0x00 */
    const Matrix* mAt;              /* 0x30 */
    f32 mSize;                      /* 0x34 */
    f32 mColor[4];                  /* 0x38  alpha, blue, green, red */
    s8 mPicture;                    /* 0x48 */
    s8 mStates[kSprites];           /* 0x49 */
    s32 mIsOn;                      /* 0x50 */
    Matrix mMatrix;                 /* 0x54 */
    f32 mStep;                      /* 0x94 */
    f32 mSpeed;                     /* 0x98  1 */
    Prim* mPrim;                    /* 0x9C */
    void* mTracers;                 /* 0xA0 */
    u8 xa4_[0x50];
} ShotFlash;
CHECK_SIZEOF(ShotFlash, 0xF4);

/* The four parts of the picture. */
static f32 kPictures[4][4] = {
    {0.0f, 0.0f, 0.5f, 0.5f},
    {0.5f, 0.0f, 1.0f, 0.5f},
    {0.0f, 0.5f, 0.5f, 1.0f},
    {0.5f, 0.5f, 1.0f, 1.0f},
};

/* One part of the color, a little more or less. */
#define FLICKER(field, n)                       \
    part = self->mColor[n] + RandomWhole(-10, 10); \
    if (part > 255.0f) {                        \
        part = 255.0f;                          \
    }                                           \
    if (part < 0.0f) {                          \
        part = 0.0f;                            \
    }                                           \
    sprite->field = sprite2->field = (s32)part

static void ShotFlashFire(ShotFlash* self, s32 withTracer) {
    s32 i;
    PrimSprite* sprite;
    PrimSprite* sprite2;
    f32* picture;
    f32 angle, size, sine, part;

    TextureFind(0xD7D8A9);
    sprite = self->mPrim->mVertices[0];
    sprite2 = self->mPrim->mVertices[1];
    for (i = 0; i < kSprites; i++) {
        self->mStates[i] = kFlares;
        self->mPicture = RandomWhole(0, 3);
        picture = kPictures[self->mPicture];
        sprite->u0 = sprite2->u0 = (s32)(4096.0f * picture[0]);
        sprite->v0 = sprite2->v0 = (s32)(4096.0f * picture[1]);
        sprite->u1 = sprite2->u1 = (s32)(4096.0f * picture[2]);
        sprite->v1 = sprite2->v1 = (s32)(4096.0f * picture[3]);
        FLICKER(r, 3);
        FLICKER(g, 2);
        FLICKER(b, 1);
        sprite->a = sprite2->a = 48 - i * 12;
        angle = RandomTimes(-314, 314, 0.01f);
        size = RandomWhole(-24, 24);
        sine = sinf(angle);
        size = 200.0f - 40.0f * i + size;
        sine = size * sine;
        sprite->mWidth = sprite2->mWidth = (s32)(self->mSize * sine);
        sprite->mHeight = sprite2->mHeight = (s32)(self->mSize * (size * cosf(angle)));
        sprite++;
        sprite2++;
    }
    if (withTracer && self->mTracers != NULL) {
        ActorSend(self->mTracers, 2, 0);
    }
    self->mIsOn = 1;
}

static void ShotFlashUpdate(ShotFlash* self) {
    s32 i, over;
    Vec4* point;
    PrimSprite* sprite;
    PrimSprite* old;
    s32 buffer;

    self->mStep = lbl_7F47E5D0 * self->mSpeed;
    if (self->mIsOn) {
        self->mPrim->mBuffer ^= 1;
        self->mPrim->mHidden &= ~0x3000;
        buffer = self->mPrim->mBuffer;
        point = self->mPrim->mPoints[buffer];
        sprite = self->mPrim->mVertices[buffer];
        old = self->mPrim->mVertices[1 - buffer];
        over = 0;
        for (i = 0; i < kSprites; i++) {
            VecAlong(point, &self->mMatrix.mRow[3], &self->mMatrix.mRow[2],
                     self->mSize * ((60.0f + 15.0f * (4 - i)) * i));
            point++;
            if (self->mStates[i] == kFades) {
                sprite->a = (s32)(old->a - 56.0f * self->mStep);
                if (sprite->a < 56) {
                    sprite->a = 0;
                    self->mStates[i] = kIsDark;
                }
            } else if (self->mStates[i] == kIsDark) {
                sprite->a = 0;
                self->mStates[i] = kIsOver;
            } else if (self->mStates[i] == kIsOver) {
                sprite->a = 0;
                over++;
            } else {
                sprite->a = (s32)(old->a + 64.0f * self->mStep);
                if (sprite->a > 0x80) {
                    sprite->a = 0x80;
                    self->mStates[i] = kFades;
                }
            }
            sprite++;
            old++;
        }
        if (over >= kSprites) {
            self->mPrim->mHidden |= 0x3000;
            self->mIsOn = 0;
        } else {
            LightAddPoint(&self->mMatrix.mRow[3], 1000.0f, 2000.0f, -1, 0x300);
        }
    }
}

static void ShotFlashEnd(ShotFlash* self) {
    PrimDelete(self->mPrim);
}

static s32 ShotFlashMessage(ShotFlash* self, s32 message, s32 value) {
    switch (message) {
    case 0:
        if (!self->mIsOn) {
            ShotFlashFire(self, 0);
        }
        break;
    case 1:
        if (!self->mIsOn) {
            ShotFlashFire(self, 1);
        }
        break;
    case 2:                         /* how far the tracers fly */
        if (self->mTracers != NULL) {
            ActorSend(self->mTracers, 3, value);
        }
        break;
    case 3:                         /* the tracers do nothing with these two */
        if (self->mTracers != NULL) {
            ActorSend(self->mTracers, 0, value);
        }
        break;
    case 4:
        if (self->mTracers != NULL) {
            ActorSend(self->mTracers, 1, value);
        }
        break;
    case 0x8000:
        PSMTX44Copy((Matrix*)value, &self->mMatrix);
        break;
    default:
        return ActorDefaultMessage(self, message, value);
    }
    return 0;
}

static s32 ShotFlashInit(ShotFlash* self, const Matrix* at, s32 color, s32 tracerColor, f32 size) {
    Prim* prim;
    Vec4* point;
    PrimSprite* sprite;
    Texture* texture;
    s32 i;

    if (at == NULL) {
        return -1;
    }
    self->mAt = at;
    PSMTX44Copy(at, &self->mMatrix);
    ColorToFloats(self->mColor, color, 2);
    texture = TextureFind(0xD7D8A9);
    prim = self->mPrim = PrimNew(0xA0005, 1, kSprites, 0);
    if (prim == NULL) {
        return -1;
    }
    PrimSetTexture(prim, texture);
    prim->mAlpha = 0x48;
    point = prim->mPoints[0];
    sprite = prim->mVertices[0];
    self->mSpeed = 1.0f;
    self->mStep = lbl_7F47E5D0 * self->mSpeed;
    self->mSize = size;
    self->mPicture = RandomWhole(0, 3);
    self->mIsOn = 0;
    for (i = 0; i < kSprites; i++) {
        self->mStates[i] = kFlares;
        *point++ = lbl_7F493220;
        sprite->u0 = (s32)(4096.0f * kPictures[self->mPicture][0]);
        sprite->v0 = (s32)(4096.0f * kPictures[self->mPicture][1]);
        sprite->u1 = (s32)(4096.0f * kPictures[self->mPicture][2]);
        sprite->v1 = (s32)(4096.0f * kPictures[self->mPicture][3]);
        sprite->r = self->mColor[3];
        sprite->g = self->mColor[2];
        sprite->b = self->mColor[1];
        sprite->a = 0;
        sprite->mWidth = 0;
        sprite->mHeight = 0;
        sprite++;
    }
    memcpy(prim->mPoints[1], prim->mPoints[0], kSprites * sizeof(Vec4));
    memcpy(prim->mVertices[1], prim->mVertices[0], kSprites * sizeof(PrimSprite));
    self->mPrim->mHidden |= 0x3000;
    ActorSetMessage(self, (ActorMessageFunc)ShotFlashMessage);
    self->mTracers = NewShotTracers(&self->mMatrix, tracerColor);
    if (self->mTracers == NULL) {
        return -1;
    }
    ActorLink(self, self->mTracers);
    return 1;
}

void* NewShotFlash(const Matrix* at, f32 size, s32 color, s32 tracerColor) {
    ShotFlash* self = ActorNew(9, kActorNoLowMemory, sizeof(ShotFlash), 0);

    if (self != NULL) {
        ActorSetFuncs(self, (ActorFunc)ShotFlashUpdate, (ActorFunc)ShotFlashEnd);
        self->mActor.mFlags |= 0x80;
        self->mActor.mSibling = NULL;
        self->mActor.mOwner = NULL;
        self->mActor.mChild = NULL;
        self->mActor.mMessage = ActorDefaultMessage;
        if (ShotFlashInit(self, at, color, tracerColor, size) < 0) {
            ActorEnd(self);
            return NULL;
        }
    }
    return self;
}
