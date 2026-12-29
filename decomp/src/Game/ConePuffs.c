#include "Engine/Actor.h"
#include "Engine/Memory.h"
#include "Engine/Prim.h"
#include "Engine/Transform.h"
#include "Engine/Vector.h"
#include "Game/EffectMath.h"
#include "Game/ScenePuffs.h"

/* Puffs that fly out of a moving matrix along its z, spread as a cone. They turn, grow, rise and fade. */

#define PI 3.1415937f

typedef struct ConePuff {
    Vec4 mPlace;                    /* 0x00 */
    Vec4 mVelocity;                 /* 0x10 */
    s16 mAngle;                     /* 0x20 */
    s16 mSpin;                      /* 0x22 */
    f32 mSize;                      /* 0x24 */
    s16 mLeft;                      /* 0x28  goes down by 5 a frame */
    s16 mLife;                      /* 0x2A */
    struct ConePuff* mNext;         /* 0x2C */
} ConePuff;
CHECK_SIZEOF(ConePuff, 0x30);

typedef struct ConePuffs {
    Actor mActor;                   /* 0x000 */
    u8 x30_[8];
    ConePuff* mPuffs;               /* 0x038 */
    ConePuff* mUsed;                /* 0x03C */
    ConePuff* mFree;                /* 0x040 */
    Vec4 mStart;                    /* 0x044  of this frame's puffs */
    f32 mDepth;                     /* 0x054  how far inside the cone they may start */
    f32 mGrowth;                    /* 0x058  the last one that was chosen */
    s32 mLife;                      /* 0x05C  likewise */
    u8 x60_[4];
    Matrix mAt;                     /* 0x064 */
    f32 mAlpha;                     /* 0x0A4  of mColor */
    s16 mPieces;                    /* 0x0A8 */
    s16 mRows;                      /* 0x0AA */
    s16 mPuffsAtOnce;               /* 0x0AC  2 */
    u8 xae_[2];
    s16 xb0_;                       /* 0x0B0  at least two for each row */
    f32 xb4_;                       /* 0x0B4  an angle in radians */
    s16 mLifeMin, mLifeMax;         /* 0x0B8 */
    f32 mSpeedMin, mSpeedMax;       /* 0x0BC */
    f32 mSizeMin, mSizeMax;         /* 0x0C4 */
    f32 mGrowthMin, mGrowthMax;     /* 0x0CC */
    s32 mColor;                     /* 0x0D4 */
    s32 mMixR, mMixG, mMixB;        /* 0x0D8  the second of two puffs has this much more */
    f32 mRise;                      /* 0x0E4 */
    s32 mCount;                     /* 0x0E8  puffs in use */
    s32 mPitch;                     /* 0x0EC  these six in degrees */
    s32 mYaw;                       /* 0x0F0 */
    s32 mPitchMin;                  /* 0x0F4 */
    s32 mPitchSpread;               /* 0x0F8 */
    s32 mYawMin;                    /* 0x0FC */
    s32 mYawSpread;                 /* 0x100 */
    u8 x104_[0x10];
    Prim* mPrim;                    /* 0x114 */
    u8 mIsOn;                       /* 0x118 */
    u8 mMakesMore;                  /* 0x119 */
    f32* mFade;                     /* 0x11C  a table of 21, NULL: the usual one */
    s32 mSteps;                     /* 0x120  how many places get new puffs in this frame */
    f32 mLifeScale;                 /* 0x124  the faster it moves, the less */
    Vec4 mPlace;                    /* 0x128 */
    Vec4 mPlaceBefore;              /* 0x138 */
    ConePuff* mLast;                /* 0x148  made last */
} ConePuffs;
CHECK_SIZEOF(ConePuffs, 0x14C);

#define BETWEEN(low, high) ((low) + ((high) - (low)) * Random01())

