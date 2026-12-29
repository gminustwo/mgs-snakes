#include "Engine/Actor.h"
#include "Engine/Channel.h"
#include "Engine/GameState.h"
#include "Engine/Matrix.h"
#include "Engine/Prim.h"
#include "Engine/Texture.h"
#include "Engine/Transform.h"
#include "Engine/Vector.h"
#include "Game/Control.h"
#include "Game/LampFlare.h"
#include "Game/SightWatch.h"
#include "Game/SoundPlace.h"
#include "Game/Status.h"

/* The spots that a lamp makes in the camera's lens: 16 pictures on a line from the lamp through the middle of the picture. */

enum { kSpotCount = 16, kCorners = 4, kSoundFrames = 6, kSoundHum = 0x538, kItem13 = 13 };

typedef struct LampFlare {
    Actor mActor;                   /* 0x000 */
    Vec4 mOffset;                   /* 0x030  the lamp's place on mLamp */
    Vec4 mCorners[kCorners];        /* 0x040  a square around it that faces the camera, */
    Vec4 mPlaces[kCorners];         /* 0x080  and where that is */
    Matrix* mLamp;                  /* 0x0C0 */
    Vec4* mFrom;                    /* 0x0C4  or NULL */
    Prim* mPrims[kSpotCount];       /* 0x0C8 */
    s32 mZone;                      /* 0x108  a name */
    s32 mClear[kCorners];           /* 0x10C  1: the corner is seen, -1: it is covered, 0: neither (NewSightWatch) */
    s32 mAlpha;                     /* 0x11C */
    s32 mSoundTime;                 /* 0x120 */
    f32 mSize;                      /* 0x124 */
    s32 mHasZone;                   /* 0x128 */
    s32 mHidesAll;                  /* 0x12C */
    s32* mIsOff;                    /* 0x130  or NULL */
} LampFlare;
CHECK_SIZEOF(LampFlare, 0x134);

typedef struct FlareSpot {
    f32 mWidth, mHeight;            /* 0x0  half of it */
    f32 mAlpha;                     /* 0x8  added to the flare's */
    f32 mPart;                      /* 0xC  of the way from the lamp to the middle of the picture; more than 1: beyond it */
} FlareSpot;

static s32 kTextures[kSpotCount] = {
    0xD6B80E, 0xD6B82E, 0xD6B818, 0xE6B80E, 0xD6B818, 0xD6B80E, 0xD6B818, 0xE6B818,
    0xD6B80E, 0xE6B818, 0xE6B818, 0xE6B80E, 0xE6B80E, 0xE6B818, 0xD6B818, 0xD6B82E
};

#define TALL 512.0f / 448.0f                /* unlike the picture's, a pixel's sides are not equal */

static FlareSpot kSpots[kSpotCount] = {
    {1.6f, 1.6f * TALL, 0.0f, -2.5f},
    {1.3f, 1.3f * TALL, 0.0f, -1.6f},
    {0.4f, 0.4f * TALL, 0.0f, -0.7f},
    {0.3f, 0.3f * TALL, 0.0f, -0.3f},
    {0.8f, 0.8f * TALL, 4.0f, -0.0001f},
    {0.4f, 0.4f * TALL, 0.0f, 0.0f},
    {0.8f, 3.2f, 8.0f, 0.0001f},
    {0.2f, 0.2f * TALL, 0.0f, 1.2f},
    {0.3f, 0.3f * TALL, 0.0f, 1.4f},
    {0.3f, 0.3f * TALL, 0.0f, 1.8f},
    {0.8f, 0.8f * TALL, 0.0f, 1.99999f},
    {0.4f, 0.4f * TALL, 0.0f, 2.0f},
    {0.4f, 0.4f * TALL, 0.0f, 2.0f},
    {0.8f, 0.8f * TALL, 0.0f, 2.00001f},
    {0.7f, 0.7f * TALL, 0.0f, 3.0f},
    {1.7f, 1.7f * TALL, 0.0f, 10.0f}
};

static void LampFlareHide(LampFlare* self, s32 all) {
    s32 i;

    for (i = 0; i < kSpotCount; i++) {
        if (all || kSpots[i].mPart >= 1.0f) {
            if (self->mPrims[i] != NULL) {
                self->mPrims[i]->mHidden |= 0x3000;
            }
        }
    }
}

static void LampFlareShow(LampFlare* self) {
    s32 i;

    for (i = 0; i < kSpotCount; i++) {
        if (self->mPrims[i] != NULL) {
            self->mPrims[i]->mHidden &= ~0x3000;
        }
    }
}

/* 0: all of it is covered, 1: none. A corner that is covered counts -1 with the first one's number, which the game takes instead of its
   own. */
