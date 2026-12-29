#include "Engine/Actor.h"
#include "Engine/Memory.h"
#include "Engine/Prim.h"
#include "Engine/Vector.h"
#include "Game/EffectMath.h"
#include "Game/ScenePuffs.h"
#include "Game/SmokePlume.h"

/* Puffs that a moving matrix leaves behind, two at each step of its way. They grow, fade and go with the wind. */

typedef struct TrailPuff {
    Vec4 mPlace;                    /* 0x00 */
    f32 mWidth, mHeight;            /* 0x10 */
    s32 mLeft;                      /* 0x18  goes down by 5 a frame */
    struct TrailPuff* mNext;        /* 0x1C */
} TrailPuff;
CHECK_SIZEOF(TrailPuff, 0x20);

typedef struct DriftTrail {
    Actor mActor;                   /* 0x00 */
    Prim* mPrim;                    /* 0x30 */
    f32 mSize;                      /* 0x34 */
    Vec4 mDrift;                    /* 0x38  follows the wind slowly */
    s32 mLife;                      /* 0x48 */
    Matrix mAt;                     /* 0x4C */
    Vec4 mPlace;                    /* 0x8C */
    Vec4 mPlaceBefore;              /* 0x9C  where the last puffs were made */
    s16 mPoints;                    /* 0xAC  of each piece of the prim */
    s16 mPieces;                    /* 0xAE  1 */
    TrailPuff* mPuffs;              /* 0xB0 */
    TrailPuff* mUsed;               /* 0xB4 */
    TrailPuff* mFree;               /* 0xB8 */
    u8 mIsOn;                       /* 0xBC */
    u8 mIsStopped;                  /* 0xBD  no new puffs */
    u8 mEndsAfter;                  /* 0xBE  it goes with its last puff */
    s32 mSteps;                     /* 0xC0  how many places get new puffs in this frame */
    s32 mColor;                     /* 0xC4 */
    s32 mMixR, mMixG, mMixB;        /* 0xC8  every other puff has this much more */
    s32 mPuffsAtOnce;               /* 0xD4  2 */
    u8 mIsMoving;                   /* 0xD8 */
} DriftTrail;
CHECK_SIZEOF(DriftTrail, 0xDC);