static void ConePuffsMove(ConePuffs* self) {
    ConePuff* puff = self->mUsed;
    ConePuff* before = NULL;
    s32 count = 0;
    PrimSprite* sprite = NULL;
    Vec4* point = NULL;
    s32 number = 0;
    ConePuff* next;
    s32 color, alpha;
    f32 part, angle, rise, fade, growth, speed;

    if (puff != NULL) {
        self->mPrim->mBuffer ^= 1;
        point = self->mPrim->mPoints[self->mPrim->mBuffer];
        sprite = self->mPrim->mVertices[self->mPrim->mBuffer];
    }
    while (puff != NULL) {
        part = (f32)(puff->mLife - puff->mLeft) / puff->mLife;
        fade = CurveAt(self->mFade, part);
        next = puff->mNext;
        color = self->mColor;
        angle = PI * puff->mAngle / 2048.0f - PI;
        alpha = (s32)((u32)color >> 24) * fade;
        if (self->mIsOn == 1) {
            puff->mPlace.x += puff->mVelocity.x * EffectSpeed();
            puff->mPlace.y += puff->mVelocity.y * EffectSpeed();
            puff->mPlace.z += puff->mVelocity.z * EffectSpeed();
            rise = part * (self->mRise * (0.1f * RandomBothWays() + 0.9f));
            puff->mPlace.y += rise * EffectSpeed();
            puff->mAngle = puff->mSpin * EffectSpeed() + puff->mAngle;
            puff->mAngle = (s16)((puff->mAngle & 0xFFFF) << 4) >> 4;
            speed = EffectSpeed();
            growth = BETWEEN(self->mGrowthMin, self->mGrowthMax);
            puff->mSize += growth * speed;
            *point = puff->mPlace;
            sprite->r = (color & 0xFF) + self->mMixR * (number % self->mPuffsAtOnce);
            sprite->g = (color >> 8 & 0xFF) + self->mMixG * (number % self->mPuffsAtOnce);
            sprite->b = (color >> 16 & 0xFF) + self->mMixB * (number % self->mPuffsAtOnce);
            sprite->a = alpha;
            sprite->mWidth = puff->mSize * cosf(angle);
            sprite->mHeight = puff->mSize * sinf(angle);
        } else {
            *point = lbl_7F493220;
            sprite->r = 0;
            sprite->g = 0;
            sprite->b = 0;
            sprite->a = 0;
            sprite->mWidth = 0;
            sprite->mHeight = 0;
        }
        puff->mLeft -= 5.0f * EffectSpeed();
        if (self->mIsOn == 0 || puff->mLeft < 0) {
            self->mCount--;
            if (before != NULL) {
                before->mNext = next;
            } else {
                self->mUsed = puff->mNext;
            }
            puff->mNext = self->mFree;
            self->mFree = puff;
        } else {
            before = puff;
        }
        puff = next;
        point++;
        sprite++;
        count++;
        number++;
    }
    if (count != 0) {
        for (; count < self->mPieces * self->mRows; count++) {
            sprite->r = 0;
            sprite->g = 0;
            sprite->b = 0;
            sprite->a = 0;
            sprite->mWidth = 0;
            sprite->mHeight = 0;
            sprite++;
        }
        self->mPrim->mHidden &= ~kPrimHidden;
    } else {
        self->mPrim->mHidden |= kPrimHidden;
    }
}

/* degrees to 4096ths of a turn */
#define DEGREES(x) ((x) * 2048 / 180.0f)

