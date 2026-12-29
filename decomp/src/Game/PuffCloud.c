#include "Engine/Actor.h"
#include "Engine/Memory.h"
#include "Engine/Prim.h"
#include "Engine/System.h"
#include "Engine/Texture.h"
#include "Engine/Transform.h"
#include "Game/CurveTools.h"
#include "Game/PuffCloud.h"
#include "Game/SmokePlume.h"
#include "Runtime/String.h"

#define PI 3.1415937f                /* so in the game */

enum { kPictures = 30, kPicturesInRow = 8, kPuffsMost = 255, kPoints = 1 };     /* kPoints: of a puff */

typedef struct CloudPuff {
    Vec4 mSpeed;                    /* 0x00  w isn't set */
    f32 mWidth, mWidthGrowth;       /* 0x10  at first, and what it gains in all */
    f32 mHeight, mHeightGrowth;     /* 0x18 */
    f32 mPicture;                   /* 0x20  of a film */
    u16 mSwayX, mSwayZ;             /* 0x24  degrees */
} CloudPuff;
CHECK_SIZEOF(CloudPuff, 0x28);

typedef struct PuffCloud {
    Actor mActor;                   /* 0x00 */
    Texture* mTexture;              /* 0x30 */
    Prim* mPrim;                    /* 0x34 */
    s32 mCount;                     /* 0x38 */
    CloudPuff* mPuffs;              /* 0x3C */
    Matrix* mPlace;                 /* 0x40 */
    f32 mFall;                      /* 0x44  speed */
    f32 mGravity;                   /* 0x48 */
    f32 mLeft;                      /* 0x4C  frames */
    f32 mLife;                      /* 0x50  the same at first */
    f32 mFadeIn, mFadeOut;          /* 0x54  parts of its life: the alpha is whole from the first to the second */
    f32 x5c_;                       /* 0x5C  not read here */
    f32 mGrowIn, mGrowOut;          /* 0x60  the same for the size */
    u32 mColor, mColor2;            /* 0x68 */
    f32 mAlpha;                     /* 0x70 */
    f32 mSway;                      /* 0x74  never set here: 0 */
    s32 mSwayStep;                  /* 0x78  degrees a frame; the same */
    s32 mFlags;                     /* 0x7C */
    s32 mIsFilm;                    /* 0x80  30 pictures in the texture, not one */
    f32 mDrag;                      /* 0x84  1: none */
    f32 mPushOn;                    /* 0x88  0 or 1 */
    f32 mWind;                      /* 0x8C  how much of the wind it takes */
    Vec4 mPush;                     /* 0x90 */
} PuffCloud;
CHECK_SIZEOF(PuffCloud, 0xA0);

/* Up to 1 until first, down from second on. */
static f32 PartInOut(f32 part, f32 first, f32 second) {
    if (part < first) {
        return part / first;
    }
    if (part < second) {
        return 1.0f;
    }
    return 1.0f - (part - second) / (1.0f - second);
}

/* The five updates share these. */
#define CLOUD_BEGIN(self)                                                                 \
    pushX = lbl_7F47ED28.x * self->mWind + self->mPush.x * self->mPushOn;                 \
    pushY = lbl_7F47ED28.y * self->mWind + self->mPush.y * self->mPushOn;                 \
    pushZ = lbl_7F47ED28.z * self->mWind + self->mPush.z * self->mPushOn;                 \
    self->mPrim->mBuffer ^= 1;                                                            \
    buffer = self->mPrim->mBuffer;                                                        \
    part = self->mLeft / self->mLife;                                                     \
    part = 1.0f - part

#define CLOUD_FALL(self) self->mFall -= self->mGravity * lbl_7F47E5D0

#define CLOUD_POINTERS(self)                                                              \
    CLOUD_FALL(self);                                                                     \
    sprite = self->mPrim->mVertices[buffer];                                              \
    point = self->mPrim->mPoints[buffer];                                                 \
    before = self->mPrim->mPoints[1 - buffer]

#define CLOUD_MOVE(self, i)                                                               \
    point->x = before->x + lbl_7F47E5D0 * (pushX + self->mPuffs[i].mSpeed.x);             \
    point->y = before->y + lbl_7F47E5D0 * (self->mFall + (pushY + self->mPuffs[i].mSpeed.y)); \
    point->z = before->z + lbl_7F47E5D0 * (pushZ + self->mPuffs[i].mSpeed.z);             \
    self->mPuffs[i].mSpeed.x -= lbl_7F47E5D0 * ((1.0f - self->mDrag) * self->mPuffs[i].mSpeed.x); \
    self->mPuffs[i].mSpeed.y -= lbl_7F47E5D0 * ((1.0f - self->mDrag) * self->mPuffs[i].mSpeed.y); \
    self->mPuffs[i].mSpeed.z -= lbl_7F47E5D0 * ((1.0f - self->mDrag) * self->mPuffs[i].mSpeed.z)

