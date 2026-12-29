#include "Game/SpriteBurst.h"
#include "Engine/Actor.h"
#include "Engine/GameState.h"
#include "Engine/Matrix.h"
#include "Engine/Memory.h"
#include "Engine/Texture.h"
#include "Engine/Transform.h"
#include "Game/PrimTools.h"
#include "Game/Wind.h"
#include "Sdk/MTX.h"

/* Turned pictures that fly off from a place and grow, fade and fall on the way. */

typedef struct SpriteBurst {
    Actor mActor;                   /* 0x00 */
    u8 x30_[8];
    s32 mTime;                      /* 0x38  frames */
    /* mGroups * mCount of each: */
    Vec4* mPlaces;                  /* 0x3C */
    Vec4* mWays;                    /* 0x40  of length 1 */
    s32* mLives;                    /* 0x44  frames */
    f32* mSpeeds;                   /* 0x48 */
    f32* mSpeedSteps;               /* 0x4C  what is added in a frame */
    f32* mSizes;                    /* 0x50 */
    f32* mSizeSteps;                /* 0x54 */
    u16* mReds;                     /* 0x58  0 to 0xFFFF */
    u16* mGreens;                   /* 0x5C */
    u16* mBlues;                    /* 0x60 */
    u16* mAlphas;                   /* 0x64 */
    s16* mRedSteps;                 /* 0x68 */
    s16* mGreenSteps;               /* 0x6C */
    s16* mBlueSteps;                /* 0x70 */
    s16* mAlphaSteps;               /* 0x74 */
    s32* mTurns;                    /* 0x78 */
    s32 mSeed;                      /* 0x7C */
    Matrix mMatrix;                 /* 0x80 */
    s32 mGroups;                    /* 0xC0 */
    s32 mCount;                     /* 0xC4  in each */
    s32 mLeast;                     /* 0xC8 */
    s32 mMost;                      /* 0xCC */
    s32 mSpread;                    /* 0xD0 */
    f32 mSpeed0, mSpeed1;           /* 0xD4 */
    f32 mGravity;                   /* 0xDC */
    f32 mSize0, mSize1;             /* 0xE0 */
    s32 mTexture;                   /* 0xE8 */
    s32 mColor0, mColor1;           /* 0xEC */
    f32 mVary;                      /* 0xF4 */
    s32 mFlags;                     /* 0xF8 */
    Prim* mPrim;                    /* 0xFC */
} SpriteBurst;
CHECK_SIZEOF(SpriteBurst, 0x100);

/* The next value of a color, times lbl_80575D68; at the ends without it. */
#define COLOR_STEP(color, step)                      \
    if (*(color) + *(step) >= 0xFFFF) {              \
        *(color) = 0xFFFF;                           \
    } else if (*(color) + *(step) <= 0) {            \
        *(color) = 0;                                \
    } else {                                         \
        *(color) += (s32)(*(step) * lbl_80575D68);   \
    }

