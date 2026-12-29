#include "Game/PieceSmoke.h"
#include "Engine/Actor.h"
#include "Engine/Channel.h"
#include "Engine/NameHash.h"
#include "Engine/Prim.h"
#include "Engine/Texture.h"
#include "Engine/Transform.h"
#include "Game/Status.h"
#include "Sdk/MTX.h"

/* Puffs of smoke as in Game/TailSmoke.c, only more of them, in the color of the caller's choice, and behind something that may come to rest:
 * then no more puffs begin. Those that are far from the camera hide the whole trail for good. */

enum { kStrips = 16, kStripPuffs = 16, kPuffs = kStrips * kStripPuffs };

#define PI 3.1415937f                       /* the game's */
#define DEGREES(x) ((x) * PI / 180.0f)

typedef struct PiecePuff {
    s32 mWait;                      /* 0x00  frames until it begins */
    Vec4 mVelocity;                 /* 0x04 */
    f32 mAngle;                     /* 0x14  its width and height are the cosine and the sine */
    f32 mSize;                      /* 0x18 */
    f32 mAlpha;                     /* 0x1C */
} PiecePuff;
CHECK_SIZEOF(PiecePuff, 0x20);

typedef struct PieceSmoke {
    Actor mActor;                   /* 0x000 */
    u8 r, g, b;                     /* 0x030 */
    Vec4* mAt;                      /* 0x034 */
    Angles* mAngles;                /* 0x038 */
    Vec4 mOffset;                   /* 0x03C */
    Vec4 mBefore;                   /* 0x04C  where it was in the last frame */
    Prim* mPrim;                    /* 0x05C */
    s32 mTime;                      /* 0x060  frames until no more puffs begin */
    f32 mSize;                      /* 0x064 */
    u8* mState;                     /* 0x068  bit 0: it still flies */
    s32 mIsOver;                    /* 0x06C  it doesn't any more */
    s32 mHidden;                    /* 0x070  0x3000: too far away to be drawn */
    PiecePuff mPuffs[kPuffs];       /* 0x074 */
} PieceSmoke;
CHECK_SIZEOF(PieceSmoke, 0x2074);

static void PieceSmokeHideFar(Vec4* at, Prim* prim, PieceSmoke* self) {
    s32 far = 5000.0f * gChannels[0].mZoom;
    Vec4 eye = gChannels[0].mCamera.mRow[3];

    if (!GameStatus(0x10000000)) {
        if (AbsF(at->x - eye.x) > far || AbsF(at->y - eye.y) > far || AbsF(at->z - eye.z) > far) {
            self->mPrim->mHidden |= 0x3000;
            self->mHidden |= 0x3000;
        }
    }
}