/* New puffs all along the way from the last one to where the matrix is now. */
static void ConePuffsStart(ConePuffs* self) {
    Vec4 to;
    Vec4 from;
    Vec4 way;
    Vec4 step;
    Vec4 up;
    Vec4 at;
    Vec4 velocity;
    Vec4 start;
    Vec4 side;
    Angles turn;
    Angles spin;
    s32 k, i;
    ConePuff* puff;
    Vec4* begin = &from;
    s16 unused;
    f32 pitchTo, yawTo;
    f32 pitch, yaw, part, speed, size;

    yaw = Atan2F(self->mAt.mRow[2].x, self->mAt.mRow[2].z);
    pitch = Atan2F(self->mAt.mRow[2].y,
        EffectRoot(self->mAt.mRow[2].x * self->mAt.mRow[2].x + self->mAt.mRow[2].z * self->mAt.mRow[2].z));
    up.x = 1.0f;
    up.y = 0.0f;
    up.z = 0.0f;
    up.w = 1.0f;
    if (self->mLast == NULL) {
        *begin = self->mAt.mRow[3];
    } else {
        *begin = self->mLast->mPlace;
    }
    to = self->mAt.mRow[3];
    part = 1.0f / self->mSteps;
    EffectSubtract(&way, &to, &from);
    EffectScale(&way, &way, part);
    pitchTo = 2048.0f * pitch / 3.1415927f;
    yaw = 2048.0f * yaw;
    yawTo = yaw / 3.1415927f;
    self->mStart = self->mAt.mRow[3];
    for (i = 0; i < self->mSteps; i++) {
        /* nothing comes of this */
        unused = pitchTo + (DEGREES(self->mPitch) + DEGREES(self->mPitchMin) + DEGREES(self->mPitchSpread) * Random01());
        if (unused < 0x400 || unused > 0xC00) {
            Random01();
        } else {
            Random01();
        }
        speed = BETWEEN(self->mSpeedMin, self->mSpeedMax);
        size = BETWEEN(self->mSizeMin, self->mSizeMax);
        turn.x = pitchTo + (DEGREES(self->mPitch) + DEGREES(self->mPitchMin) + DEGREES(self->mPitchSpread) * Random01());
        turn.y = yawTo + DEGREES(self->mYaw);
        if (turn.x < 0x400 || turn.x > 0xC00) {
            turn.y -= DEGREES(self->mYawSpread) * Random01() + DEGREES(self->mYawMin);
        } else {
            turn.y += DEGREES(self->mYawSpread) * Random01() + DEGREES(self->mYawMin);
        }
        turn.z = 0;
        velocity.x = 0.0f;
        velocity.y = 0.0f;
        velocity.z = speed;
        velocity.w = 1.0f;
        start.x = 0.0f;
        start.y = 0.0f;
        start.z = -self->mDepth * Random01();
        start.w = 1.0f;
        spin.x = 2048.0f * Random01();
        spin.y = 4096.0f * Random01();
        spin.z = 0;
        self->mGrowth = BETWEEN(self->mGrowthMin, self->mGrowthMax);
        self->mLife = BETWEEN(self->mLifeMin, self->mLifeMax);
        for (k = 0; k < self->mPuffsAtOnce; k++) {
            puff = self->mFree;
            if (puff == NULL) {
                return;
            }
            self->mFree = puff->mNext;
            puff->mNext = self->mUsed;
            self->mUsed = puff;
            self->mLast = puff;
            TransformMake(&lbl_7F493220, &turn);
            TransformPoints(&velocity, &puff->mVelocity, 1);
            at = from;
            EffectScale(&step, &way, i + 1);
            EffectAdd(&at, &at, &step);
            TransformMake(&at, &spin);
            TransformPoints(&start, &puff->mPlace, 1);
            if (k > 0) {
                side = up;
                EffectDirection(&side, &side);
                EffectScale(&side, &side, 100.0f);
                EffectAdd(&puff->mPlace, &puff->mPlace, &side);
            }
            puff->mLeft = puff->mLife = self->mLife * self->mLifeScale;
            puff->mSize = size;
            puff->mAngle = (u32)Random() >> 8 & 0xFFF;
            puff->mSpin = ((u32)Random() >> 8) % 48 - 24;
            self->mCount++;
        }
    }
}

