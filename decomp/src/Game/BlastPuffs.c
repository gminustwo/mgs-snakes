#include "Game/BlastPuffs.h"
#include "Engine/Actor.h"
#include "Engine/Matrix.h"
#include "Engine/Memory.h"
#include "Engine/Prim.h"
#include "Engine/Texture.h"
#include "Engine/Transform.h"
#include "Game/Ground.h"
#include "Game/Map.h"
#include "Game/SmokePlume.h"
#include "Game/Walls.h"
#include "Runtime/String.h"
#include "Sdk/MTX.h"

/* Puffs of dust, smoke or fire that fly out of a blast, slow down, drift with the wind and fade. Their picture is a film of 30, 8 to a row. When
 * the first puff begins, the wall in its way is looked for: all of them bounce off that one. */

#define PI 3.1415937f                       /* the game's */

enum { kStripPuffs = 16, kPictures = 30, kCopyAtOnce = 256 };

enum { kPuffsNormal = 0, kPuffsGray = 1, kPuffsFire = 2, kPuffsFire2 = 3, kPuffsDark = 4 };

typedef struct BlastPuff {
    u8 x00_[4];
    Vec4 mVelocity;                 /* 0x04 */
    f32 mAngle;                     /* 0x14  its width and height are the cosine and the sine */
    f32 mSize;                      /* 0x18 */
    f32 mAlpha;                     /* 0x1C  0: a new one may begin */
    f32 x20_;                       /* 0x20  from 2 down to 0.4, not used */
    f32 mSpin;                      /* 0x24 */
    Vec4 x28_;                      /* 0x28 */
    u8 mHasHit;                     /* 0x38  the wall */
    s16 mPictures[2];               /* 0x3A  for each buffer */
} BlastPuff;
CHECK_SIZEOF(BlastPuff, 0x40);

typedef struct BlastPuffs {
    Actor mActor;                   /* 0x000 */
    Matrix mMatrix;                 /* 0x030 */
    Vec4 mFrom;                     /* 0x070 */
    Vec4 mSpeed;                    /* 0x080 */
    Vec4 mBefore;                   /* 0x090  where they began in the last frame */
    Vec4 mStart;                    /* 0x0A0 */
    u8 xb0_[0x10];
    Prim* mPrim;                    /* 0x0C0 */
    Texture* mTexture;              /* 0x0C4 */
    s32 mTime;                      /* 0x0C8  frames until no more puffs begin */
    s32 mCount;                     /* 0x0CC  strips of 16 */
    s32 mKind;                      /* 0x0D0 */
    s32 mFade;                      /* 0x0D4  a puff loses 1 / mFade of its alpha */
    f32 mSize;                      /* 0x0D8 */
    f32 mAlpha;                     /* 0x0DC */
    f32 mPictureStep;               /* 0x0E0  pictures a frame, slows down */
    Vec4 mSpread;                   /* 0x0E4 */
    BlastPuff* mPuffs;              /* 0x0F4 */
    s32 mNoWall;                    /* 0x0F8  2: there is none */
    s32 mHasHit;                    /* 0x0FC */
    Vec4 mWallPlace;                /* 0x100 */
    Vec4 mWallNormal;               /* 0x110 */
    s32 mWallSide;                  /* 0x120  1, -1 */
    f32 mWidth, mHeight;            /* 0x124  of a picture, 32 x 64 without the last pixel */
    f32 mPixelU, mPixelV;           /* 0x12C */
    ActorFunc mMove;                /* 0x134 */
} BlastPuffs;
CHECK_SIZEOF(BlastPuffs, 0x138);

static Vec4 sBounce = {2.0f, 2.0f, 2.0f, 0.0f};