#define CLOUD_PICTURE(self, i)                                                            \
    self->mPuffs[i].mPicture += lbl_7F47E5D0;                                             \
    if (self->mPuffs[i].mPicture >= 30.0f) {                                              \
        self->mPuffs[i].mPicture = 0.0f;                                                  \
    }                                                                                     \
    u = (s32)self->mPuffs[i].mPicture % kPicturesInRow * (32.0f * (texture->mScaleU / 255.0f)) + texture->mU; \
    v = (s32)self->mPuffs[i].mPicture / kPicturesInRow * (64.0f * (texture->mScaleV / 255.0f)) + texture->mV; \
    width = 31.0f * (texture->mScaleU / 255.0f);                                          \
    height = 63.0f * (texture->mScaleV / 255.0f);                                         \
    sprite->u0 = ToTexCoord(u);                                                           \
    sprite->v0 = ToTexCoord(v);                                                           \
    sprite->u1 = ToTexCoord(width + u);                                                          \
    sprite->v1 = ToTexCoord(height + v)

#define CLOUD_SWAY(self, i)                                                               \
    self->mPuffs[i].mSwayX += self->mSwayStep;                                            \
    self->mPuffs[i].mSwayZ += self->mSwayStep;                                            \
    point->x += self->mSway * lbl_7F47E5D0 * SinDegrees(&self->mPuffs[i].mSwayX);         \
    point->z += self->mSway * lbl_7F47E5D0 * SinDegrees(&self->mPuffs[i].mSwayZ)

#define CLOUD_SIZE(self, i)                                                               \
    sprite->mWidth = size * self->mPuffs[i].mWidthGrowth + self->mPuffs[i].mWidth;        \
    sprite->mHeight = size * self->mPuffs[i].mHeightGrowth + self->mPuffs[i].mHeight

#define CLOUD_END(self)                                                                   \
    self->mLeft -= lbl_7F47E5D0;                                                          \
    if (self->mLeft <= 0.0f) {                                                            \
        ActorEnd(self);                                                                   \
    }

static void PuffCloudUpdatePlain(PuffCloud* self) {
    f32 pushX, pushY, pushZ, part, alpha, size;
    s32 buffer, i, k;
    Vec4* point;
    Vec4* before;
    PrimSprite* sprite;

    CLOUD_BEGIN(self);
    alpha = self->mAlpha * PartInOut(part, self->mFadeIn, self->mFadeOut);
    size = PartInOut(part, self->mGrowIn, self->mGrowOut);
    CLOUD_FALL(self);
    point = self->mPrim->mPoints[buffer];
    sprite = self->mPrim->mVertices[buffer];
    before = self->mPrim->mPoints[1 - buffer];
    for (i = 0; i < self->mCount; i++) {
        for (k = 0; k < kPoints; k++) {
            CLOUD_MOVE(self, i);
            sprite->a = alpha;
            CLOUD_SIZE(self, i);
            point++;
            before++;
            sprite++;
        }
    }
    CLOUD_END(self);
}

/* From mColor2 at its thickest to mColor. */
static void PuffCloudUpdateColors(PuffCloud* self) {
    f32 pushY, pushZ, pushX, part, alpha, red, green, blue, size, second, rest;
    s32 buffer, i;
    PrimSprite* sprite;
    s32 k;
    Vec4* point;
    Vec4* before;

    CLOUD_BEGIN(self);
    second = PartInOut(part, self->mFadeIn, self->mFadeOut);
    alpha = self->mAlpha * second;
    rest = 1.0f - second;
    red = (s32)(self->mColor & 0xFF) * rest;
    green = (s32)(self->mColor >> 8 & 0xFF) * rest;
    blue = (s32)(self->mColor >> 16 & 0xFF) * rest;
    red += (s32)(self->mColor2 & 0xFF) * second;
    green += (s32)(self->mColor2 >> 8 & 0xFF) * second;
    blue += (s32)(self->mColor2 >> 16 & 0xFF) * second;
    size = PartInOut(part, self->mGrowIn, self->mGrowOut);
    CLOUD_FALL(self);
    point = self->mPrim->mPoints[buffer];
    sprite = self->mPrim->mVertices[buffer];
    before = self->mPrim->mPoints[1 - buffer];
    for (i = 0; i < self->mCount; i++) {
        for (k = 0; k < kPoints; k++) {
            CLOUD_MOVE(self, i);
            sprite->r = red;
            sprite->g = green;
            sprite->b = blue;
            sprite->a = alpha;
            CLOUD_SIZE(self, i);
            point++;
            before++;
            sprite++;
        }
    }
    CLOUD_END(self);
}