static f32 LampFlareSeen(LampFlare* self) {
    s32 seen = kCorners;
    s32 i;

    for (i = 0; i < kCorners; i++) {
        seen += self->mClear[i] >= 0 ? self->mClear[i] : self->mClear[0];
    }
    if (seen != 0) {
        LampFlareShow(self);
    } else {
        LampFlareHide(self, 1);
    }
    return seen / 8.0f;
}

/* at: where the lamp is; it is used for the spots' places afterwards */
static void LampFlareDraw(LampFlare* self, Vec4* at) {
    Vec4 screen;
    f32 height;
    Vec4 way, place;
    f32 down, width, across, x, y, alpha, beyond, seen;
    s32 i;

    alpha = self->mAlpha;
    if (self->mFrom != NULL) {
        PSVEC4Subtract(self->mFrom, at, &way);
        if (VecLength(&way) < 1500.0f) {
            LampFlareHide(self, 1);
            return;
        }
    }
    if (gState->mItem == kItem13) {
        LampFlareHide(self, 1);
        return;
    }
    if (self->mHasZone && fn_7F03C214(gSnakeControl, self->mZone) == 0) {
        LampFlareHide(self, 1);
        return;
    }
    if (self->mIsOff != NULL && *self->mIsOff != 0) {
        LampFlareHide(self, 1);
        return;
    }
    seen = LampFlareSeen(self);
    if (seen <= 0.0f) {
        LampFlareHide(self, 1);
        return;
    }
    TransformSet(&gChannels[0].mWorldToScreen);
    TransformPoints(at, &screen, 1);
    x = screen.x / screen.w;
    y = screen.y / screen.w;
    across = AbsF(x);
    down = AbsF(y);
    if (screen.z < screen.w || across > 1.4f || down > 1.4f) {
        LampFlareHide(self, 1);
        return;
    }
    width = PSVECDotProduct(&gChannels[0].mCamera.mRow[2], &self->mLamp->mRow[2]);
    width *= -1.0f;
    if (SnakeStatus(1, 0) == 0) {
        LampFlareHide(self, self->mHidesAll);
    }
    seen *= width * width;
    if (width > 0.0f) {
        LampFlareHide(self, 1);
        return;
    }
    width = 51.0f / gChannels[0].mZoom;
    height = 51.0f / ((f32)gChannels[0].mWidth / (f32)gChannels[0].mHeight) / gChannels[0].mZoom;
    beyond = across - 1.1f;
    if (beyond > 0.0f) {
        alpha = self->mAlpha * (1.0f - beyond / 0.3f);
    }
    beyond = down - 1.1f;
    if (beyond > 0.0f) {
        alpha = self->mAlpha * (1.0f - beyond / 0.3f);
    }
    if (self->mSoundTime++ >= kSoundFrames) {
        MatrixApply(self->mLamp, &self->mOffset, &place);
        self->mSoundTime = 0;
        SoundPlayAt(kSoundHum, &place, 1);
    }
    for (i = 0; i < kSpotCount; i++) {
        Prim* prim;
        Vec4* points;
        PrimVertex* vertices;

        self->mPrims[i]->mBuffer ^= 1;
        prim = self->mPrims[i];
        points = prim->mPoints[prim->mBuffer];
        vertices = prim->mVertices[prim->mBuffer];
        at->x = -x * kSpots[i].mPart + x;
        at->y = -y * kSpots[i].mPart + y;
        points[0].x = width * (at->x - kSpots[i].mWidth);
        points[0].y = height * (at->y - kSpots[i].mHeight);
        points[0].z = -51.0f;
        points[1].x = width * (at->x + kSpots[i].mWidth);
        points[1].y = height * (at->y - kSpots[i].mHeight);
        points[1].z = -51.0f;
        points[2].x = width * (at->x - kSpots[i].mWidth);
        points[2].y = height * (at->y + kSpots[i].mHeight);
        points[2].z = -51.0f;
        points[3].x = width * (at->x + kSpots[i].mWidth);
        points[3].y = height * (at->y + kSpots[i].mHeight);
        points[3].z = -51.0f;
        vertices[0].a = (s32)(alpha * seen + kSpots[i].mAlpha);
        vertices[1].a = (s32)(alpha * seen + kSpots[i].mAlpha);
        vertices[2].a = (s32)(alpha * seen + kSpots[i].mAlpha);
        vertices[3].a = (s32)(alpha * seen + kSpots[i].mAlpha);
    }
}

static void LampFlareUpdate(LampFlare* self) {
    Matrix facing;
    Vec4 at;

    MatrixApply(self->mLamp, &self->mOffset, &at);
    fn_7F22F07C(&facing, &gChannels[0].mCamera.mRow[2], &at);
    TransformSet(&facing);
    TransformPoints(self->mCorners, self->mPlaces, kCorners);
    LampFlareDraw(self, &at);
}