static void BlastPuffsMove(BlastPuffs* self) {
    Vec4* point;
    Vec4* before;
    PrimSprite* sprite;
    s32 i;
    s32 buffer;
    s32 count;
    s32 ended;
    Vec4 now;
    BlastPuff* puff;
    s32 last;
    f32 turnBy, slow;
    f32 u;
    f32 v;
    Angles turn;
    Matrix matrix;
    Vec4 way, wind, toWall, ahead, away;
    ControlWall walls[2];
    s32 kinds[2];

    self->mPrim->mHidden &= ~0x3000;
    PrimUseTexture(self->mPrim, gTextureSet);
    self->mPrim->mBuffer ^= 1;
    buffer = self->mPrim->mBuffer;
    TransformSet(&self->mMatrix);
    TransformMove(&self->mFrom);
    TransformGet2(&matrix);
    now = matrix.mRow[3];
    PSVEC4Subtract(&now, &self->mBefore, &way);
    puff = self->mPuffs;
    last = 1 - buffer;
    point = self->mPrim->mPoints[buffer];
    before = self->mPrim->mPoints[last];
    sprite = self->mPrim->mVertices[buffer];
    count = self->mCount * kStripPuffs;
    ended = 0;
    for (i = 0; i < count; i++) {
        if (puff->mAlpha > 0.0f) {
            if ((s32)puff->mHasHit != 1) {
                PSVEC4Add(before, &puff->mVelocity, point);
                VecNormalize(&lbl_7F47ED28, &wind);
                PSVEC4Scale(&wind, &wind, 5.0f);
                PSVEC4Add(point, &wind, point);
            } else {
                PSVEC4Add(before, &puff->mVelocity, point);
            }
            if ((s32)puff->mHasHit != 1 && !(self->mNoWall & 2)) {
                f32 side;

                PSVEC4Subtract(&self->mWallPlace, point, &toWall);
                side = toWall.x + toWall.y + toWall.z;
                if (self->mWallSide < 0) {
                    if (side <= 0.0f) {
                        *point = self->mWallPlace;
                        MirrorDirection(&self->mWallNormal, &puff->mVelocity, &puff->mVelocity);
                        fn_7F115684(&puff->mVelocity, &puff->mVelocity, &sBounce);
                        puff->mHasHit = 1;
                        self->mHasHit = 1;
                    }
                } else {
                    if (side >= 0.0f) {
                        *point = self->mWallPlace;
                        MirrorDirection(&self->mWallNormal, &puff->mVelocity, &puff->mVelocity);
                        fn_7F115684(&puff->mVelocity, &puff->mVelocity, &sBounce);
                        puff->mHasHit = 1;
                        self->mHasHit = 1;
                    }
                }
            }
            puff->mAlpha += -puff->mAlpha / self->mFade;
            if (puff->mAlpha < 1.0f) {
                sprite->a = 0;
                sprite->mWidth = 0;
                sprite->mHeight = 0;
                ended++;
                puff++;
                point++;
                before++;
                sprite++;
                continue;
            }
            puff->mPictures[buffer] = puff->mPictures[last] + (s32)self->mPictureStep;
            if (puff->mPictures[buffer] >= kPictures) {
                puff->mPictures[buffer] = 0;
            }
            puff->x20_ -= 0.2f;
            if (puff->x20_ < 0.4f) {
                puff->x20_ = 0.4f;
            }
            puff->mSize += 4.0f;
            turnBy = 4.0f * Random01();
            turnBy *= PI / 360.0f;
            puff->mAngle += turnBy * puff->mSpin;
            if (puff->mAngle > PI / 2.0f) {
                puff->mAngle = -PI / 2.0f;
            }
            if (puff->mAngle < -PI / 2.0f) {
                puff->mAngle = PI / 2.0f;
            }
            sprite->mWidth = puff->mSize * cosf(puff->mAngle);
            sprite->mHeight = puff->mSize * sinf(puff->mAngle);
            u = puff->mPictures[buffer] % 8 * (32.0f * self->mPixelU) + self->mTexture->mU;
            v = puff->mPictures[buffer] / 8 * (64.0f * self->mPixelV) + self->mTexture->mV;
            sprite->u0 = (s32)(4096.0f * u);
            sprite->v0 = (s32)(4096.0f * v);
            sprite->u1 = (s32)(4096.0f * (self->mWidth + u));
            sprite->v1 = (s32)(4096.0f * (self->mHeight + v));
            sprite->a = puff->mAlpha;
            slow = Random01();
            slow += 1.2f;
            PSVEC4Scale(&puff->mVelocity, &puff->mVelocity, 1.0f / slow);
        } else if (self->mTime > 0) {
            f32 fast = RandomBothWays();
            f64 speed = fast < 0.0f ? 0.5 + -fast : fast;

            turn.z = 256.0f * RandomBothWays(); turn.y = 256.0f * Random01(); turn.x = 0;
            TransformMake(&lbl_7F493220, &turn);
            TransformDirections(&self->mSpeed, &puff->mVelocity, 1);
            TransformSet(&self->mMatrix);
            TransformDirections(&puff->mVelocity, &puff->mVelocity, 1);
            PSVEC4Scale(&puff->mVelocity, &puff->mVelocity, speed);
            *point = now;
            puff->mAngle = PI * (60.0f * Random01()) / 360.0f;
            puff->mSpin = 1.5f * RandomBothWays();
            puff->mSize = self->mSize * Random01() + 32.0f;
            puff->mAlpha = self->mAlpha * Random01();
            puff->x20_ = 2.0f;
            sprite->mWidth = puff->mSize * cosf(puff->mAngle);
            sprite->mHeight = puff->mSize * sinf(puff->mAngle);
            sprite->a = puff->mAlpha;
            puff->mPictures[buffer] = (u32)Random() % kPictures;
            u = puff->mPictures[buffer] % 8 * (32.0f * self->mPixelU) + self->mTexture->mU;
            v = puff->mPictures[buffer] / 8 * (64.0f * self->mPixelV) + self->mTexture->mV;
            sprite->u0 = (s32)(4096.0f * u);
            sprite->v0 = (s32)(4096.0f * v);
            sprite->u1 = (s32)(4096.0f * (self->mWidth + u));
            sprite->v1 = (s32)(4096.0f * (self->mHeight + v));
            if (i != 0) {
                puff->x28_ = lbl_7F493220;
                puff->mHasHit = 0;
                puff++;
                point++;
                before++;
                sprite++;
                continue;
            }
            PSVEC4Scale(&puff->mVelocity, &ahead, 2.0f);
            PSVEC4Add(point, &ahead, &ahead);
            switch (fn_7F10B744(MapsGrounds(gCurrentMap), point, &ahead, 0xF, 0x2004, 0)) {
            case 1:
                fn_7F10B7C4(&self->mWallPlace);
                PSVEC4Subtract(&self->mWallPlace, point, &away);
                if (away.x + away.y + away.z < 0.0f) {
                    self->mWallSide = 1;
                } else {
                    self->mWallSide = -1;
                }
                fn_7F10B784(walls, kinds);
                self->mWallNormal.x = walls[0].z1 - walls[0].z0;
                self->mWallNormal.y = 0.0f;
                self->mWallNormal.z = walls[0].x0 - walls[0].x1;
                puff->mHasHit = 0;
                break;
            default:
                self->mWallPlace = lbl_7F493220;
                self->mNoWall = 2;
                break;
            }
        } else {
            ended++;
        }
        puff++;
        point++;
        before++;
        sprite++;
    }
    self->mTime--;
    if (ended >= count && self->mTime <= 0) {
        ActorEnd(self);
    }
    self->mPictureStep += -self->mPictureStep / 20.0f;
    if (self->mPictureStep < 0.0f) {
        self->mPictureStep = 0.0f;
    }
    self->mBefore = now;
}