static void PuffCloudUpdateFilm(PuffCloud* self) {
    f32 size, pushZ, pushY, pushX, v, u, alpha, part, width, height;
    s32 i, k;
    PrimSprite* sprite;
    Vec4* point;
    Vec4* before;
    Texture* texture = self->mTexture;
    s32 buffer;

    CLOUD_BEGIN(self);
    alpha = self->mAlpha * PartInOut(part, self->mFadeIn, self->mFadeOut);
    size = PartInOut(part, self->mGrowIn, self->mGrowOut);
    CLOUD_POINTERS(self);
    for (i = 0; i < self->mCount; i++) {
        for (k = 0; k < kPoints; k++) {
            CLOUD_MOVE(self, i);
            CLOUD_PICTURE(self, i);
            sprite->a = alpha;
            CLOUD_SIZE(self, i);
            point++;
            before++;
            sprite++;
        }
    }
    CLOUD_END(self);
}

static void PuffCloudUpdateSway(PuffCloud* self) {
    f32 alpha, size, pushX, pushY, pushZ, part;
    s32 i, k;
    PrimSprite* sprite;
    Vec4* point;
    Vec4* before;
    s32 buffer;

    CLOUD_BEGIN(self);
    alpha = self->mAlpha * PartInOut(part, self->mFadeIn, self->mFadeOut);
    size = PartInOut(part, self->mGrowIn, self->mGrowOut);
    CLOUD_POINTERS(self);
    for (i = 0; i < self->mCount; i++) {
        for (k = 0; k < kPoints; k++) {
            CLOUD_MOVE(self, i);
            CLOUD_SWAY(self, i);
            sprite->a = alpha;
            CLOUD_SIZE(self, i);
            point++;
            before++;
            sprite++;
        }
    }
    CLOUD_END(self);
}

static void PuffCloudUpdateFilmSway(PuffCloud* self) {
    f32 size, pushZ, pushY, pushX, v, u, alpha, part, width, height;
    s32 i, k;
    PrimSprite* sprite;
    Vec4* point;
    Vec4* before;
    Texture* texture = self->mTexture;
    s32 buffer;

    CLOUD_BEGIN(self);
    alpha = self->mAlpha * PartInOut(part, self->mFadeIn, self->mFadeOut);
    size = PartInOut(part, self->mGrowIn, self->mGrowOut);
    CLOUD_POINTERS(self);
    for (i = 0; i < self->mCount; i++) {
        for (k = 0; k < kPoints; k++) {
            CLOUD_MOVE(self, i);
            CLOUD_PICTURE(self, i);
            CLOUD_SWAY(self, i);
            sprite->a = alpha;
            CLOUD_SIZE(self, i);
            point++;
            before++;
            sprite++;
        }
    }
    CLOUD_END(self);
}

static void PuffCloudUpdate(PuffCloud* self) {
    if (self->mFlags & kCloudPlain) {
        if (self->mFlags & kCloudTwoColors) {
            PuffCloudUpdateColors(self);
        } else {
            PuffCloudUpdatePlain(self);
        }
    } else if (self->mFlags & kCloudFilm) {
        if (self->mFlags & (kCloudPlain | kCloudFilm)) {    /* always */
            PuffCloudUpdateFilmSway(self);
        } else {
            PuffCloudUpdateFilm(self);
        }
    } else {
        PuffCloudUpdateSway(self);
    }
}

static void PuffCloudEnd(PuffCloud* self) {
    if (self->mPuffs != NULL) {
        GV_FreeMemory(self->mPuffs);
    }
    self->mPrim = EffectPrimEnd(self->mPrim);
}

