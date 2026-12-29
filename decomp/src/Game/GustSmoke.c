#include "Engine/Actor.h"
#include "Engine/Matrix.h"
#include "Engine/Prim.h"
#include "Engine/System.h"
#include "Engine/Transform.h"
#include "Game/SceneGust.h"
#include "Runtime/String.h"

/* A cloud of smoke that a gust drives along the ground: slower and slower, each puff grows and fades. A part of Game/SceneGust.c. */

typedef struct GustPuff {
    f32 x00_;                       /* 0x00  0 */
    f32 mLife;                      /* 0x04  frames */
    f32 mLength;                    /* 0x08 */
    Vec4 mVelocity;                 /* 0x0C */
    s16 mSize;                      /* 0x1C */
    f32 mAngle;                     /* 0x20  its width and height are the cosine and the sine */
    f32 mGroundY;                   /* 0x24  only set */
    s16 mIsGone;                    /* 0x28 */
    Vec4 mWay;                      /* 0x2C  only set: the farther from the middle, the shorter */
    s16 mPicture;                   /* 0x3C  0 to 29 */
} GustPuff;
CHECK_SIZEOF(GustPuff, 0x40);

typedef struct GustSmoke {
    Actor mActor;                   /* 0x00 */
    Prim* mPrim;                    /* 0x30 */
    Texture* mTexture;              /* 0x34 */
    Vec4 mWay;                      /* 0x38  length 1, level */
    u8 x48_[0x14];
    u32 mColor;                     /* 0x5C */
    u32 mFadeColor;                 /* 0x60 */
    Vec mPlace;                     /* 0x64 */
    u8 x70_[4];
    Matrix mAt;                     /* 0x74 */
    s32 mFrames;                    /* 0xB4  a puff lives */
    u8 xb8_[4];
    s32 mCount;                     /* 0xBC */
    f32 mTime;                      /* 0xC0  frames */
    f32 mTick;                      /* 0xC4  the next one that the puffs are slowed down in */
    s32 mPictureTime;               /* 0xC8  frames for each picture */
    s32 mFades;                     /* 0xCC */
    u8 xd0_[4];
    s32 mWait;                      /* 0xD4  for the next picture */
    f32 mDistance;                  /* 0xD8 */
    s32 mSeed;                      /* 0xDC */
    GustPuff mPuffs[1];             /* 0xE0  mCount */
} GustSmoke;
CHECK_OFFSETOF(GustSmoke, mPuffs, 0xE0);

/* The texture has 8 x 4 pictures of the smoke, 30 of them used. */
static void PuffSetPicture(PrimSprite* sprite, Texture* texture, s32 picture) {
    s32 column, row;

    if (picture >= 30) {
        picture %= 30;
    }
    column = picture % 8;
    row = picture / 8;
    sprite->u0 = 4096.0f * (column / 8.0f);
    sprite->v0 = 4096.0f * (row / 4.0f);
    sprite->u1 = 4096.0f * ((column + 1) / 8.0f);
    sprite->v1 = 4096.0f * ((row + 1) / 4.0f);
}

static void PuffStart(GustSmoke* self, GustPuff* puff) {
    puff->x00_ = 0.0f;
    puff->mAngle = 3.1415927f * RandomNext01(&self->mSeed);
}

static void PuffSet(GustSmoke* self, GustPuff* puff) {
    PSVEC4Scale(&self->mWay, &puff->mVelocity, 200.0f * RandomNext01(&self->mSeed));
    puff->mLife = self->mFrames;
    puff->mLength = puff->mLife;
    puff->mGroundY = self->mPlace.y;
    puff->mSize = 800;
    puff->mIsGone = 0;
}

static void PuffGrow(GustPuff* puff) {
    f32 length = puff->mLength;
    f32 life = puff->mLife;
    f32 rest = length > 60.0f ? length - 60.0f : 0.0f;
    f32 part;

    life -= rest;
    length -= rest;
    part = life / length;
    if (part < 0.0f) {
        part = 0.0f;
    }
    part = 0.1f * part;
    puff->mSize = part * (5400.0f * part) + puff->mSize;
}

/* 1: its time is over */
static s32 PuffAge(GustPuff* puff) {
    puff->mLife -= lbl_7F47E5D0;
    if (puff->mLife < 0.0f) {
        return 1;
    }
    return 0;
}

/* The square of a point's distance from a line. */
static f32 LineDistance(const Vec4* from, const Vec4* way, const Vec4* at) {
    Vec4 to;
    f32 along, length;

    PSVEC4Subtract(at, from, &to);
    to.w = 0.0f;
    along = PSVECDotProduct(way, &to);
    length = PSVECDotProduct(way, way);
    along = along * along / length;
    return PSVECDotProduct(&to, &to) - along;
}