static void PieceSmokeUpdate(PieceSmoke* self) {
    Vec4* point;
    Vec4* before;
    PrimSprite* sprite;
    s32 i;
    s32 ended;
    s32 buffer;
    PiecePuff* puff;
    Matrix matrix;
    Vec4 now;
    Vec4 way;

    if (self->mState == NULL) {
        ActorEnd(self);
        return;
    }
    if (!(*self->mState & 1) && !self->mIsOver) {
        self->mAt = &self->mBefore;
        self->mIsOver = 1;
    }
    if (!(self->mHidden & 0x3000)) {
        self->mPrim->mHidden &= ~0x3000;
    }
    PrimUseTexture(self->mPrim, gTextureSet);
    self->mPrim->mBuffer ^= 1;
    buffer = self->mPrim->mBuffer;
    if (!self->mIsOver) {
        TransformMake(self->mAt, self->mAngles);
        TransformMove(&self->mOffset);
        TransformGet2(&matrix);
        now = matrix.mRow[3];
        PSVEC4Subtract(&now, &self->mBefore, &way);
    }
    puff = self->mPuffs;
    point = self->mPrim->mPoints[buffer];
    before = self->mPrim->mPoints[1 - buffer];
    sprite = self->mPrim->mVertices[buffer];
    ended = 0;
    for (i = 0; i < kPuffs; i++) {
        if (puff->mWait-- <= 0) {
            if (puff->mAlpha > 0.1875f) {
                puff->mAlpha -= 0.1875f;
                sprite->a = puff->mAlpha;
                PSVEC4Add(before, &puff->mVelocity, point);
                puff->mSize += 0.7f;
                puff->mAngle += DEGREES(0.72f);
                sprite->mWidth = puff->mSize * cosf(puff->mAngle);
                sprite->mHeight = puff->mSize * sinf(puff->mAngle);
            } else if (self->mTime > 0 && !self->mIsOver) {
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
                PieceSmokeHideFar(point, self->mPrim, self);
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
    if (!self->mIsOver) {
        self->mBefore = now;
    }
}

static void PieceSmokeEnd(PieceSmoke* self) {
    self->mPrim = fn_7F1C6BB4(self->mPrim);
}

static s32 PieceSmokeMakePrim(PieceSmoke* self, Prim* prim, Texture* texture) {
    Vec4* points0;
    Vec4* points1;
    PrimSprite* sprites0;
    PrimSprite* sprites1;
    PiecePuff* puff;
    s32 i;
    Matrix matrix;
    Vec4 down;

    TransformMake(self->mAt, self->mAngles);
    TransformMove(&self->mOffset);
    TransformGet2(&matrix);
    self->mBefore = matrix.mRow[3];
    down.x = 0.0f;
    down.y = -1.0f;
    down.z = 0.0f;
    down.w = 0.0f;
    self->mHidden = 0;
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
        puff++->mWait = i / 4;          /* four a frame */
        sprites0->u0 = sprites1->u0 = 0;
        sprites0->v0 = sprites1->v0 = 0;
        sprites0->u1 = sprites1->u1 = 0x1000;
        sprites0->v1 = sprites1->v1 = 0x1000;
        sprites0->mWidth = sprites1->mWidth = 0;
        sprites0->mHeight = sprites1->mHeight = 0;
        sprites0->a = sprites1->a = 0;
        sprites0->r = sprites1->r = self->r;
        sprites0->g = sprites1->g = self->g;
        sprites0->b = sprites1->b = self->b;
        sprites1++;
        sprites0++;
        *points0++ = lbl_7F493220;
        *points1++ = lbl_7F493220;
    }
    return 1;
}

static s32 PieceSmokeInit(PieceSmoke* self) {
    Prim* prim;
    Texture* texture;

    self->mIsOver = 0;
    texture = TextureFind(NameHash("bombgas6_alp"));
    prim = self->mPrim = PrimNew(0xA0005, kStrips, kStripPuffs, 0);
    if (prim == NULL) {
        return -1;
    }
    PieceSmokeMakePrim(self, prim, texture);
    prim->mHidden |= 0xE000;
    return 0;
}

void* NewPieceSmoke(Vec4* at, Angles* angles, Vec4* offset, u8* state, GXColor color, f32 size) {
    PieceSmoke* self = ActorNew(6, kActorNoLowMemory, sizeof(PieceSmoke), 0);

    if (self != NULL) {
        ActorSetFuncs(self, (ActorFunc)PieceSmokeUpdate, (ActorFunc)PieceSmokeEnd);
        self->mActor.mFlags |= 0x80;
        self->mActor.mSibling = NULL;
        self->mActor.mOwner = NULL;
        self->mActor.mChild = NULL;
        self->mActor.mMessage = ActorDefaultMessage;
        self->mAt = at;
        self->mAngles = angles;
        self->mOffset = *offset;
        self->mTime = 100;
        self->mSize = size;
        self->mState = state;
        self->r = color.r;
        self->g = color.g;
        self->b = color.b;
        if (PieceSmokeInit(self) < 0) {
            ActorEnd(self);
            return NULL;
        }
    }
    return self;
}