static s32 PuffCloudInit(PuffCloud* self, Matrix* at, PuffCloudKind* kind) {
    u16 angle;
    Matrix place;
    f32 range, speed, out, turn;
    s32 i;

    self->mFlags = kind->mFlags;
    self->mCount = kind->mCount;
    if (self->mCount > kPuffsMost) {
        self->mCount = kPuffsMost;
    }
    self->mPlace = at;
    place = *self->mPlace;
    self->mPuffs = GV_AllocMemory(kind->mCount * sizeof(CloudPuff));
    if (self->mPuffs == NULL) {
        return 0;
    }
    self->mGravity = kind->mGravity;
    range = kind->mSpeedMost - kind->mSpeedLeast;
    if (range < 0.0f) {
        range = 0.0f;
    }
    for (i = 0; i < self->mCount; i++) {
        speed = range * Random01() + kind->mSpeedLeast;
        angle = RandomBelow(kind->mSpread);
        out = SinDegrees(&angle);
        self->mPuffs[i].mSpeed.x = SinDegrees(&angle);
        angle += 90;
        self->mPuffs[i].mSpeed.y = SinDegrees(&angle);
        angle = RandomBelow(360);
        self->mPuffs[i].mSpeed.x = out * SinDegrees(&angle);
        angle += 90;
        self->mPuffs[i].mSpeed.z = out * SinDegrees(&angle);
        self->mPuffs[i].mSpeed.x *= speed;
        self->mPuffs[i].mSpeed.y *= speed;
        self->mPuffs[i].mSpeed.z *= speed;
        if (self->mFlags & kCloudTurned) {
            TransformSet(&place);
            TransformDirections(&self->mPuffs[i].mSpeed, &self->mPuffs[i].mSpeed, 1);
        }
        turn = 2.0f * PI * Random01();
        self->mPuffs[i].mWidth = kind->mSizeFirst * cosf(turn);
        self->mPuffs[i].mWidthGrowth = kind->mSizeLast * cosf(turn) - self->mPuffs[i].mWidth;
        self->mPuffs[i].mHeight = kind->mSizeFirst * sinf(turn);
        self->mPuffs[i].mHeightGrowth = kind->mSizeLast * sinf(turn) - self->mPuffs[i].mHeight;
        self->mPuffs[i].mPicture = RandomBelow(kPictures);
        self->mPuffs[i].mSwayX = 0;
        self->mPuffs[i].mSwayZ = 0;
    }
    self->mFall = 0.0f;
    self->mLeft = self->mLife = kind->mFrames;
    self->mFadeIn = kind->mFadeIn;
    self->mFadeOut = kind->mFadeOut;
    if (self->mFadeIn <= 0.0f) {
        self->mFadeIn = 0.00001f;
    }
    if (self->mFadeOut <= self->mFadeIn) {
        self->mFadeOut = self->mFadeIn;
    }
    self->x5c_ = kind->x40_;
    if (self->x5c_ <= 0.0f) {
        self->x5c_ = 0.00001f;
    }
    self->mGrowIn = kind->mGrowIn;
    self->mGrowOut = kind->mGrowOut;
    if (self->mGrowIn <= 0.0f) {
        self->mGrowIn = 0.00001f;
    }
    if (self->mGrowOut <= self->mGrowIn) {
        self->mGrowOut = self->mGrowIn;
    }
    self->mColor = kind->mColor;
    self->mColor2 = kind->mColor2;
    self->mAlpha = (s32)(kind->mColor >> 24);
    self->mDrag = kind->mDrag;
    self->mPush.x = 0.0f;
    self->mPush.y = 0.0f;
    self->mPush.z = 0.0f;
    self->mPushOn = 0.0f;
    self->mWind = kind->mWind;
    return 1;
}

