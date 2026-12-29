#include "Engine/Actor.h"
#include "Engine/Channel.h"
#include "Engine/Prim.h"
#include "Engine/System.h"
#include "Engine/Texture.h"
#include "Engine/Transform.h"
#include "Game/Camera.h"
#include "Game/LensFlare.h"

/* The spots a bright light makes in a camera's lens: sixteen on the line from the light through the middle of the picture. */

enum { kSpots = 16, kHidden = kPrimHidden | kPrimHidden << 1 };

typedef struct LensFlare {
    Actor mActor;                   /* 0x00 */
    Vec4 mPlace;                    /* 0x30  the light's */
    Prim* mPrims[kSpots];           /* 0x40 */
    s32 mName;                      /* 0x80 */
    s32 mGoes;                      /* 0x84 */
    f32 mShown;                     /* 0x88  0 to 1 */
    f32 mSpeed;                     /* 0x8C  a frame */
} LensFlare;
CHECK_SIZEOF(LensFlare, 0x90);

typedef struct FlareSpot {
    f32 mWidth, mHeight;            /* 0x0  from the middle, as parts of half the picture */
    f32 x8_;                        /* 0x8  not used here */
    f32 mAt;                        /* 0xC  0: at the light, 1: in the middle of the picture, 2: opposite */
} FlareSpot;

static s32 sFlareTextures[kSpots] = {
    0xD6B80E, 0xD6B82E, 0xD6B818, 0xE6B80E, 0xD6B818, 0xD6B80E, 0xD6B818, 0xE6B818,
    0xD6B80E, 0xE6B818, 0xE6B818, 0xE6B80E, 0xE6B80E, 0xE6B818, 0xD6B818, 0xD6B82E,
};

static FlareSpot sFlareSpots[kSpots] = {
    { 1.6f, 1.8285714f, 0.0f, 2.5f },
    { 1.3f, 1.4857142f, 0.0f, 1.6f },
    { 0.4f, 0.45714286f, 0.0f, 0.7f },
    { 0.3f, 0.34285715f, 0.0f, 0.3f },
    { 0.8f, 0.9142857f, 4.0f, 0.0001f },
    { 0.4f, 0.45714286f, 0.0f, 0.0f },
    { 0.8f, 3.2f, 8.0f, -0.0001f },
    { 0.2f, 0.22857143f, 0.0f, -1.2f },
    { 0.3f, 0.34285715f, 0.0f, -1.4f },
    { 0.3f, 0.34285715f, 0.0f, -1.8f },
    { 0.8f, 0.9142857f, 0.0f, -1.99999f },
    { 0.4f, 0.45714286f, 0.0f, -2.0f },
    { 0.4f, 0.45714286f, 0.0f, -2.0f },
    { 0.8f, 0.9142857f, 0.0f, -2.00001f },
    { 0.7f, 0.8f, 0.0f, -3.0f },
    { 1.7f, 1.9428571f, 0.0f, -10.0f },
};

static s32 LensFlareMessage(LensFlare* self, s32 message, s32* value) {
    switch (message) {
    case 0:
        self->mGoes = 1;
        self->mSpeed = value[1] / 10000.0f;
        if (self->mSpeed <= 0.0f) {
            self->mSpeed = 0.0625f;
        }
        break;
    case 1:
        self->mGoes = 0;
        self->mSpeed = value[1] / 10000.0f;
        if (self->mSpeed <= 0.0f) {
            self->mSpeed = 0.0625f;
        }
        break;
    default:
        return ActorDefaultMessage(self, message, (s32)value);
    }
    return 0;
}

static void LensFlareHide(LensFlare* self) {
    s32 i;

    for (i = 0; i < kSpots; i++) {
        if (self->mPrims[i] != NULL) {
            self->mPrims[i]->mFlags |= kHidden;
        }
    }
}

static void LensFlareShow(LensFlare* self) {
    s32 i;

    for (i = 0; i < kSpots; i++) {
        if (self->mPrims[i] != NULL) {
            self->mPrims[i]->mFlags &= ~kHidden;
        }
    }
}