static void SpriteBurstUpdate(SpriteBurst* self) {
    s32 i;
    s32 k;
    Vec4* place;
    Vec4* way;
    f32* speed;
    f32* speedStep;
    f32* size;
    f32* sizeStep;
    u16* red;
    u16* green;
    u16* blue;
    u16* alpha;
    s16* redStep;
    s16* greenStep;
    s16* blueStep;
    s16* alphaStep;
    s32* turn;
    Vec4* point;
    PrimSprite* sprite;
    Vec4 step;

    PrimUseTexture(self->mPrim, gTextureSet);
    if (lbl_80575D68 < 0.01f) {
        return;
    }
    place = self->mPlaces;
    way = self->mWays;
    speed = self->mSpeeds;
    speedStep = self->mSpeedSteps;
    size = self->mSizes;
    sizeStep = self->mSizeSteps;
    red = self->mReds;
    green = self->mGreens;
    blue = self->mBlues;
    alpha = self->mAlphas;
    redStep = self->mRedSteps;
    greenStep = self->mGreenSteps;
    blueStep = self->mBlueSteps;
    alphaStep = self->mAlphaSteps;
    turn = self->mTurns;
    point = self->mPrim->mPoints[self->mPrim->mBuffer];
    sprite = self->mPrim->mVertices[self->mPrim->mBuffer];
    for (i = 0; i < self->mGroups; i++) {
        for (k = 0; k < self->mCount; k++) {
            PSVEC4Scale(way, &step, *speed * lbl_80575D68);
            PSVEC4Add(place, &step, place);
            way->y -= self->mGravity * lbl_80575D68;
            VecNormalize(way, way);
            *point = *place;
            *speed += *speedStep * lbl_80575D68;
            if (*speed < 0.0f) {
                *speed = 0.0f;
            }
            sprite->mWidth = *size * fn_7F22F6C4(*turn);
            sprite->mHeight = *size * fn_7F22F6C4(*turn + 0x400);
            *size += *sizeStep * lbl_80575D68;
            if (*size < 0.0f) {
                *size = 0.0f;
            }
            sprite->r = *red >> 8;
            sprite->g = *green >> 8;
            sprite->b = *blue >> 8;
            sprite->a = *alpha >> 8;
            COLOR_STEP(red, redStep)
            COLOR_STEP(green, greenStep)
            COLOR_STEP(blue, blueStep)
            COLOR_STEP(alpha, alphaStep)
            place++;
            way++;
            speed++;
            speedStep++;
            size++;
            sizeStep++;
            red++;
            green++;
            blue++;
            alpha++;
            redStep++;
            greenStep++;
            blueStep++;
            alphaStep++;
            turn++;
            point++;
            sprite++;
        }
    }
    self->mTime++;
    if ((s32)(self->mTime * lbl_80575D68) > self->mMost) {
        ActorEnd(self);
    }
}

#define FREE(p)           \
    if ((p) != NULL) {    \
        GV_FreeMemory(p); \
    }

static void SpriteBurstEnd(SpriteBurst* self) {
    self->mPrim = PrimEnd(self->mPrim);
    FREE(self->mPlaces)
    FREE(self->mWays)
    FREE(self->mLives)
    FREE(self->mSpeeds)
    FREE(self->mSpeedSteps)
    FREE(self->mSizes)
    FREE(self->mSizeSteps)
    FREE(self->mReds)
    FREE(self->mGreens)
    FREE(self->mBlues)
    FREE(self->mAlphas)
    FREE(self->mRedSteps)
    FREE(self->mGreenSteps)
    FREE(self->mBlueSteps)
    FREE(self->mAlphaSteps)
    FREE(self->mTurns)
}

static s32 SpriteBurstMakePrim(Prim* prim, Texture* texture, u64 mode, u32 color, Vec4* places, f32* sizes, s32* turns, s32 priority,
                               s32 seed, s32 groups, s32 count) {
    s32 a, b, g, r;
    s32 i;
    s32 k;
    Vec4* point0;
    Vec4* point1;
    PrimSprite* sprite0;
    PrimSprite* sprite1;

    prim->mPriority = priority;
    PrimSetTexture(prim, texture);
    prim->mAlpha = mode;
    g = (color >> 16) & 0xFF;
    r = color >> 24;
    b = (color >> 8) & 0xFF;
    a = color & 0xFF;
    point0 = prim->mPoints[0];
    point1 = prim->mPoints[1];
    sprite0 = prim->mVertices[0];
    sprite1 = prim->mVertices[1];
    for (i = 0; i < groups; i++) {
        for (k = 0; k < count; k++) {
            *point0 = *places;
            *point1 = *places;
            sprite1->mWidth = sprite0->mWidth = *sizes * fn_7F22F6C4(*turns);
            sprite1->mHeight = sprite0->mHeight = *sizes * fn_7F22F6C4(*turns + 0x400);
            sprite1->u0 = sprite0->u0 = 0;
            sprite1->v0 = sprite0->v0 = 0;
            sprite1->u1 = sprite0->u1 = 0x1000;
            sprite1->v1 = sprite0->v1 = 0x1000;
            sprite1->r = sprite0->r = r;
            sprite1->g = sprite0->g = g;
            sprite1->b = sprite0->b = b;
            sprite1->a = sprite0->a = a;
            sprite0++;
            sprite1++;
            turns++;            /* sizes stays at the first one: the game's mistake */
            point0++;
            point1++;
            places++;
        }
    }
    return 1;
}

