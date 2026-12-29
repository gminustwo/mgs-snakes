#include "Engine/Actor.h"
#include "Engine/Prim.h"
#include "Engine/Texture.h"
#include "Engine/Transform.h"
#include "Game/Ninja.h"

/* What the ninja's sword draws in the air: a strip for each of the last eight frames, from where the blade was to where it is, the older
 * ones darker. */

enum { kTrailSteps = 8 };

typedef struct NinjaTrail {
    ActorListEnd mActor;            /* 0x000  as much as an actor that has no owner needs */
    s32 mMap;                       /* 0x020 */
    Prim* mPrim;                    /* 0x024 */
    Texture* mTexture;              /* 0x028 */
    Matrix* mSword;                 /* 0x02C */
    Vec4 mBlade[2];                 /* 0x030  both ends, seen from mSword */
    s32* mShown;                    /* 0x050  Ninja.mSwordShown */
    u8 x54_[4];
    Vec4 mPlaces[kTrailSteps][4];   /* 0x058  the blade, and the blade of the frame before */
    s32 mNow;                       /* 0x258  the newest of them */
    s32 x25c_;
} NinjaTrail;
CHECK_SIZEOF(NinjaTrail, 0x260);

static void NinjaTrailMove(NinjaTrail* self) {
    s32 last = self->mNow;
    Vec4* points = self->mPrim->mPoints[self->mPrim->mBuffer];
    s32 now, i, k;

    if ((self->mNow = last + 1) >= kTrailSteps) {
        self->mNow = 0;
    }
    now = self->mNow;
    TransformSet(self->mSword);
    TransformPoints(self->mBlade, self->mPlaces[now], 2);
    self->mPlaces[now][2] = self->mPlaces[last][0];
    self->mPlaces[now][3] = self->mPlaces[last][1];
    for (i = 0; i < kTrailSteps; i++) {
        for (k = 0; k < 4; k++) {
            points[i * 4 + k].x = self->mPlaces[i][k].x;
            points[i * 4 + k].y = self->mPlaces[i][k].y;
            points[i * 4 + k].z = self->mPlaces[i][k].z;
            points[i * 4 + k].w = self->mPlaces[i][k].w;
        }
    }
}

static void NinjaTrailColor(NinjaTrail* self) {
    s32 i;
    s32 red, green, blue;
    PrimVertex* vertices;
    PrimVertex* vertex;
    s32 step;
    s32 r, g, b;

    if (*self->mShown == 2) {
        red = 55;
        green = 192;
        blue = 155;
    } else {
        red = 28;
        green = 96;
        blue = 78;
    }
    vertices = self->mPrim->mVertices[self->mPrim->mBuffer];
    for (i = 0; i < kTrailSteps; i++) {
        step = self->mNow - i;
        if (step < 0) {
            step += kTrailSteps;
        }
        vertex = &vertices[step * 4];
        r = red - i * 32;
        if (r < 0) {
            r = 0;
        }
        g = green - i * 32;
        if (g < 0) {
            g = 0;
        }
        b = blue - i * 32;
        if (b < 0) {
            b = 0;
        }
        vertex[0].r = r;
        vertex[0].g = g;
        vertex[0].b = b;
        vertex[1].r = 0;
        vertex[1].g = 0;
        vertex[1].b = 0;
        r = red - (i + 1) * 32;
        if (r < 0) {
            r = 0;
        }
        g = green - (i + 1) * 32;
        if (g < 0) {
            g = 0;
        }
        b = blue - (i + 1) * 32;
        if (b < 0) {
            b = 0;
        }
        vertex[2].r = r;
        vertex[2].g = g;
        vertex[2].b = b;
        vertex[3].r = 0;
        vertex[3].g = 0;
        vertex[3].b = 0;
    }
}

static void NinjaTrailUpdate(void* actor) {
    NinjaTrail* self = actor;

    MapSetCurrent(self->mMap);
    self->mPrim->mBuffer ^= 1;
    NinjaTrailMove(self);
    NinjaTrailColor(self);
    if (*self->mShown > 0) {
        self->mPrim->mFlags &= ~0x3000;
    } else {
        self->mPrim->mFlags |= 0x3000;
    }
}

/* One corner of a step in both buffers. */
#define CORNER(n, light, tu, tv, flags)                                             \
    vertices1[n].r = vertices0[n].r = red light;                                    \
    vertices1[n].g = vertices0[n].g = green light;                                  \
    vertices1[n].b = vertices0[n].b = blue light;                                   \
    vertices1[n].a = vertices0[n].a = 255;                                          \
    vertices1[n].mFlags = vertices0[n].mFlags = flags;                              \
    vertices1[n].q = vertices0[n].q = 0x1000;                                       \
    vertices0[n].u = tu;                                                            \
    vertices0[n].v = tv;                                                            \
    vertices1[n].u = tu;                                                            \
    vertices1[n].v = tv

static void NinjaTrailMakeVertices(Prim* prim, Texture* texture, s32 r5, s32 red, s32 green, s32 blue) {
    PrimVertex* vertices0 = prim->mVertices[0];
    PrimVertex* vertices1 = prim->mVertices[1];
    s32 i;

    for (i = 0; i < kTrailSteps; i++) {
        CORNER(0, + 100, 0, 0, 0x8FFF);
        CORNER(1, + 100, 0x1000, 0, 0x8FFF);
        CORNER(2, - 100, 0, 0x1000, 0xFFF);
        CORNER(3, - 100, 0x1000, 0x1000, 0xFFF);
        vertices0 += 4;
        vertices1 += 4;
    }
}

static s32 NinjaTrailInit(NinjaTrail* self, Matrix* sword, Vec4* tip, Vec4* hilt, s32* shown) {
    Texture* texture;

    self->mSword = sword;
    self->mBlade[0] = *tip;
    self->mBlade[1] = *hilt;
    self->mShown = shown;
    self->mPrim = PrimNew(0xB0002, kTrailSteps, 4, 0);
    if (self->mPrim == NULL) {
        return -1;
    }
    self->mTexture = texture = TextureFind(0x8AADA9);
    if (texture == NULL) {
        return -1;
    }
    PrimSetTexture(self->mPrim, self->mTexture);
    self->mPrim->mAlpha = 0x48;
    NinjaTrailMakeVertices(self->mPrim, texture, 1, 128, 128, 128);
    self->mMap = gCurrentMap;
    self->x25c_ = 0;
    self->mNow = 0;
    return 0;
}

static void NinjaTrailEnd(void* actor) {
    PrimDelete(((NinjaTrail*)actor)->mPrim);
}

void* NewNinjaTrail(Matrix* sword, Vec4* tip, Vec4* hilt, s32* shown) {
    NinjaTrail* self = ActorNew(6, 0x2000, sizeof(NinjaTrail), 0);

    if (self != NULL) {
        ActorSetFuncs(self, NinjaTrailUpdate, NinjaTrailEnd);
        if (NinjaTrailInit(self, sword, tip, hilt, shown) < 0) {
            ActorEnd(self);
            return NULL;
        }
    }
    return self;
}