static void LensFlareUpdate(LensFlare* self) {
    Vec4 seen;
    f32 toX, toY, x, y, fromX, fromY;
    f32 alpha = 24.0f;
    s32 i;

    ViewCamera(0);
    if (self->mGoes != 0) {
        self->mShown -= self->mSpeed * (gFrameTicks + 1);
        if (self->mShown < 0.0f) {
            self->mShown = 0.0f;
        }
    } else {
        self->mShown += self->mSpeed * (gFrameTicks + 1);
        if (self->mShown > 1.0f) {
            self->mShown = 1.0f;
        }
    }
    TransformSet(&gChannels[0].mWorldToScreen);
    TransformPoints(&self->mPlace, &seen, 1);
    x = seen.x / seen.w;
    y = seen.y / seen.w;
    fromX = AbsF(x);
    fromY = AbsF(y);
    if (seen.z < seen.w || fromX > 1.4f || fromY > 1.4f) {
        LensFlareHide(self);
        return;
    }
    toX = 52.0f / gChannels[0].mZoom;
    toY = 52.0f / (1.1666666f * gChannels[0].mWidth / gChannels[0].mHeight) / gChannels[0].mZoom;
    fromX -= 1.1f;
    if (fromX > 0.0f) {
        alpha = 24.0f - 24.0f * fromX / 0.3f;
    }
    fromY -= 1.1f;
    if (fromY > 0.0f) {
        alpha = 24.0f - 24.0f * fromY / 0.3f;
    }
    if (alpha <= 0.0f) {
        LensFlareHide(self);
        return;
    }
    LensFlareShow(self);
    for (i = 0; i < kSpots; i++) {
        Vec4* point;
        PrimVertex* vertex;
        f32 at[2];

        self->mPrims[i]->mBuffer ^= 1;
        at[0] = -x * sFlareSpots[i].mAt + x;
        at[1] = -y * sFlareSpots[i].mAt + y;
        point = self->mPrims[i]->mPoints[self->mPrims[i]->mBuffer];
        vertex = self->mPrims[i]->mVertices[self->mPrims[i]->mBuffer];
        point[0].x = toX * (at[0] - sFlareSpots[i].mWidth);
        point[0].y = toY * (at[1] - sFlareSpots[i].mHeight);
        point[0].z = -52.0f;
        point[1].x = toX * (at[0] + sFlareSpots[i].mWidth);
        point[1].y = toY * (at[1] - sFlareSpots[i].mHeight);
        point[1].z = -52.0f;
        point[2].x = toX * (at[0] - sFlareSpots[i].mWidth);
        point[2].y = toY * (at[1] + sFlareSpots[i].mHeight);
        point[2].z = -52.0f;
        point[3].x = toX * (at[0] + sFlareSpots[i].mWidth);
        point[3].y = toY * (at[1] + sFlareSpots[i].mHeight);
        point[3].z = -52.0f;
        vertex[0].a = alpha * self->mShown;
        vertex[1].a = alpha * self->mShown;
        vertex[2].a = alpha * self->mShown;
        vertex[3].a = alpha * self->mShown;
    }
}

static void LensFlareEnd(LensFlare* self) {
    s32 i;

    for (i = 0; i < kSpots; i++) {
        if (self->mPrims[i] != NULL) {
            PrimDelete(self->mPrims[i]);
        }
    }
}

static s32 LensFlareMake(LensFlare* self) {
    s32 i;

    for (i = 0; i < kSpots; i++) {
        Texture* texture;
        Prim* prim;
        PrimVertex* vertices0;
        PrimVertex* vertices1;
        Vec4* points0;
        Vec4* points1;
        s32 k;
        s32 u[2], v[2];

        texture = TextureFind(sFlareTextures[i]);
        if (texture == NULL) {
            return -1;
        }
        self->mPrims[i] = prim = PrimNew(kPrimStrip | kPrimInView | 0x10000 | kPrimTextured | kPrimBlended, 1, 4, 0);
        if (prim == NULL) {
            return -1;
        }
        prim->mFlags |= kHidden;
        PrimSetTexture(prim, texture);
        prim->mAlpha = 0x48;
        points0 = prim->mPoints[0];
        points1 = prim->mPoints[1];
        vertices0 = prim->mVertices[0];
        vertices1 = prim->mVertices[1];
        u[0] = 0;
        v[0] = 0;
        u[1] = 0x1000;
        v[1] = 0x1000;
        for (k = 0; k < 4; k++) {
            *points0 = lbl_7F493220;
            *points1 = lbl_7F493220;
            vertices0->u = vertices1->u = u[k & 1];
            vertices0->v = vertices1->v = v[k >> 1];
            vertices0->mFlags = vertices1->mFlags = k < 2 ? 0x8FFF : 0xFFF;
            vertices0->q = vertices1->q = 0x1000;
            vertices0->r = vertices1->r = 0x80;
            vertices0->g = vertices1->g = 0x80;
            vertices0->b = vertices1->b = 0x80;
            vertices0->a = vertices1->a = 0x18;
            points0++;
            points1++;
            vertices0++;
            vertices1++;
        }
    }
    return 0;
}

static s32 LensFlareInit(LensFlare* self, Vec4* place) {
    self->mPlace = *place;
    if (LensFlareMake(self) != 0) {
        return -1;
    }
    self->mShown = 1.0f;
    return 0;
}

void* fn_7F21B4A8(s32 name, Vec4* place) {
    LensFlare* self;

    self = ActorNew(9, 0x1000, sizeof(LensFlare), 0);
    if (self != NULL) {
        ActorSetFuncs(self, (ActorFunc)LensFlareUpdate, (ActorFunc)LensFlareEnd);
        self->mActor.mFlags |= 0x80;
        self->mActor.mSibling = NULL;
        self->mActor.mOwner = NULL;
        self->mActor.mChild = NULL;
        self->mActor.mMessage = ActorDefaultMessage;
        self->mName = name;
        if (LensFlareInit(self, place) < 0) {
            ActorEnd(self);
            return NULL;
        }
        ActorSetMessage(self, (ActorMessageFunc)LensFlareMessage);
    }
    return self;
}