static void ConePuffsUpdate(ConePuffs* self) {
    s32 distance;

    if (self->mMakesMore == 1) {
        distance = EffectDistance(&self->mPlaceBefore, &self->mPlace);
        if (distance > 100) {
            distance = 100;
        }
        self->mLifeScale = 0.5f + (100 - distance) / 100.0f;
        if (self->mLast == NULL) {
            self->mSteps = 1;
        } else {
            Vec4 from = self->mLast->mPlace;
            Vec4 to = self->mAt.mRow[3];
            f32 x = from.x - to.x;
            f32 y = from.y - to.y;
            f32 z = from.z - to.z;
            f32 xx = x * x;
            f32 yy = y * y;
            f32 zz = z * z;

            x = SqrtAbs(xx + yy + zz) / 200.0f;
            self->mSteps = (s32)(x * self->mLifeScale) * 2;
        }
    } else {
        self->mSteps = 0;
    }
    if (self->mSteps > 0) {
        ConePuffsStart(self);
    }
    ConePuffsMove(self);
}

static void ConePuffsEnd(ConePuffs* self) {
    if (self->mPrim != NULL) {
        self->mPrim = fn_7F1C6BB4(self->mPrim);
    }
    if (self->mPuffs != NULL) {
        MemoryFreeLater(self->mPuffs);
    }
}

static void ConePuffsLink(ConePuff* puff, s32 count) {
    s32 i;

    for (i = 0; i < count - 1; i++) {
        puff->mNext = puff + 1;
        puff++;
    }
    puff->mNext = NULL;
}

static void ConePuffsMakePrim(Prim* prim, Texture* texture, s32 count) {
    s32 i;
    Vec4* point0 = prim->mPoints[0];
    Vec4* point1 = prim->mPoints[1];
    PrimSprite* sprite0 = prim->mVertices[0];
    PrimSprite* sprite1 = prim->mVertices[1];

    for (i = 0; i < count; i++) {
        *point0++ = lbl_7F493220;
        *point1++ = lbl_7F493220;
        sprite0->r = sprite1->r = 0;
        sprite0->g = sprite1->g = 0;
        sprite0->b = sprite1->b = 0;
        sprite0->a = sprite1->a = 0;
        sprite0->u0 = sprite1->u0 = 0;
        sprite0->v0 = sprite1->v0 = 0;
        sprite0->u1 = sprite1->u1 = 0x1000;
        sprite0->v1 = sprite1->v1 = 0x1000;
        sprite0->mWidth = sprite1->mWidth = 0;
        sprite0->mHeight = sprite1->mHeight = 0;
        sprite0++;
        sprite1++;
    }
}

static s32 ConePuffsInit(ConePuffs* self, s32 name, s32 blend) {
    Prim* prim;
    Texture* texture;

    texture = TextureFind(name);
    if (texture == NULL) {
        return -1;
    }
    if (self->mPieces * self->mRows < 2) {
        return -1;
    }
    self->mPuffs = GV_AllocMemory(self->mRows * (self->mPieces * (self->mPuffsAtOnce * sizeof(ConePuff))));
    if (self->mPuffs == NULL) {
        return -1;
    }
    ConePuffsLink(self->mPuffs, self->mRows * (self->mPuffsAtOnce * self->mPieces));
    self->mUsed = NULL;
    self->mFree = self->mPuffs;
    prim = self->mPrim = PrimNew(kPrimBlended | kPrimTextured | kPrimSpritesTurned, self->mPuffsAtOnce * self->mPieces, self->mRows, 0);
    if (prim == NULL) {
        return -1;
    }
    prim->mHidden |= 0x3000;
    prim->mPriority = -10000;
    prim->mHidden |= 0xE000;
    PrimSetTexture(prim, texture);
    prim->mAlpha = BlendOf(blend);
    ConePuffsMakePrim(prim, texture, self->mRows * (self->mPuffsAtOnce * self->mPieces));
    return 0;
}