static void GustSmokeUpdate(GustSmoke* self) {
    s32 k, i;
    Vec4* point;
    Vec4* pointBefore;
    PrimSprite* sprite;
    PrimSprite* spriteBefore;       /* never moved on: the game's mistake */
    GustPuff* puff;
    s32 count, ticks;
    Vec4 step;
    s32 buffer;
    f32 speed;

    speed = lbl_7F47E5D0;
    puff = self->mPuffs;
    count = self->mCount;
    ticks = 0;
    self->mTime += speed;
    self->mPrim->mBuffer ^= 1;
    buffer = self->mPrim->mBuffer;
    point = self->mPrim->mPoints[buffer];
    pointBefore = self->mPrim->mPoints[1 - buffer];
    sprite = self->mPrim->mVertices[buffer];
    spriteBefore = self->mPrim->mVertices[1 - buffer];
    while (self->mTime >= self->mTick) {
        self->mTick += 1.0f;
        ticks++;
    }
    if (!self->mFades && self->mTime >= 6.0f) {
        self->mFades = 1;
        self->mPrim->mAlpha = 0x44;
    }
    for (i = 0; i < count; i++, puff++, point++, pointBefore++, sprite++) {
        if (puff->mIsGone == 1) {
            sprite->mWidth = sprite->mHeight = 0;
        } else {
            s32 left = ticks;

            PSVEC4Scale(&puff->mVelocity, &step, speed);
            PSVEC4Add(&step, pointBefore, point);
            for (; left > 0; left--) {
                PSVEC4Scale(&puff->mVelocity, &puff->mVelocity, 0.95f);
                puff->mVelocity.y = 5.0f * speed;
            }
            sprite->mWidth = puff->mSize * cosf(puff->mAngle);
            sprite->mHeight = puff->mSize * sinf(puff->mAngle);
            if (self->mWait <= 0) {
                if (++puff->mPicture >= 30) {
                    puff->mPicture -= 30;
                }
            }
            PuffSetPicture(sprite, self->mTexture, puff->mPicture);
            k = ticks;
            if (ticks > 0) {
                for (; k > 0; k--) {
                    if (!self->mFades) {
                        sprite->a = self->mColor >> 24;
                    } else {
                        sprite->a = (s32)(self->mFadeColor >> 24) * puff->mLife / puff->mLength;
                    }
                    PuffGrow(puff);
                    sprite->r = self->mFadeColor;
                    sprite->g = self->mFadeColor >> 8;
                    sprite->b = self->mFadeColor >> 16;
                }
            } else {
                sprite->r = spriteBefore->r;
                sprite->g = spriteBefore->g;
                sprite->b = spriteBefore->b;
                sprite->a = spriteBefore->a;
            }
            if (!self->mFades) {
                sprite->r = self->mColor;
                sprite->g = self->mColor >> 8;
                sprite->b = self->mColor >> 16;
                sprite->a = self->mColor >> 24;
            }
            if (PuffAge(puff)) {
                puff->mIsGone = 1;
            }
        }
    }
    if (self->mTime < 6.0f) {
        self->mPictureTime = 1;
    }
    if (self->mTime < 20.0f) {
        self->mPictureTime = 2;
    } else if (self->mTime < 60.0f) {
        self->mPictureTime = 4;
    } else {
        self->mPictureTime = 6;
    }
    if (self->mWait > 0) {
        self->mWait = self->mWait - lbl_7F47E5D0;
    } else {
        self->mWait = self->mPictureTime;
    }
}

static void GustSmokeEnd(GustSmoke* self) {
    self->mPrim = fn_7F1C6BB4(self->mPrim);
}

static s32 GustSmokeSetUp(GustSmoke* self, Prim* prim, Texture* texture, f32 distance) {
    Vec4 at;                        /* its w is never set */
    Vec4 offset;
    Angles turn, turnBefore;
    Vec4* point;
    PrimSprite* sprite;
    s32 i, count;
    f32 angle, radius, length;
    s32 n;

    RandomNextBothWays(&self->mSeed);
    count = self->mCount;
    n = 0;
    at.x = self->mAt.mRow[3].x;
    at.y = self->mAt.mRow[3].y;
    at.z = self->mAt.mRow[3].z;
    PSVEC4Scale(&self->mWay, &offset, distance);
    PSVEC4Add(&at, &offset, &at);
    turnBefore = turn;                  /* the game copies 16 bytes here, the angles and half of the offset behind them, as if */
    turn = *(Angles*)&offset;           /* the angles were a Vec4; only the unused w of the angles keeps any of it */
    prim->mPriority = 0;
    PrimSetTexture(prim, texture);
    prim->mAlpha = 0x48;
    point = prim->mPoints[0];
    sprite = prim->mVertices[0];
    turn.x = 0;
    turn.y = 0;
    for (i = 0; i < count; i++) {
        *point = at;
        angle = 6.2831855f * RandomNext01(&self->mSeed);
        radius = 750.0f * RandomNext01(&self->mSeed);
        point->x += radius * cosf(angle);
        point->z += radius * sinf(angle);
        length = LineDistance(&at, &self->mWay, point);
        if (length < 1.0f) {
            length = 2000.0f;
        } else {
            length = 2000.0f / sqrtf(length);
        }
        PSVEC4Scale(&self->mWay, &self->mPuffs[n].mWay, length);
        /* random numbers and angles that nothing comes of */
        RandomNext01(&self->mSeed);
        angle = 0.03f * (2.0f * 3.1415937f * RandomNext01(&self->mSeed));
        cosf(angle);
        sinf(angle);
        turn.z = RandomNext(&self->mSeed) & 0xFFF;
        TransformMake(&lbl_7F493220, &turn);
        RandomNext01(&self->mSeed);
        sprite->mWidth = 0;
        sprite->mHeight = 0;
        self->mPuffs[n].mPicture = i % 30;
        PuffSetPicture(sprite, texture, self->mPuffs[n].mPicture);
        sprite->r = self->mColor;
        sprite->g = self->mColor >> 8;
        sprite->b = self->mColor >> 16;
        sprite->a = self->mColor >> 24;
        sprite->mWidth = 1000;
        sprite->mHeight = 1000;
        PuffStart(self, &self->mPuffs[n]);
        PuffSet(self, &self->mPuffs[n]);
        point++;
        sprite++;
        n++;
    }
    memcpy(prim->mPoints[1], prim->mPoints[0], count * sizeof(Vec4));
    memcpy(prim->mVertices[1], prim->mVertices[0], count * sizeof(PrimSprite));
    return 1;
}

