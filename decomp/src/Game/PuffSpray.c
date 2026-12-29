#include "Game/PuffSpray.h"
#include "Engine/Actor.h"
#include "Engine/Matrix.h"
#include "Engine/Prim.h"
#include "Engine/Resource.h"
#include "Engine/System.h"
#include "Game/FineSpray.h"
#include "Game/PairMath.h"
#include "Game/StreakMath.h"
#include "Runtime/String.h"
#include "Sdk/MTX.h"

enum { kPuffs = 64 };

/* What a puff does: comes, fades, is dark for a frame, is over. */
enum { kComes, kFades, kIsGone, kIsOver };

typedef struct PuffSpray {
    Actor mActor;                   /* 0x000 */
    const Matrix* mAt;              /* 0x030 */
    s32 mColor;                     /* 0x034 */
    f32 mLife;                      /* 0x038  0 to 1: how fast their alphas change */
    f32 mColors[4];                 /* 0x03C  alpha, blue, green, red */
    f32 mSize;                      /* 0x04C */
    Vec4 mWind;                     /* 0x050 */
    s8 mHasStarted;                 /* 0x060 */
    s8 mStates[kPuffs];             /* 0x061 */
    s16 mAngles[kPuffs];            /* 0x0A2 */
    s16 mSpins[kPuffs];             /* 0x122 */
    f32 mTime;                      /* 0x1A4  0 to 1 */
    f32 mTotal;                     /* 0x1A8 */
    f32 mStep;                      /* 0x1AC */
    f32 mSpeed;                     /* 0x1B0  1 */
    f32 mSizes[kPuffs];             /* 0x1B4 */
    f32 mAlphas[kPuffs];            /* 0x2B4 */
    f32 mFades[kPuffs];             /* 0x3B4 */
    Vec4 mMoves[kPuffs];            /* 0x4B4 */
    Vec4 mWinds[kPuffs];            /* 0x8B4  each takes a little more or less of mWind */
    Matrix mMatrix;                 /* 0xCB4 */
    Prim* mPrim;                    /* 0xCF4 */
    void* mFine;                    /* 0xCF8 */
    Vec4 mWay;                      /* 0xCFC  only for the functions' own use */
    u8 xd0c_[0x40];
} PuffSpray;
CHECK_SIZEOF(PuffSpray, 0xD4C);

static s32 PuffSprayStart(PuffSpray* self) {
    u8 r, g, b;
    s32 far, fast, least, most;
    Prim* prim;
    s8* state;
    s16* angle;
    s16* spin;
    s32 i;
    f32* alpha;
    f32* fade;
    f32* size;
    Vec4* move;
    Vec4* wind;
    Vec4* place;
    Vec4* way;
    Vec4* point;
    PrimSprite* sprite;
    Texture* texture;
    s32 a;

    texture = TextureFind(0x88909E);
    prim = self->mPrim = PrimNew(0xE0005, 1, kPuffs, 0);
    if (prim == NULL) {
        return -1;
    }
    PrimSetTexture(prim, texture);
    prim->mAlpha = 0x44;
    point = prim->mPoints[0];
    sprite = prim->mVertices[0];
    r = self->mColors[3];
    g = self->mColors[2];
    b = self->mColors[1];
    a = self->mColors[0];           /* not used */
    fast = 500.0f * self->mSize;
    far = 4500.0f * self->mSize;
    least = 40.0f * self->mSize;
    most = 80.0f * self->mSize;
    self->mTime = 0.0f;
    self->mTotal = 0.0f;
    move = self->mMoves;
    wind = self->mWinds;
    state = self->mStates;
    alpha = self->mAlphas;
    fade = self->mFades;
    angle = self->mAngles;
    size = self->mSizes;
    spin = self->mSpins;
    place = &self->mMatrix.mRow[3];
    way = &self->mMatrix.mRow[2];
    for (i = 0; i < kPuffs; i++) {
        *state = kComes;
        VecsScatter(&self->mWay, way, 50, 1, RandomTimes(0, far, 0.1f));
        PairAdd(point, place, &self->mWay);
        point->w = 1.0f;
        point++;
        sprite->u0 = 0;
        sprite->v0 = 0;
        sprite->u1 = 0x1000;
        sprite->v1 = 0x1000;
        sprite->r = r;
        sprite->g = g;
        sprite->b = b;
        sprite->a = 0;
        *alpha = 0.0f;
        *fade = self->mLife * RandomTimes(10, 20, 0.01f);
        *spin = 4096.0f * RandomTimes(-500, 500, 0.01f) / 360.0f;
        *angle = RandomWhole(0, 0x1000);
        *size = RandomWhole(least, most);
        sprite->mWidth = 0;
        sprite->mHeight = 0;
        sprite++;
        VecsScatter(move, way, 1800, 1, RandomTimes(0, fast, 0.1f));
        move->w = 0.0f;
        PSVECScale(&self->mWind, wind, RandomTimes(70, 130, 0.01f));
        wind->w = 0.0f;
        move++;
        wind++;
        state++;
        alpha++;
        fade++;
        angle++;
        size++;
        spin++;
    }
    memcpy(prim->mPoints[1], prim->mPoints[0], kPuffs * sizeof(Vec4));
    memcpy(prim->mVertices[1], prim->mVertices[0], kPuffs * sizeof(PrimSprite));
    self->mPrim->mHidden |= 0x3000;
    self->mFine = NewFineSpray(&self->mMatrix, self->mSize, self->mColor, &self->mWind, self->mLife);
    if (self->mFine == NULL) {
        return -1;
    }
    return 1;
}