static s32 PuffCloudMakeSprites(Prim* prim, Texture* texture, PuffCloud* self, u32 color, u64 blend, f32 size) {
    f32 u, v, alpha, blue, green, red, width, height, part;
    Vec4* point;
    PrimSprite* sprite;
    s32 i;

    prim->mPriority = 0;
    PrimSetTexture(prim, texture);
    prim->mAlpha = blend;
    if (blend != 0x42) {
        red = (s32)(color & 0xFF);
        green = (s32)(color >> 8 & 0xFF);
        blue = (s32)(color >> 16 & 0xFF);
    } else {                        /* that much is taken away: what the color lacks */
        f32 r = (s32)(color & 0xFF);
        f32 g = (s32)(color >> 8 & 0xFF);
        f32 b, most;

        most = r;
        if (most <= g) {
            most = g;
        }
        b = (s32)(color >> 16 & 0xFF);
        if (most <= b) {
            most = b;
        }
        red = 0.1f * most + (most - r);
        green = 0.1f * most + (most - g);
        blue = 0.1f * most + (most - b);
        if (red > 255.0f) {
            red = 255.0f;
        }
        if (green > 255.0f) {
            green = 255.0f;
        }
        if (blue > 255.0f) {
            blue = 255.0f;
        }
    }
    point = prim->mPoints[0];
    sprite = prim->mVertices[0];
    part = self->mLeft / self->mLife;
    part = 1.0f - part;
    alpha = self->mAlpha * PartInOut(part, self->mFadeIn, self->mFadeOut);
    size *= 0.1f;
    for (i = 0; i < self->mCount; i++) {
        point->x = size * RandomBothWays() + self->mPlace->mRow[3].x;
        point->y = size * RandomBothWays() + self->mPlace->mRow[3].y;
        point->z = size * RandomBothWays() + self->mPlace->mRow[3].z;
        sprite->mWidth = self->mPuffs->mWidth;      /* the first one's for all, until the first update */
        sprite->mHeight = self->mPuffs->mHeight;
        if (self->mIsFilm == 0) {
            sprite->u0 = 0;
            sprite->v0 = 0x1000;
            sprite->u1 = 0x1000;
            sprite->v1 = 0;
        } else if (self->mIsFilm == 1) {
            f32 now = RandomBelow(kPictures);

            u = texture->mU;
            v = texture->mV;
            u += (s32)now % kPicturesInRow * (32.0f * (texture->mScaleU / 255.0f));
            v += (s32)now / kPicturesInRow * (64.0f * (texture->mScaleV / 255.0f));
            width = 31.0f * (texture->mScaleU / 255.0f);
            height = 63.0f * (texture->mScaleV / 255.0f);
            sprite->u0 = ToTexCoord(u);
            sprite->v0 = ToTexCoord(v);
            sprite->u1 = ToTexCoord(width + u);
            sprite->v1 = ToTexCoord(height + v);
        }
        sprite->r = red;
        sprite->g = green;
        sprite->b = blue;
        sprite->a = alpha;
        point++;
        sprite++;
    }
    memcpy(prim->mPoints[1], prim->mPoints[0], self->mCount * sizeof(Vec4));
    memcpy(prim->mVertices[1], prim->mVertices[0], self->mCount * sizeof(PrimSprite));
    return 1;
}

static s32 PuffCloudMakePrim(PuffCloud* self, PuffCloudKind* kind) {
    Prim* prim;
    Texture* texture;

    prim = self->mPrim = PrimNew(0xA0005, self->mCount, 1, 0);
    if (prim == NULL) {
        return -1;
    }
    self->mIsFilm = 0;
    if (kind->mTexture == 0xF7C767 || kind->mTexture == 0xB0D778) {
        self->mIsFilm = 1;
    }
    texture = TextureFind(kind->mTexture);
    self->mTexture = texture;
    if (texture == NULL) {
        return -1;
    }
    PuffCloudMakeSprites(prim, texture, self, kind->mColor, kind->mBlend, kind->mSizeFirst);
    prim->mFlags |= 0xE000;
    return 0;
}

static s32 PuffCloudMessage(PuffCloud* self, s32 message, s32* words) {
    Vec4 from, at, way;
    f32 near;

    switch (message) {
    case 0:
        from.x = words[1];
        from.y = words[2];
        from.z = words[3];
        from.w = 0.0f;
        at.x = self->mPlace->mRow[3].x;
        at.y = self->mPlace->mRow[3].y;
        at.z = self->mPlace->mRow[3].z;
        at.w = 0.0f;
        VectorSubtract(&way, &at, &from);
        way.y *= 0.25f;
        near = VectorLength(&way);
        near = 1.0f - near / 50000.0f;
        if (near < 0.0f) {
            near = 0.0f;
        }
        near *= words[4];
        VectorNormalize(&way, &way);
        VectorScale(&self->mPush, &way, near);
        break;
    case 1:
        self->mPushOn = 1.0f;
        break;
    case 2:
        self->mPushOn = 0.0f;
        break;
    case 3:
        ActorEnd(self);
        break;
    default:
        return ActorDefaultMessage(self, message, (s32)words);
    }
    return 0;
}

void* NewPuffCloud(Matrix* at, PuffCloudKind* kind) {
    PuffCloud* self = ActorNew(6, kActorNoLowMemory, sizeof(PuffCloud), 0);

    if (self == NULL) {
        return NULL;
    }
    if (!PuffCloudInit(self, at, kind)) {
        ActorEnd(self);
        return NULL;
    }
    ActorSetFuncs(self, (ActorFunc)PuffCloudUpdate, (ActorFunc)PuffCloudEnd);
    self->mActor.mFlags |= 0x80;
    self->mActor.mSibling = NULL;
    self->mActor.mOwner = NULL;
    self->mActor.mChild = NULL;
    self->mActor.mMessage = ActorDefaultMessage;
    if (PuffCloudMakePrim(self, kind) < 0) {
        ActorEnd(self);
        return NULL;
    }
    ActorSetMessage(self, (ActorMessageFunc)PuffCloudMessage);
    return self;
}