static void BlastPuffsUpdate(BlastPuffs* self) {
    self->mMove(self);
}

static void BlastPuffsEnd(BlastPuffs* self) {
    if (self->mPuffs != NULL) {
        MemoryFreeLater(self->mPuffs);
    }
    if (self->mPrim != NULL) {
        self->mPrim = fn_7F1C6BB4(self->mPrim);
    }
}

/* The points and sprites are set in the first buffer and copied, 256 at a time. After 256 the game steps the pointers it writes with twice as
 * far as it should: that is its mistake, and with up to 6 strips nobody sees it. */
static s32 BlastPuffsMakePrim(BlastPuffs* self, Prim* prim, Texture* texture) {
    s32 groups, made;
    Vec4* points1;
    Vec4* point;
    s32 n;
    Vec4* points0;
    s32 count = self->mCount * kStripPuffs;
    s32 loops, g;
    u32 k;
    Matrix matrix;

    TransformSet(&self->mMatrix);
    TransformMove(&self->mFrom);
    TransformGet2(&matrix);
    self->mBefore = matrix.mRow[3];
    self->mPuffs = GV_AllocMemory(count * sizeof(BlastPuff));
    if (self->mPuffs == NULL) {
        return -1;
    }
    MemClear(self->mPuffs, count * sizeof(BlastPuff));
    PrimSetTexture(prim, texture);
    switch (self->mKind) {
    case kPuffsNormal:
        prim->mAlpha = 0x42;
        prim->mPriority = 500;
        break;
    case kPuffsGray:
    case kPuffsFire:
    case kPuffsFire2:
    case kPuffsDark:
        prim->mAlpha = 0x48;
        prim->mPriority = 1000;
        break;
    }
    self->mPixelU = texture->mScaleU / 255.0f;
    self->mPixelV = texture->mScaleV / 255.0f;
    self->mWidth = 31.0f * self->mPixelU;
    self->mHeight = 63.0f * self->mPixelV;
    self->mPictureStep = 3.0f;
    self->mNoWall = 0;
    self->mHasHit = 0;
    point = prim->mPoints[0];
    self->mStart = matrix.mRow[3];
    groups = (u32)count / kCopyAtOnce;
    loops = groups != 0 ? groups : 1;
    points0 = prim->mPoints[0];
    points1 = prim->mPoints[1];
    n = 0;
    for (g = 0; g < loops; g++) {
        for (k = 0; k < kCopyAtOnce; k++) {
            *point = self->mBefore;
            if (n < count - 1) {
                n++;
            } else {
                n++;
                break;
            }
            point++;
        }
        made = (u8)(n - 1) + 1;
        memcpy(points1, points0, made * sizeof(Vec4));
        points0 += made;
        n = 0;
        points1 += made;
        point = prim->mPoints[0] + made;
    }
    {
        f32 v;
        PrimSprite* sprite;
        PrimSprite* sprites1;
        BlastPuff* puff;
        u32 k;
        PrimSprite* sprites0;
        s32 g;
        f32 u;
        s32 loops;
        s32 made;
        s32 n;

        sprite = prim->mVertices[0];
        loops = groups != 0 ? groups : 1;
        sprites0 = prim->mVertices[0];
        sprites1 = prim->mVertices[1];
        puff = self->mPuffs;
        n = 0;
        for (g = 0; g < loops; g++) {
            for (k = 0; k < kCopyAtOnce; k++) {
                puff->mPictures[0] = (u32)Random() % kPictures;
                u = puff->mPictures[0] % 8 * (32.0f * self->mPixelU) + self->mTexture->mU;
                v = puff->mPictures[0] / 8 * (64.0f * self->mPixelV) + self->mTexture->mV;
                sprite->u0 = u;                 /* the game's mistake: without the 4096. It is set again before it is seen */
                sprite->v0 = v;
                sprite->u1 = self->mWidth + u;
                sprite->v1 = self->mHeight + v;
                sprite->mWidth = 0;
                sprite->mHeight = 0;
                sprite->a = 0;
                switch (self->mKind) {
                case kPuffsNormal:
                case kPuffsFire:
                case kPuffsFire2:
                    sprite->r = 118;
                    sprite->g = 75;
                    sprite->b = 45;
                    break;
                case kPuffsGray:
                    sprite->r = 100;
                    sprite->g = 100;
                    sprite->b = 97;
                    break;
                case kPuffsDark:
                    sprite->r = sprite->g = sprite->b = 84;
                    break;
                }
                if (n < count - 1) {
                    n++;
                } else {
                    sprite++;
                    n++;
                    break;
                }
                sprite++;
                puff++;
            }
            made = (u8)(n - 1) + 1;
            memcpy(sprites1, sprites0, made * sizeof(PrimSprite));
            n = 0;
            sprites0 += made;
            sprites1 += made;
            sprite += made;
        }
    }
    return 0;
}