static void PuffSprayUpdate(PuffSpray* self) {
    Vec4 way;
    s8* state;
    s16* spin;
    s16* angle;
    s32 i, over;
    f32* alpha;
    f32* fade;
    f32* size;
    Vec4* point;
    Vec4* old;
    Vec4* move;
    Vec4* wind;
    PrimSprite* sprite;
    s32 buffer;
    f32 step, rise, most, grow, first;

    if (self->mHasStarted) {
        self->mStep = lbl_7F47E5D0 * self->mSpeed;
        self->mPrim->mBuffer ^= 1;
        self->mPrim->mHidden &= ~0x3000;
        buffer = self->mPrim->mBuffer;
        point = self->mPrim->mPoints[buffer];
        old = self->mPrim->mPoints[1 - buffer];
        sprite = self->mPrim->mVertices[buffer];
        step = self->mStep;
        rise = 5.0f * self->mLife * step;
        most = 10.0f * self->mLife;
        grow = 1.03f * self->mSize * step;
        first = 5.0f * step;
        move = self->mMoves;
        wind = self->mWinds;
        state = self->mStates;
        alpha = self->mAlphas;
        fade = self->mFades;
        angle = self->mAngles;
        size = self->mSizes;
        spin = self->mSpins;
        over = 0;
        for (i = 0; i < kPuffs; i++) {
            PSVECScale(move, &self->mWay, self->mStep);
            PairAdd(point, old, &self->mWay);
            if (self->mTotal <= first && self->mTime >= step) {
                PSVECScale(move, move, 0.6f);
            }
            PSVECScale(wind, &way, self->mStep);
            PairAdd(point, point, &way);
            point->w = 1.0f;
            point++;
            old++;
            if (*state == kFades) {
                *alpha -= *fade * self->mStep;
                if (*alpha < 0.0f) {
                    *alpha = 0.0f;
                    *state = kIsGone;
                }
                sprite->a = *alpha;
            } else if (*state == kIsGone) {
                sprite->a = 0;
                *state = kIsOver;
            } else if (*state == kIsOver) {
                sprite->a = 0;
                over++;
            } else {
                *alpha += rise;
                if (*alpha > most) {
                    *alpha = most;
                    *state = kFades;
                }
                sprite->a = *alpha;
            }
            *angle += (s32)(*spin * self->mStep);
            *angle &= 0xFFF;
            *size += grow;
            sprite->mWidth = *size * fn_7F22F6C4(*angle);
            sprite->mHeight = *size * fn_7F22F6C4(*angle + 0x400);
            sprite++;
            move++;
            wind++;
            state++;
            alpha++;
            fade++;
            angle++;
            size++;
            spin++;
        }
        if (self->mTime >= 1.0f) {
            self->mTime = 0.0f;
        }
        self->mTime += self->mStep;
        self->mTotal += self->mStep;
        if (over >= kPuffs) {
            ActorEnd(self);
        }
    }
}

static void PuffSprayEnd(PuffSpray* self) {
    PrimDelete(self->mPrim);
}

static s32 PuffSprayMessage(PuffSpray* self, s32 message, s32 value) {
    s32 i;
    Vec4* wind;

    switch (message) {
    case 0:                         /* the wind: x, y, z */
        self->mWind.x = ((s32*)value)[1];
        self->mWind.y = ((s32*)value)[2];
        self->mWind.z = ((s32*)value)[3];
        self->mWind.w = 0.0f;
        PSVECScale(&self->mWind, &self->mWind, 0.01f);
        wind = self->mWinds;
        for (i = 0; i < kPuffs; i++) {
            PSVECScale(&self->mWind, wind, RandomTimes(70, 130, 0.01f));
            wind->w = 0.0f;
            wind++;
        }
        if (self->mFine != NULL) {
            ActorSend(self->mFine, 0, 0);
        }
        break;
    case 0x8000:
        PSMTX44Copy((Matrix*)value, &self->mMatrix);
        if (!self->mHasStarted) {
            self->mHasStarted = 1;
            if (PuffSprayStart(self) < 0) {
                ActorEnd(self);
            }
        }
        break;
    default:
        return ActorDefaultMessage(self, message, value);
    }
    return 0;
}

static s32 PuffSprayInit(PuffSpray* self, const Matrix* at, s32 color, f32 size, f32 life) {
    if (at == NULL) {
        return -1;
    }
    self->mAt = at;
    PSMTX44Copy(at, &self->mMatrix);
    ColorToFloats(self->mColors, color, 2);
    self->mColor = color;
    self->mSize = size;
    self->mHasStarted = 0;
    self->mLife = life;
    if (self->mLife > 1.0f) {
        self->mLife = 1.0f;
    }
    if (self->mLife < 0.0f) {
        self->mLife = 0.0f;
    }
    self->mFine = NULL;
    self->mWind.x = 0.0f;
    self->mWind.y = 0.0f;
    self->mWind.z = 0.0f;
    self->mWind.w = 0.0f;
    self->mSpeed = 1.0f;
    self->mStep = lbl_7F47E5D0 * self->mSpeed;
    ActorSetMessage(self, (ActorMessageFunc)PuffSprayMessage);
    return 1;
}

void* NewPuffSpray(const Matrix* at, s32 color, f32 size, f32 life) {
    PuffSpray* self = ActorNew(9, kActorNoLowMemory, sizeof(PuffSpray), 0);

    if (self != NULL) {
        ActorSetFuncs(self, (ActorFunc)PuffSprayUpdate, (ActorFunc)PuffSprayEnd);
        self->mActor.mFlags |= 0x80;
        self->mActor.mSibling = NULL;
        self->mActor.mOwner = NULL;
        self->mActor.mChild = NULL;
        self->mActor.mMessage = ActorDefaultMessage;
        if (PuffSprayInit(self, at, color, size, life) < 0) {
            ActorEnd(self);
            return NULL;
        }
    }
    return self;
}