static u32 RandomBelow(s32 seed, u32 most);

#define ALLOC(p, T)                                                                   \
    if (((p) = GV_AllocMemory(self->mCount * (self->mGroups * sizeof(T)))) == NULL) { \
        return -1;                                                                    \
    }                                                                                 \
    MemClear(p, self->mCount * (self->mGroups * sizeof(T)));

#define RED(color) (((color) & 0xFF000000) >> 24)
#define GREEN(color) (((color) & 0xFF0000) >> 16)
#define BLUE(color) (((color) & 0xFF00) >> 8)
#define ALPHA(color) ((color) & 0xFF)

static s32 SpriteBurstInit(SpriteBurst* self, s32 seed, Matrix* at, s32 groups, s32 count, s32 least, s32 most, s32 spread, f32 speed0,
                           f32 speed1, f32 gravity, f32 size0, f32 size1, f32 vary, s32 texture, s32 color0, s32 color1, s32 flags) {
    u64 mode;
    s32 i;
    s32 k;
    Vec4* place;
    Vec4* way;
    f32* speed;
    f32* speedStep;
    f32* size;
    f32* sizeStep;
    s32* life;
    u16* red;
    u16* green;
    u16* blue;
    u16* alpha;
    s16* redStep;
    s16* greenStep;
    s16* blueStep;
    s16* alphaStep;
    s32* turn;
    s32 range;
    Matrix matrix;
    Angles angles;

    self->mSeed = seed;
    PSMTX44Copy(at, &self->mMatrix);
    self->mGroups = groups > 32 ? 32 : groups;
    self->mCount = count > 16 ? 16 : count;
    self->mLeast = least;
    self->mMost = most;
    self->mSpread = spread;
    self->mSpeed0 = speed0;
    self->mSpeed1 = speed1;
    self->mGravity = gravity;
    self->mSize0 = size0;
    self->mSize1 = size1;
    self->mTexture = texture;
    self->mColor0 = color0;
    self->mColor1 = color1;
    self->mVary = vary;
    self->mFlags = flags;
    if (self->mFlags & kBurstOptional) {
        self->mColor0 = (color0 & ~0xFF) + (color0 & 0xFF) / 2;
        self->mColor1 = (color1 & ~0xFF) + (color1 & 0xFF) / 2;
    }
    if (self->mFlags & kBurstAdds) {
        mode = 0x44;
    } else if (self->mFlags & kBurstAdds2) {
        mode = 0x48;
    } else if (self->mFlags & kBurstSubtracts) {
        mode = 0x42;
    } else {
        mode = 0x44;
    }
    self->mTime = 0;
    ALLOC(self->mPlaces, Vec4)
    ALLOC(self->mWays, Vec4)
    ALLOC(self->mSpeeds, f32)
    ALLOC(self->mSpeedSteps, f32)
    ALLOC(self->mSizes, f32)
    ALLOC(self->mSizeSteps, f32)
    ALLOC(self->mLives, s32)
    ALLOC(self->mReds, u16)
    ALLOC(self->mGreens, u16)
    ALLOC(self->mBlues, u16)
    ALLOC(self->mAlphas, u16)
    ALLOC(self->mRedSteps, s16)
    ALLOC(self->mGreenSteps, s16)
    ALLOC(self->mBlueSteps, s16)
    ALLOC(self->mAlphaSteps, s16)
    ALLOC(self->mTurns, s32)
    place = self->mPlaces;
    way = self->mWays;
    life = self->mLives;
    speed = self->mSpeeds;
    speedStep = self->mSpeedSteps;
    size = self->mSizes;
    sizeStep = self->mSizeSteps;
    red = self->mReds;
    green = self->mGreens;
    blue = self->mBlues;
    alpha = self->mAlphas;
    redStep = self->mRedSteps;
    greenStep = self->mGreenSteps;
    blueStep = self->mBlueSteps;
    alphaStep = self->mAlphaSteps;
    turn = self->mTurns;
    for (i = 0; i < self->mGroups; i++) {
        for (k = 0; k < self->mCount; k++) {
            *place = self->mMatrix.mRow[3];
            TransformSet(&self->mMatrix);
            angles.x = (s32)(self->mSpread * RandomNextBothWays(&self->mSeed));
            angles.y = (s32)(self->mSpread * RandomNextBothWays(&self->mSeed));
            angles.z = 0;
            TransformTurn(&angles);
            TransformGet2(&matrix);
            *way = matrix.mRow[2];
            range = self->mMost - self->mLeast;
            if (range != 0) {
                *life = self->mLeast + (s32)(self->mVary * (s32)RandomBelow(self->mSeed, range));
            } else {
                *life = self->mLeast;
            }
            *speed = self->mSpeed0 + self->mVary * ((self->mSpeed1 - self->mSpeed0) * RandomNext01(&self->mSeed));
            *speedStep = (self->mSpeed1 - *speed) / *life;
            *size = self->mSize0;
            *sizeStep = (self->mSize1 - *size) / *life;
            *red = RED(self->mColor0) << 8;
            *green = GREEN(self->mColor0) << 8;
            *blue = BLUE(self->mColor0) << 8;
            *alpha = ALPHA(self->mColor0) << 8;
            *redStep = ((RED(self->mColor1) - RED(self->mColor0)) << 8) / *life;
            *greenStep = ((GREEN(self->mColor1) - GREEN(self->mColor0)) << 8) / *life;
            *blueStep = ((BLUE(self->mColor1) - BLUE(self->mColor0)) << 8) / *life;
            *alphaStep = ((ALPHA(self->mColor1) - ALPHA(self->mColor0)) << 8) / *life;
            *turn = RandomNext(&self->mSeed) & 0xFFF;
            place++;
            way++;
            life++;
            speed++;
            speedStep++;
            size++;
            sizeStep++;
            red++;
            green++;
            blue++;
            alpha++;
            redStep++;
            greenStep++;
            blueStep++;
            alphaStep++;
            turn++;
        }
    }
    self->mPrim = PrimNew(0xA0005, self->mGroups, self->mCount, 0);
    if (self->mPrim == NULL) {
        return -1;
    }
    SpriteBurstMakePrim(self->mPrim, TextureFind(self->mTexture), mode, self->mColor0, self->mPlaces, self->mSizes, self->mTurns, 500,
                        self->mSeed, self->mGroups, self->mCount);
    return 0;
}