static void LampFlareEnd(LampFlare* self) {
    s32 i;

    for (i = 0; i < kSpotCount; i++) {
        if (self->mPrims[i] != NULL) {
            PrimDelete(self->mPrims[i]);
        }
    }
}

static s32 LampFlareInitPrims(LampFlare* self) {
    s32 us[2];
    s32 vs[2];
    Prim* prim;
    s32 i;
    Texture* texture;
    PrimVertex* vertices0;
    PrimVertex* vertices1;
    Vec4* points0;
    Vec4* points1;
    s32 k;

    for (i = 0; i < kSpotCount; i++) {
        texture = TextureFind(kTextures[i]);
        if (texture == NULL) {
            return -1;
        }
        prim = self->mPrims[i] = PrimNew(kPrimBlended | kPrimTextured | 0x10000 | kPrimInView | kPrimStrip, 1, 4, 0);
        if (prim == NULL) {
            return -1;
        }
        prim->mHidden |= 0x3000;
        PrimSetTexture(prim, texture);
        prim->mAlpha = 0x48;
        points0 = prim->mPoints[0];
        points1 = prim->mPoints[1];
        vertices0 = prim->mVertices[0];
        vertices1 = prim->mVertices[1];
        vs[0] = us[0] = 0;
        vs[1] = us[1] = 0x1000;
        for (k = 0; k < 4; k++) {
            *points0 = lbl_7F493220;
            *points1 = lbl_7F493220;
            vertices0->u = vertices1->u = us[k & 1];
            vertices0->v = vertices1->v = vs[k >> 1];
            vertices0->mFlags = vertices1->mFlags = k < 2 ? 0x8FFF : 0xFFF;
            vertices0->q = vertices1->q = 0x1000;
            vertices0->r = vertices1->r = 0x80;
            vertices0->g = vertices1->g = 0x80;
            vertices0->b = vertices1->b = 0x80;
            vertices0->a = vertices1->a = 0;
            points0++;
            points1++;
            vertices0++;
            vertices1++;
        }
    }
    LampFlareHide(self, 1);
    return 0;
}

#define WATCH(n) \
    ActorLink(self, NewSightWatch(gCurrentMap, &self->mPlaces[n], &gChannels[0].mCamera.mRow[3], 4, 0x44, 0x44, \
                                  &self->mClear[n], 100.0f, 4, 4))

static s32 LampFlareInit(LampFlare* self) {
    if (LampFlareInitPrims(self) != 0) {
        return -1;
    }
    WATCH(0);
    self->mCorners[0].x = -self->mSize;
    self->mCorners[0].y = self->mSize;
    self->mCorners[0].z = 0.0f;
    self->mCorners[0].w = 1.0f;
    if (self->mSize == 0.0f) {
        self->mClear[1] = self->mClear[2] = self->mClear[3] = -1;
        return 0;
    }
    WATCH(1);
    self->mCorners[1].x = self->mSize;
    self->mCorners[1].y = self->mSize;
    self->mCorners[1].z = 0.0f;
    self->mCorners[1].w = 1.0f;
    WATCH(2);
    self->mCorners[2].x = -self->mSize;
    self->mCorners[2].y = -self->mSize;
    self->mCorners[2].z = 0.0f;
    self->mCorners[2].w = 1.0f;
    WATCH(3);
    self->mCorners[3].x = self->mSize;
    self->mCorners[3].y = -self->mSize;
    self->mCorners[3].z = 0.0f;
    self->mCorners[3].w = 1.0f;
    return 0;
}

void* fn_7F341278(Matrix* lamp, Vec4* from, Vec4* offset, s32 alpha, f32 size, s32 zone, s32 hasZone, s32 hidesAll, s32* isOff) {
    LampFlare* self = ActorNew(9, kActorNoLowMemory, sizeof(LampFlare), 0);

    if (self != NULL) {
        ActorSetFuncs(self, (ActorFunc)LampFlareUpdate, (ActorFunc)LampFlareEnd);
        self->mActor.mFlags |= 0x80;
        self->mActor.mSibling = NULL;
        self->mActor.mOwner = NULL;
        self->mActor.mChild = NULL;
        self->mActor.mMessage = ActorDefaultMessage;
        self->mLamp = lamp;
        self->mOffset = *offset;
        self->mAlpha = alpha;
        self->mSize = size;
        self->mZone = zone;
        self->mHasZone = hasZone;
        self->mHidesAll = hidesAll;
        self->mFrom = from;
        self->mIsOff = isOff;
        if (LampFlareInit(self) < 0) {
            ActorEnd(self);
            return NULL;
        }
    }
    return self;
}
