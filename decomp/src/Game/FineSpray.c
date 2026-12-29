#include "Game/FineSpray.h"
#include "Engine/Actor.h"
#include "Engine/Matrix.h"
#include "Engine/Prim.h"
#include "Engine/Resource.h"
#include "Engine/System.h"
#include "Game/PairMath.h"
#include "Game/StreakMath.h"
#include "Runtime/String.h"
#include "Sdk/MTX.h"

/* The same as Game/PuffSpray.c with other numbers: puffs that fly back from the place, against the matrix' z. */

enum { kPuffs = 48 };

/* What a puff does: comes, fades, is dark for a frame, is over. */
enum { kComes, kFades, kIsGone, kIsOver };

typedef struct FineSpray {
    Actor mActor;                   /* 0x000 */
    const Matrix* mAt;              /* 0x030 */
    f32 mLife;                      /* 0x034  0 to 1: how fast their alphas change */
    f32 mColors[4];                 /* 0x038  alpha, blue, green, red */
    f32 mSize;                      /* 0x048 */
    Vec4* mWindFrom;                /* 0x04C */
    Vec4 mWind;                     /* 0x050 */
    s8 mStates[kPuffs];             /* 0x060 */
    s16 mAngles[kPuffs];            /* 0x090 */
    s16 mSpins[kPuffs];             /* 0x0F0 */
    f32 mTime;                      /* 0x150  0 to 1 */
    f32 mTotal;                     /* 0x154 */
    f32 mStep;                      /* 0x158 */
    f32 mSpeed;                     /* 0x15C  1 */
    f32 mSizes[kPuffs];             /* 0x160 */
    f32 mAlphas[kPuffs];            /* 0x220 */
    f32 mFades[kPuffs];             /* 0x2E0 */
    Vec4 mMoves[kPuffs];            /* 0x3A0 */
    Vec4 mWinds[kPuffs];            /* 0x6A0  each takes a little more or less of mWind */
    Matrix mMatrix;                 /* 0x9A0 */
    Prim* mPrim;                    /* 0x9E0 */
    Vec4 mWay;                      /* 0x9E4  only for the functions' own use */
    u8 x9f4_[0x40];
} FineSpray;
CHECK_SIZEOF(FineSpray, 0xA34);

static void FineSprayUpdate(FineSpray* self) {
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

    self->mStep = lbl_7F47E5D0 * self->mSpeed;
    self->mPrim->mBuffer ^= 1;
    self->mPrim->mHidden &= ~0x3000;
    buffer = self->mPrim->mBuffer;
    point = self->mPrim->mPoints[buffer];
    old = self->mPrim->mPoints[1 - buffer];
    sprite = self->mPrim->mVertices[buffer];
    step = self->mStep;
    rise = 3.0f * self->mLife * step;
    most = 6.0f * self->mLife;
    grow = 1.5f * self->mSize * step;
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
        if (*angle > 0x1000) {
            *angle -= 0x1000;
        } else if (*angle < 0) {
            *angle += 0x1000;
        }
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

static void FineSprayEnd(FineSpray* self) {
    PrimDelete(self->mPrim);
}

static s32 FineSprayMessage(FineSpray* self, s32 message, s32 value) {
    s32 i;
    Vec4* wind;

    switch (message) {
    case 0:
        self->mWind = *self->mWindFrom;
        wind = self->mWinds;
        for (i = 0; i < kPuffs; i++) {
            PSVECScale(&self->mWind, wind, RandomTimes(70, 130, 0.01f));
            wind->w = 0.0f;
            wind++;
        }
        break;
    default:
        return ActorDefaultMessage(self, message, value);
    }
    return 0;
}

static s32 FineSprayInit(FineSpray* self, const Matrix* at, s32 color, Vec4* windFrom, f32 full, f32 life) {
    Vec4 back;
    u8 r, g, b;
    s32 far, fast, least;
    Prim* prim;
    s8* state;
    s16* angle;
    s16* spin;
    s32 i;
    s32 most;
    f32* alpha;
    f32* fade;
    f32* size;
    Vec4* move;
    Vec4* wind;
    Vec4* place;
    Vec4* point;
    PrimSprite* sprite;
    Texture* texture;

    if (at == NULL) {
        return -1;
    }
    self->mAt = at;
    PSMTX44Copy(at, &self->mMatrix);
    ColorToFloats(self->mColors, color, 2);
    self->mSize = full;
    self->mLife = life;
    if (self->mLife > 1.0f) {
        self->mLife = 1.0f;
    }
    if (self->mLife < 0.0f) {
        self->mLife = 0.0f;
    }
    self->mWindFrom = windFrom;
    self->mWind = *windFrom;
    texture = TextureFind(0xB8909E);
    prim = self->mPrim = PrimNew(0xE0005, 1, kPuffs, 0);
    if (prim == NULL) {
        return -1;
    }
    PrimSetTexture(prim, texture);
    prim->mAlpha = 0x44;
    point = prim->mPoints[0];
    sprite = prim->mVertices[0];
    move = self->mMoves;
    wind = self->mWinds;
    state = self->mStates;
    alpha = self->mAlphas;
    fade = self->mFades;
    angle = self->mAngles;
    size = self->mSizes;
    spin = self->mSpins;
    place = &self->mMatrix.mRow[3];
    PSVECScale(&self->mMatrix.mRow[2], &back, -1.0f);
    back.w = 0.0f;
    r = self->mColors[3];
    g = self->mColors[2];
    b = self->mColors[1];
    fast = 500.0f * self->mSize;
    far = 3000.0f * self->mSize;
    least = 80.0f * self->mSize;
    most = 160.0f * self->mSize;
    self->mSpeed = 1.0f;
    self->mStep = lbl_7F47E5D0 * self->mSpeed;
    self->mTime = 0.0f;
    self->mTotal = 0.0f;
    for (i = 0; i < kPuffs; i++) {
        *state = kComes;
        VecsScatter(&self->mWay, &back, 1800, 1, RandomTimes(0, far, 0.1f));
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
        *fade = self->mLife * RandomTimes(6, 12, 0.01f);
        *spin = 4096.0f * RandomTimes(-300, 300, 0.01f) / 360.0f;
        *angle = RandomWhole(0, 0x1000);
        *size = RandomWhole(least, most);
        sprite->mWidth = 0;
        sprite->mHeight = 0;
        sprite++;
        VecsScatter(move, &back, 1800, 1, RandomTimes(0, fast, 0.1f));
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
    ActorSetMessage(self, (ActorMessageFunc)FineSprayMessage);
    return 1;
}

void* NewFineSpray(const Matrix* at, f32 size, s32 color, Vec4* wind, f32 life) {
    FineSpray* self = ActorNew(9, kActorNoLowMemory, sizeof(FineSpray), 0);

    if (self != NULL) {
        ActorSetFuncs(self, (ActorFunc)FineSprayUpdate, (ActorFunc)FineSprayEnd);
        self->mActor.mFlags |= 0x80;
        self->mActor.mSibling = NULL;
        self->mActor.mOwner = NULL;
        self->mActor.mChild = NULL;
        self->mActor.mMessage = ActorDefaultMessage;
        if (FineSprayInit(self, at, color, wind, size, life) < 0) {
            ActorEnd(self);
            return NULL;
        }
    }
    return self;
}