/* value: a list of numbers, the first is the message again; or a matrix (0x8000) */
static s32 ConePuffsMessage(ConePuffs* self, s32 message, s32 value) {
    s32* words = (s32*)value;

    switch (message) {
    case 0:
        self->xb0_ = words[1];
        if (self->xb0_ < self->mRows * 2) {
            self->xb0_ = self->mRows * 2;
        }
        self->xb4_ = 3.1415927f * words[3] / 180.0f;
        self->mLifeMin = words[4];
        self->mLifeMax = words[5];
        self->mSpeedMin = words[6] / 100.0f;
        self->mSpeedMax = words[7] / 100.0f;
        self->mPitch = words[8];
        self->mYaw = words[9];
        self->mPitchMin = words[10];
        self->mPitchSpread = words[11];
        self->mYawMin = words[12];
        self->mYawSpread = words[13];
        self->mDepth = words[14] / 100.0f;
        self->mSizeMin = words[15] / 100.0f;
        self->mSizeMax = words[16] / 100.0f;
        self->mGrowthMin = words[17] / 100.0f;
        self->mGrowthMax = words[18] / 100.0f;
        self->mRise = words[19] / 100.0f;
        self->mFade = (f32*)words[20];
        self->mIsOn = 1;
        self->mMakesMore = 1;
        break;
    case 1:
        self->mIsOn = 0;
        self->mMakesMore = 0;
        break;
    case 2:
        self->mMakesMore = 0;
        break;
    case 0x8000:
        self->mAt = *(Matrix*)value;
        self->mPlaceBefore = self->mPlace;
        self->mPlace = self->mAt.mRow[3];
        break;
    default:
        return ActorDefaultMessage(self, message, value);
    }
    return 0;
}

void* NewConePuffs(Matrix* at, s32 count, s32 rows, s32 color, s32 mix, s32 texture, s32 blend) {
    ConePuffs* self = ActorNew(9, kActorNoLowMemory, sizeof(ConePuffs), 0);
    s32 pieces;

    if (self != NULL) {
        ActorSetFuncs(self, (ActorFunc)ConePuffsUpdate, (ActorFunc)ConePuffsEnd);
        self->mActor.mFlags |= 0x80;
        self->mActor.mSibling = NULL;
        self->mActor.mOwner = NULL;
        self->mActor.mChild = NULL;
        self->mActor.mMessage = ActorDefaultMessage;
        self->mPuffs = NULL;
        self->mPrim = NULL;
        self->mAt = *at;
        self->mPuffsAtOnce = 2;
        pieces = rows - 1;
        pieces = count + pieces;
        self->mPieces = pieces / rows;
        self->mRows = rows;
        self->mAlpha = (s32)((u32)color >> 24);
        self->mColor = color;
        self->mIsOn = 0;
        self->mMakesMore = 0;
        self->mLast = NULL;
        self->mPlace = lbl_7F493220;
        self->mPlaceBefore = lbl_7F493220;
        if (mix == -1) {
            s32 part, low, high;

            part = color & 0xFF;
            low = part / self->mPuffsAtOnce - 1;
            high = (255 - part) / self->mPuffsAtOnce - 1;
            self->mMixR = low < high ? low : high;
            part = color >> 8 & 0xFF;
            low = part / self->mPuffsAtOnce - 1;
            high = (255 - part) / self->mPuffsAtOnce - 1;
            self->mMixG = low < high ? low : high;
            part = color >> 16 & 0xFF;
            low = part / self->mPuffsAtOnce - 1;
            high = (255 - part) / self->mPuffsAtOnce - 1;
            self->mMixB = low < high ? low : high;
        } else {
            self->mMixR = mix & 0xFF;
            self->mMixG = mix >> 8 & 0xFF;
            self->mMixB = mix >> 16 & 0xFF;
        }
        self->mCount = 0;
        if (ConePuffsInit(self, texture, blend) < 0) {
            ActorEnd(self);
            return NULL;
        }
        ActorSetMessage(self, (ActorMessageFunc)ConePuffsMessage);
    }
    return self;
}