static s32 BlastPuffsInit(BlastPuffs* self) {
    Prim* prim;
    Texture* texture;

    switch (self->mKind) {
    case kPuffsNormal:
        texture = self->mTexture = TextureFind(0xB0D778);
        break;
    case kPuffsGray:
    case kPuffsDark:
        texture = self->mTexture = TextureFind(0xF7C767);
        break;
    case kPuffsFire:
        texture = self->mTexture = TextureFind(0x507FDA);
        break;
    case kPuffsFire2:
        texture = self->mTexture = TextureFind(0x607FDA);
        break;
    default:
        texture = NULL;
        break;
    }
    prim = self->mPrim = PrimNew(0xA0005, self->mCount, kStripPuffs, 0);
    if (prim == NULL) {
        self->mPuffs = NULL;
        return -1;
    }
    if (BlastPuffsMakePrim(self, prim, texture) < 0) {
        return -1;
    }
    prim->mHidden |= 0xE000;
    return 0;
}

void* fn_7F26DC24(s32 count, Matrix* at, Vec4* from, Vec4* speed, s32 frames, f32 size, Vec4* spread, f32 alpha, s32 fade, s32 kind) {
    BlastPuffs* self;

    if (count <= 0) {
        return NULL;
    }
    self = ActorNew(6, kActorNoLowMemory, sizeof(BlastPuffs), 0);
    if (self != NULL) {
        ActorSetFuncs(self, (ActorFunc)BlastPuffsUpdate, (ActorFunc)BlastPuffsEnd);
        self->mActor.mFlags |= 0x80;
        self->mActor.mSibling = NULL;
        self->mActor.mOwner = NULL;
        self->mActor.mChild = NULL;
        self->mActor.mMessage = ActorDefaultMessage;
        self->mMatrix = *at;
        self->mFrom = *from;
        self->mSpeed = *speed;
        self->mSpread = *spread;
        self->mTime = frames;
        self->mSize = size;
        self->mCount = count;
        self->mAlpha = alpha;
        self->mFade = fade;
        self->mKind = kind;
        self->mMove = (ActorFunc)BlastPuffsMove;
        if (BlastPuffsInit(self) < 0) {
            ActorEnd(self);
            return NULL;
        }
    }
    return self;
}