static void DriftTrailMove(DriftTrail* self) {
    Vec4 step;
    Vec4 wind;
    Vec4 place = self->mPlace;
    Vec4* point;
    TrailPuff* puff = self->mUsed;
    TrailPuff* before = NULL;
    s32 count = 0;
    PrimSprite* sprite;
    s32 alpha;
    TrailPuff* next;
    f32 part;

    if (puff != NULL) {
        self->mPrim->mBuffer ^= 1;
        point = self->mPrim->mPoints[self->mPrim->mBuffer];
        sprite = self->mPrim->mVertices[self->mPrim->mBuffer];
    }
    EffectScale(&wind, &lbl_7F47ED28, 20.0f / lbl_7F47ED40);
    wind.y = 0.0f;
    self->mDrift.x = 0.98f * self->mDrift.x + 0.02f * wind.x;
    self->mDrift.y = 0.98f * self->mDrift.y + 0.02f * wind.y;
    self->mDrift.z = 0.98f * self->mDrift.z + 0.02f * wind.z;
    while (puff != NULL) {
        next = puff->mNext;
        part = (f32)(self->mLife - puff->mLeft) / self->mLife;
        if (self->mIsOn == 1) {
            f32 speed = 0.2f * RandomBothWays() + 1.0f;

            EffectScale(&step, &self->mDrift, speed * EffectSpeed());
            EffectAdd(&puff->mPlace, &puff->mPlace, &step);
            if (EffectSpeed() == 1.0f) {
                puff->mWidth *= 1.02f;
                puff->mHeight *= 1.02f;
            } else if (EffectSpeed() > 1.0f) {
                puff->mWidth *= 1.02f * 1.02f;
                puff->mHeight *= 1.02f * 1.02f;
            } else {
                puff->mWidth *= sqrtf(1.02f);
                puff->mHeight *= sqrtf(1.02f);
            }
            alpha = (s32)((u32)self->mColor >> 24) * (1.0f - part);
            if (EffectDistance(&puff->mPlace, &self->mPlace) < self->mSize) {
                alpha += 30;
                if (alpha > 255) {
                    alpha = 255;
                }
            }
        }
        puff->mLeft -= 5.0f * EffectSpeed();
        if (self->mIsOn == 0 || puff->mLeft < 0) {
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
        *point = puff->mPlace;
        sprite->r = (self->mColor & 0xFF) + (count % 2 == 1 ? self->mMixR : 0);
        sprite->g = (self->mColor >> 8 & 0xFF) + (count % 2 == 1 ? self->mMixG : 0);
        sprite->b = (self->mColor >> 16 & 0xFF) + (count % 2 == 1 ? self->mMixB : 0);
        sprite->a = alpha;
        sprite->mWidth = puff->mWidth;
        sprite->mHeight = puff->mHeight;
        puff = next;
        point++;
        sprite++;
        count++;
    }
    if (count != 0) {
        for (; count < self->mPoints * self->mPieces; count++) {
            sprite->r = 0;
            sprite->g = 0;
            sprite->b = 0;
            sprite->a = 0;
            sprite->mWidth = 0;
            sprite->mHeight = 0;
            sprite++;
            *point++ = lbl_7F493220;
        }
        self->mPrim->mHidden &= ~kPrimHidden;
    } else {
        self->mPrim->mHidden |= kPrimHidden;
        if (self->mEndsAfter == 1) {
            ActorEnd(self);
        }
    }
    if (self->mIsOn == 1 && self->mIsStopped == 0) {
        Vec4 from = self->mPlaceBefore;
        f32 y, x, z;
        f32 xx, yy, zz;

        x = from.x - place.x;
        y = from.y - place.y;
        z = from.z - place.z;
        xx = x * x;
        yy = y * y;
        zz = z * z;
        self->mSteps = SqrtAbs(xx + yy + zz) / (self->mSize / 3.0f);
        if (self->mSteps > 0) {
            self->mIsMoving = 1;
        } else {
            self->mIsMoving = 0;
        }
    } else {
        self->mSteps = 0;
    }
}

/* New puffs all along the way since the last ones, some more or less beside it. */
static void DriftTrailStart(DriftTrail* self) {
    Vec4 way;
    Vec4 step;
    Vec4 place;
    Vec4 up;
    Vec4 at;
    Vec4 side;
    s32 i, k;
    TrailPuff* puff;
    s32 life;
    f32 size, angle;

    life = self->mLife;
    up.x = 1.0f;
    up.y = 0.0f;
    up.z = 0.0f;
    up.w = 1.0f;
    place = self->mPlace;
    size = 1.0f / self->mSteps;
    EffectSubtract(&way, &place, &self->mPlaceBefore);
    EffectScale(&way, &way, size);
    for (i = 0; i < self->mSteps; i++) {
        at = self->mPlaceBefore;
        EffectScale(&step, &way, i + 1);
        EffectAdd(&at, &at, &step);
        at.x += self->mSize / 2.0f * RandomBothWays();
        at.y += self->mSize / 2.0f * RandomBothWays();
        at.z += self->mSize / 2.0f * RandomBothWays();
        size = self->mSize * (0.4f * RandomBothWays() + 1.2f);
        angle = 2.0f * 3.1415937f * RandomBothWays();
        for (k = 0; k < self->mPuffsAtOnce; k++) {
            puff = self->mFree;
            if (puff == NULL) {
                return;
            }
            self->mFree = puff->mNext;
            puff->mNext = self->mUsed;
            self->mUsed = puff;
            puff->mPlace = at;
            if (k > 0) {
                side = up;
                EffectDirection(&side, &side);
                EffectScale(&side, &side, 100.0f);
                EffectAdd(&puff->mPlace, &puff->mPlace, &side);
            }
            puff->mWidth = size * SinFolded(1.5707964f + angle);
            puff->mHeight = size * SinFolded(angle);
            puff->mLeft = life;
        }
    }
}

static void DriftTrailUpdate(DriftTrail* self) {
    if (self->mIsMoving == 1) {
        self->mPlaceBefore = self->mPlace;
    }
    self->mPlace = self->mAt.mRow[3];
    DriftTrailMove(self);
    DriftTrailStart(self);
}

static void DriftTrailEnd(DriftTrail* self) {
    if (self->mPrim != NULL) {
        self->mPrim = fn_7F1C6BB4(self->mPrim);
    }
    if (self->mPuffs != NULL) {
        MemoryFreeLater(self->mPuffs);
    }
}

static void DriftTrailLink(TrailPuff* puff, s32 count) {
    s32 i;

    for (i = 0; i < count - 1; i++) {
        puff->mNext = puff + 1;
        puff++;
    }
    puff->mNext = NULL;
}

static void DriftTrailMakePrim(Prim* prim, Texture* texture, s32 count, s32 size) {
    s32 i;
    Vec4* point0 = prim->mPoints[0];
    Vec4* point1 = prim->mPoints[1];
    PrimSprite* sprite0 = prim->mVertices[0];
    PrimSprite* sprite1 = prim->mVertices[1];
    f32 value, angle;

    for (i = 0; i < count; i++) {
        *point0 = lbl_7F493220;
        *point1 = lbl_7F493220;
        value = 32.0f * (1.0f + RandomBothWays());
        sprite0->r = sprite1->r = value;
        sprite0->g = sprite1->g = value;
        sprite0->b = sprite1->b = value;
        sprite0->a = sprite1->a = 0;
        sprite0->u0 = sprite1->u0 = 0;
        sprite0->v0 = sprite1->v0 = 0;
        sprite0->u1 = sprite1->u1 = 0x1000;
        sprite0->v1 = sprite1->v1 = 0x1000;
        value = size;
        angle = 2.0f * 3.1415937f * RandomBothWays();
        sprite0->mWidth = sprite1->mWidth = value * SinFolded(1.5707964f + angle);
        sprite0->mHeight = sprite1->mHeight = value * SinFolded(angle);
        point0++;
        point1++;
        sprite0++;
        sprite1++;
    }
}

static s32 DriftTrailInit(DriftTrail* self, s32 name, s32 blend) {
    Prim* prim;
    Texture* texture;

    texture = TextureFind(name);
    if (texture == NULL) {
        return -1;
    }
    if (self->mPoints * self->mPieces < 2) {
        return -1;
    }
    self->mPuffs = GV_AllocMemory(self->mPieces * (self->mPoints * sizeof(TrailPuff)));
    if (self->mPuffs == NULL) {
        return -1;
    }
    DriftTrailLink(self->mPuffs, self->mPoints * self->mPieces);
    self->mUsed = NULL;
    self->mFree = self->mPuffs;
    self->mDrift = lbl_7F493220;
    prim = self->mPrim = PrimNew(kPrimBlended | kPrimTextured | kPrimSpritesTurned, self->mPoints, self->mPieces, 0);
    if (prim == NULL) {
        return -1;
    }
    prim->mHidden |= 0x3000;
    prim->mPriority = -10000;
    prim->mHidden |= 0xE000;
    PrimSetTexture(prim, texture);
    prim->mAlpha = BlendOf(blend);
    DriftTrailMakePrim(prim, texture, self->mPoints * self->mPieces, self->mSize);
    return 0;
}

/* value: a list of numbers, the first is the message again; or a matrix (0x8000) */
static s32 DriftTrailMessage(DriftTrail* self, s32 message, s32 value) {
    s32* words = (s32*)value;

    switch (message) {
    case 0:
        self->mSize = words[1] * 4;
        self->mLife = words[2] - 100 > 0 ? words[2] - 100 : 0;
        self->mIsOn = 1;
        self->mIsStopped = 0;
        self->mIsMoving = 0;
        self->mPlace = self->mAt.mRow[3];
        self->mPlaceBefore = self->mPlace;
        break;
    case 1:
        self->mIsOn = 0;
        break;
    case 2:
        self->mIsStopped = 1;
        break;
    case 3:
        self->mEndsAfter = 1;
        break;
    case 0x8000:
        self->mAt = *(Matrix*)value;
        break;
    default:
        return ActorDefaultMessage(self, message, value);
    }
    return 0;
}

void* NewDriftTrail(Matrix* at, s32 count, s32 color, s32 mix, s32 texture, s32 blend) {
    DriftTrail* self = ActorNew(9, kActorNoLowMemory, sizeof(DriftTrail), 0);

    if (self != NULL) {
        ActorSetFuncs(self, (ActorFunc)DriftTrailUpdate, (ActorFunc)DriftTrailEnd);
        self->mActor.mFlags |= 0x80;
        self->mActor.mSibling = NULL;
        self->mActor.mOwner = NULL;
        self->mActor.mChild = NULL;
        self->mActor.mMessage = ActorDefaultMessage;
        self->mAt = *at;
        self->mPoints = count + 256;
        self->mPieces = 1;
        self->mSize = 250.0f;
        self->mLife = 300;
        self->mIsOn = 0;
        self->mIsStopped = 0;
        self->mEndsAfter = 0;
        self->mColor = color;
        self->mSteps = 0;
        self->mPuffsAtOnce = 2;
        self->mIsMoving = 0;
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
        self->mPlace = lbl_7F493220;
        self->mPlaceBefore = lbl_7F493220;
        if (DriftTrailInit(self, texture, blend) < 0) {
            ActorEnd(self);
            return NULL;
        }
        ActorSetMessage(self, (ActorMessageFunc)DriftTrailMessage);
    }
    return self;
}
