#include "Game/TailSmoke.h"
#include "Engine/Actor.h"
#include "Engine/NameHash.h"
#include "Engine/Prim.h"
#include "Engine/Texture.h"
#include "Engine/Transform.h"
#include "Sdk/MTX.h"

/* Puffs of smoke, four a frame, that something leaves behind on its way. They turn, grow and fade. Game/PieceSmoke.c has nearly the same. */

enum { kStrips = 4, kStripPuffs = 16, kPuffs = kStrips * kStripPuffs };

#define PI 3.1415937f                       /* the game's */
#define DEGREES(x) ((x) * PI / 180.0f)

typedef struct TailPuff {
    s32 mWait;                      /* 0x00  frames until it begins */
    Vec4 mVelocity;                 /* 0x04 */
    f32 mAngle;                     /* 0x14  its width and height are the cosine and the sine */
    f32 mSize;                      /* 0x18 */
    f32 mAlpha;                     /* 0x1C */
} TailPuff;
CHECK_SIZEOF(TailPuff, 0x20);

typedef struct TailSmoke {
    Actor mActor;                   /* 0x000 */
    Matrix* mAt;                    /* 0x030 */
    Vec4 mOffset;                   /* 0x034 */
    Vec4 mBefore;                   /* 0x044  where it was in the last frame */
    Prim* mPrim;                    /* 0x054 */
    s32 mTime;                      /* 0x058  frames until no more puffs begin */
    f32 mSize;                      /* 0x05C */
    TailPuff mPuffs[kPuffs];        /* 0x060 */
} TailSmoke;
CHECK_SIZEOF(TailSmoke, 0x860);

static void TailSmokeUpdate(TailSmoke* self) {
    Vec4* point;
    Vec4* before;
    PrimSprite* sprite;
    s32 i;
    s32 ended;
    s32 buffer;
    TailPuff* puff;
    Matrix matrix;
    Vec4 now;
    Vec4 way;

    self->mPrim->mHidden &= ~0x3000;
    PrimUseTexture(self->mPrim, gTextureSet);
    self->mPrim->mBuffer ^= 1;
    buffer = self->mPrim->mBuffer;
    TransformSet(self->mAt);
    TransformMove(&self->mOffset);
    TransformGet2(&matrix);
    now = matrix.mRow[3];
    PSVEC4Subtract(&now, &self->mBefore, &way);
    puff = self->mPuffs;
    point = self->mPrim->mPoints[buffer];
    before = self->mPrim->mPoints[1 - buffer];
    sprite = self->mPrim->mVertices[buffer];
    ended = 0;
    for (i = 0; i < kPuffs; i++) {
        if (puff->mWait-- <= 0) {
            if (puff->mAlpha > 0.75f) {
                puff->mAlpha -= 0.75f;
                sprite->a = puff->mAlpha;
                PSVEC4Add(before, &puff->mVelocity, point);
                puff->mSize += 0.7f;
                puff->mAngle += DEGREES(0.72f);
                sprite->mWidth = puff->mSize * cosf(puff->mAngle);
                sprite->mHeight = puff->mSize * sinf(puff->mAngle);
            } else if (self->mTime > 0) {
                Vec4 part;

                *point = now;
                PSVEC4Scale(&way, &part, Random01());
                PSVEC4Add(&self->mBefore, &part, point);
                puff->mAngle = 2.0f * PI * Random01();
                puff->mSize = self->mSize * Random01() + 4.0f;
                puff->mAlpha = 6.0f * Random01() + 6.0f;
                puff->mVelocity.x = 0.0f;
                puff->mVelocity.y = 3.0f * Random01();
                puff->mVelocity.z = 0.0f;
            } else {
                ended++;
            }
        }
        puff++;
        point++;
        before++;
        sprite++;
    }
    if (ended >= kPuffs) {
        ActorEnd(self);
    }
    self->mTime--;
    self->mBefore = now;
}

static void TailSmokeEnd(TailSmoke* self) {
    self->mPrim = fn_7F1C6BB4(self->mPrim);
}

static s32 TailSmokeMakePrim(TailSmoke* self, Prim* prim, Texture* texture, Matrix* at) {
    Vec4* points0;
    Vec4* points1;
    PrimSprite* sprites0;
    PrimSprite* sprites1;
    TailPuff* puff;
    s32 i;
    Matrix matrix;
    Vec4 down;

    TransformSet(self->mAt);
    TransformMove(&self->mOffset);
    TransformGet2(&matrix);
    self->mBefore = matrix.mRow[3];
    down.x = 0.0f;
    down.y = -1.0f;
    down.z = 0.0f;
    down.w = 0.0f;
    TransformSet(at);
    TransformDirections(&down, &down, 1);
    points0 = prim->mPoints[0];
    points1 = prim->mPoints[1];
    sprites0 = prim->mVertices[0];
    sprites1 = prim->mVertices[1];
    puff = self->mPuffs;
    PrimSetTexture(prim, texture);
    prim->mAlpha = 0x48;
    prim->mPriority = 1000;
    for (i = 0; i < kPuffs; i++) {
        puff->mWait = i / 4;            /* four a frame */
        sprites0->u0 = sprites1->u0 = 0;
        sprites0->v0 = sprites1->v0 = 0;
        sprites0->u1 = sprites1->u1 = 0x1000;
        sprites0->v1 = sprites1->v1 = 0x1000;
        sprites0->mWidth = sprites1->mWidth = 0;
        sprites0->mHeight = sprites1->mHeight = 0;
        sprites0->a = sprites1->a = 0;
        sprites1->r = sprites1->g = sprites1->b = 0xFF;
        sprites0->r = sprites0->g = sprites0->b = 0xFF;
        sprites1++;
        sprites0++;
        *points0++ = lbl_7F493220;
        *points1++ = lbl_7F493220;
        puff++;
    }
    return 1;
}

static s32 TailSmokeInit(TailSmoke* self) {
    Prim* prim;
    Texture* texture;

    texture = TextureFind(NameHash("bombgas6_alp"));
    prim = self->mPrim = PrimNew(0xA0005, kStrips, kStripPuffs, 0);
    if (prim == NULL) {
        return -1;
    }
    TailSmokeMakePrim(self, prim, texture, self->mAt);
    prim->mHidden |= 0xE000;
    return 0;
}

void* NewTailSmoke(Matrix* at, Vec4* offset, s32 frames, f32 size) {
    TailSmoke* self = ActorNew(6, kActorNoLowMemory, sizeof(TailSmoke), 0);

    if (self != NULL) {
        ActorSetFuncs(self, (ActorFunc)TailSmokeUpdate, (ActorFunc)TailSmokeEnd);
        self->mActor.mFlags |= 0x80;
        self->mActor.mSibling = NULL;
        self->mActor.mOwner = NULL;
        self->mActor.mChild = NULL;
        self->mActor.mMessage = ActorDefaultMessage;
        self->mAt = at;
        self->mOffset = *offset;
        self->mTime = frames;
        self->mSize = size;
        if (TailSmokeInit(self) < 0) {
            ActorEnd(self);
            return NULL;
        }
    }
    return self;
}