static s32 GustSmokeInit(GustSmoke* self, f32 distance) {
    Prim* prim;
    Texture* texture;

    prim = self->mPrim = PrimNew(0xE0005, 1, self->mCount, 0);
    if (prim == NULL) {
        return -1;
    }
    self->mTexture = texture = TextureFind(0xF7C767);     /* "smoke_msk" */
    GustSmokeSetUp(self, prim, texture, distance);
    return 0;
}

static s32 GustSmokeMessage(void* data, s32 message, s32 value) {
    GustSmoke* self = data;

    switch (message) {
    case 0:
        ((GustSmoke*)data)->mPrim->mHidden &= ~kPrimHidden;
        ActorSetUpdate(self, (ActorFunc)GustSmokeUpdate);
        break;
    case 1:
        break;
    case 0x8000:
        self->mAt = *(Matrix*)value;
        break;
    default:
        return ActorDefaultMessage(self, message, value);
    }
    return 0;
}

void* NewGustSmoke(const Matrix* at, s32 count, s32 frames, s32 color, s32 fadeColor, f32 distance) {
    Vec4 way = {0.0f, 0.0f, 1.0f, 0.0f};
    GustSmoke* self = ActorNew(9, kActorNoLowMemory, sizeof(GustSmoke) - sizeof(GustPuff) + count * sizeof(GustPuff), 0);

    if (self != NULL) {
        Matrix turn;

        ActorSetFuncs(self, (ActorFunc)GustSmokeUpdate, (ActorFunc)GustSmokeEnd);
        self->mActor.mFlags |= 0x80;
        self->mActor.mSibling = NULL;
        self->mActor.mOwner = NULL;
        self->mActor.mChild = NULL;
        self->mActor.mMessage = ActorDefaultMessage;
        self->mAt = *at;
        self->mAt.mRow[3].y += 200.0f;
        turn = *at;
        turn.mRow[3].x = turn.mRow[3].y = turn.mRow[3].z = 0.0f;
        MatrixApply(&turn, &way, &self->mWay);
        self->mWay.y = 0.0f;
        VecNormalize(&self->mWay, &self->mWay);
        self->mSeed = 0;
        self->mFrames = frames * 60 / 300;
        self->mColor = color;
        self->mFadeColor = fadeColor;
        self->mCount = count;
        self->mTick = 1.0f;
        self->mPlace.x = at->mRow[3].x;
        self->mPlace.y = at->mRow[3].y;
        self->mPlace.z = at->mRow[3].z;
        self->mPictureTime = self->mWait = 1;
        self->mDistance = distance;
        if (GustSmokeInit(self, distance) < 0) {
            ActorEnd(self);
            return NULL;
        }
        ActorSetMessage(self, GustSmokeMessage);
    }
    return self;
}

/* The same puffs again from another place. */
void GustSmokeRestart(void* gust, const Matrix* at) {
    GustSmoke* self = gust;
    Vec4 way = {0.0f, 0.0f, 1.0f, 0.0f};
    Matrix turn;

    self->mAt = *at;
    self->mAt.mRow[3].y += 200.0f;
    turn = *at;
    turn.mRow[3].x = turn.mRow[3].y = turn.mRow[3].z = 0.0f;
    MatrixApply(&turn, &way, &self->mWay);
    self->mWay.y = 0.0f;
    VecNormalize(&self->mWay, &self->mWay);
    self->mSeed = 0;
    GustSmokeSetUp(self, self->mPrim, self->mTexture, self->mDistance);
    self->mFades = 0;
    self->mTime = 0.0f;
    self->mTick = 1.0f;
}