void* fn_7F26DDB0(s32 count, Matrix* at, Vec4* from, Vec4* speed, s32 frames, f32 size, Vec4* spread, f32 alpha, s32 fade) {
    return fn_7F26DC24(count, at, from, speed, frames, size, spread, alpha, fade, kPuffsNormal);
}

void* fn_7F26DDD4(s32 count, Matrix* at, Vec4* from, Vec4* speed, s32 frames, f32 size, Vec4* spread, f32 alpha, s32 fade) {
    return fn_7F26DC24(count, at, from, speed, frames, size, spread, alpha, fade, kPuffsGray);
}

void* fn_7F26DDF8(s32 count, Matrix* at, Vec4* from, Vec4* speed, s32 frames, f32 size, Vec4* spread, f32 alpha, s32 fade) {
    return fn_7F26DC24(count, at, from, speed, frames, size, spread, alpha, fade, kPuffsFire);
}

void* fn_7F26DE1C(s32 count, Matrix* at, Vec4* from, Vec4* speed, s32 frames, f32 size, Vec4* spread, f32 alpha, s32 fade) {
    return fn_7F26DC24(count, at, from, speed, frames, size, spread, alpha, fade, kPuffsFire2);
}

void* fn_7F26DE40(s32 count, Matrix* at, Vec4* from, Vec4* speed, s32 frames, f32 size, Vec4* spread, f32 alpha, s32 fade) {
    return fn_7F26DC24(count, at, from, speed, frames, size, spread, alpha, fade, kPuffsDark);
}