/* The seed itself stays as it is. */
static u32 RandomBelow(s32 seed, u32 most) {
    return (u32)RandomNext(&seed) % most;
}

void* NewSpriteBurst(s32 seed, Matrix* at, s32 groups, s32 count, s32 least, s32 most, s32 spread, f32 speed0, f32 speed1, f32 gravity,
                     f32 size0, f32 size1, f32 vary, s32 texture, s32 color0, s32 color1, s32 flags) {
    SpriteBurst* self;

    if ((flags & kBurstOptional) && (gState->mFlags & 8)) {
        return NULL;
    }
    self = ActorNew(9, kActorNoLowMemory, sizeof(SpriteBurst), 0);
    if (self != NULL) {
        ActorSetFuncs(self, (ActorFunc)SpriteBurstUpdate, (ActorFunc)SpriteBurstEnd);
        self->mActor.mFlags |= 0x80;
        self->mActor.mSibling = NULL;
        self->mActor.mOwner = NULL;
        self->mActor.mChild = NULL;
        self->mActor.mMessage = ActorDefaultMessage;
        if (SpriteBurstInit(self, seed, at, groups, count, least, most, spread, speed0, speed1, gravity, size0, size1, vary, texture, color0,
                            color1, flags) < 0) {
            ActorEnd(self);
            return NULL;
        }
    }
    return self;
}
