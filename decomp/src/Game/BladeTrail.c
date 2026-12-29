#include "Engine/Actor.h"
#include "Engine/Message.h"
#include "Engine/Prim.h"
#include "Engine/Transform.h"
#include "Game/BladeTrail.h"
#include "Runtime/String.h"
#include "Sdk/MTX.h"

/* The trail behind an edge that moves with a matrix (a blade, by its points; a guess): one strip for each of the last frames. In a strip the edge
   goes in 16 steps along a curve from where it was to where it is, and gets darker. */

enum { kSteps = 16, kStripPoints = 2 * (kSteps + 1), kMostStrips = 15 };

typedef struct BladeTrail {
    Actor mActor;                   /* 0x00 */
    s32 mName;                      /* 0x30  0: it gets no messages */
    u8 x34_[0xC];
    Matrix* mMatrix;                /* 0x40 */
    Vec4 mEdge[2];                  /* 0x44  its ends, seen from there */
    Vec4 mNow[2];                   /* 0x64  where they are, */
    Vec4 mBefore[2];                /* 0x84  were in the last frame, */
    Vec4 mWay[2];                   /* 0xA4  and how they moved then */
    s32 mCount;                     /* 0xC4  strips */
    f32 mAlpha;                     /* 0xC8 */
    f32 mAlphaStep;                 /* 0xCC */
    s32 mFrames;                    /* 0xD0  so long it changes */
    Prim* mPrim;                    /* 0xD4 */
    f32 mAlphas[1];                 /* 0xD8  at the new end of each strip; NewBladeTrail has room for four times as many as there are */
} BladeTrail;
CHECK_OFFSETOF(BladeTrail, mAlphas, 0xD8);

static void BladeTrailReadMessages(BladeTrail* self) {
    Message* message;
    s32 count, i;

    if (self->mName == 0) {
        return;
    }
    count = MessagesFor(self->mName, &message);
    for (i = 0; i < count; i++) {
        switch (message->mWords[0]) {
        case 0:
            self->mFrames = message->mWords[2];
            if (self->mFrames != 0) {
                self->mAlphaStep = (message->mWords[1] * 2 - self->mAlpha) / self->mFrames;
            }
            break;
        }
        message++;
    }
}

static void BladeTrailUpdate(BladeTrail* self) {
    Prim* prim = self->mPrim;
    s32 count = self->mCount;
    Vec4* point;
    PrimVertex* vertex;
    f32* alphas = self->mAlphas;
    Vec4 wayBefore[2];
    Vec4 way[2];
    Vec4 partBefore, part;
    s32 buffer, i, k, first;
    f32 alpha, t, square, step;

    BladeTrailReadMessages(self);
    if (self->mFrames > 0) {
        self->mAlpha += self->mAlphaStep;
        self->mFrames--;
    }
    alpha = self->mAlpha;
    PrimUseTexture(prim, gTextureSet);
    prim->mBuffer ^= 1;
    buffer = self->mPrim->mBuffer;
    vertex = prim->mVertices[buffer];
    point = prim->mPoints[buffer];
    memcpy(vertex, (PrimVertex*)prim->mVertices[1 - buffer] + (count - 1) * kStripPoints, kStripPoints * sizeof(PrimVertex));
    for (i = 1; i < count; i++) {
        alphas[i] = alphas[i - 1] - alpha / count;
        if (alphas[i] < 0.0f) {
            alphas[i] = 0.0f;
        }
    }
    alphas[0] = alpha;
    TransformSet(self->mMatrix);
    TransformPoints(self->mEdge, self->mNow, 2);
    PSVEC4Subtract(&self->mNow[0], &self->mBefore[0], &way[0]);
    PSVEC4Subtract(&self->mNow[1], &self->mBefore[1], &way[1]);
    PSVEC4Scale(&self->mWay[0], &wayBefore[0], 0.75f);
    PSVEC4Scale(&self->mWay[1], &wayBefore[1], 0.75f);
    step = (alphas[1] - alphas[0]) / 16.0f;
    point[2 * kSteps] = self->mBefore[0];
    point[2 * kSteps + 1] = self->mBefore[1];
    first = alpha;
    vertex[0].a = first;
    vertex[1].a = first;
    alpha -= step;
    if (alpha < 0.0f) {
        alpha = 0.0f;
    }
    vertex += 2;
    point += 2 * (kSteps - 1);
    for (i = 1; i < kSteps; i++) {
        t = i / 16.0f;
        square = t * t;
        PSVEC4Scale(&way[0], &part, square);
        t *= 1.0f - t;
        PSVEC4Scale(&wayBefore[0], &partBefore, t);
        PSVEC4Add(&partBefore, &part, &point[0]);
        PSVEC4Add(&point[0], &self->mBefore[0], &point[0]);
        PSVEC4Scale(&way[1], &part, square);
        PSVEC4Scale(&wayBefore[1], &partBefore, t);
        PSVEC4Add(&partBefore, &part, &point[1]);
        PSVEC4Add(&point[1], &self->mBefore[1], &point[1]);
        vertex[1].a = vertex[0].a = (s32)alpha;
        alpha -= step;
        if (alpha < 0.0f) {
            alpha = 0.0f;
        }
        vertex += 2;
        point -= 2;
    }
    point[0] = self->mNow[0];
    point[1] = self->mNow[1];
    vertex[0].a = alphas[1];
    vertex[1].a = alphas[1];
    vertex += 2;
    for (i = 1; i < count; i++) {
        alpha = alphas[i];
        step = (alphas[i - 1] - alphas[i]) / 16.0f;
        for (k = 0; k < kStripPoints; k++) {
            vertex->a = alpha;
            if (k & 1) {
                alpha -= step;
            }
            if (alpha < 0.0f) {
                alpha = 0.0f;
            }
            vertex++;
        }
    }
    PSVEC4Subtract(&self->mNow[0], &self->mBefore[0], &self->mWay[0]);
    PSVEC4Subtract(&self->mNow[1], &self->mBefore[1], &self->mWay[1]);
    self->mBefore[0] = self->mNow[0];
    self->mBefore[1] = self->mNow[1];
}

static void BladeTrailEnd(BladeTrail* self) {
    if (self->mPrim != NULL) {
        PrimDelete(self->mPrim);
    }
}

/* color: a quarter of what is drawn; its last byte isn't used. */
static s32 BladeTrailMakePrim(BladeTrail* self, s32 count, s32 color, s32 name) {
    Prim* prim;
    Texture* texture;
    Vec4* point;
    PrimVertex* vertex;
    s32 x, y, height, width;
    s32 i, k;
    s32 v[2];

    texture = TextureFind(name);
    if (texture == NULL) {
        return -1;
    }
    prim = self->mPrim = PrimNew(0xB0002, count, kStripPoints, 0);
    if (prim == NULL) {
        return -1;
    }
    point = prim->mPoints[0];
    vertex = prim->mVertices[0];
    PrimSetTexture(prim, texture);
    prim->mAlpha = 0x48;
    prim->mHidden |= 0xE000;
    TextureSize(&width, &height, &x, &y, texture);
    v[0] = 0;
    v[1] = 0x1000;
    for (i = 0; i < count; i++) {
        f32 alpha, u;

        u = (f32)i / count;
        alpha = 128.0f - 128.0f * i / count;
        for (k = 0; k < kStripPoints; k++) {
            *point = self->mNow[k & 1];
            vertex->r = ((color & 0xFF000000) >> 24) * 4;
            vertex->g = ((color & 0xFF0000) >> 16) * 4;
            vertex->b = ((color & 0xFF00) >> 8) * 4;
            vertex->a = (s32)alpha;
            vertex->q = 0x1000;
            vertex->mFlags = k < 2 ? 0x8FFF : 0xFFF;
            vertex->u = (s32)(4096.0f * u);
            vertex->v = v[k & 1];
            if (k & 1) {
                u += 1.0f / (count * kSteps);
                alpha -= 128.0f / (count * kSteps);
                if (alpha < 0.0f) {
                    alpha = 0.0f;
                }
            }
            point++;
            vertex++;
        }
    }
    memcpy(prim->mPoints[1], prim->mPoints[0], count * (kStripPoints * sizeof(Vec4)));
    memcpy(prim->mVertices[1], prim->mVertices[0], count * (kStripPoints * sizeof(PrimVertex)));
    return 0;
}

static Vec4 sEdge1[2] = {{10.0f, -118.0f, 75.0f, 0.0f}, {13.454841f, -501.86554f, 834.20013f, 0.0f}};
static Vec4 sEdge2[2] = {{12.0f, -100.0f, 80.0f, 0.0f}, {-38.0f, -278.0f, 690.0f, 0.0f}};
static Vec4 sEdge3[2] = {{18.0f, -135.0f, 87.0f, 0.0f}, {18.0f, -320.0f, 800.0f, 0.0f}};
static Vec4 sEdge4[2] = {{-18.0f, -135.0f, 87.0f, 0.0f}, {-18.0f, -285.0f, 607.0f, 0.0f}};
static Vec4 sEdge5[2] = {{18.0f, -102.0f, 60.0f, 0.0f}, {18.0f, -102.0f, 253.0f, 0.0f}};
static Vec4 sEdge6[2] = {{10.0f, -137.0f, 66.0f, 0.0f}, {10.0f, -474.0f, 852.0f, 0.0f}};

static Vec4* sEdges[6] = {sEdge1, sEdge2, sEdge3, sEdge4, sEdge5, sEdge6};
static s32 sTextures[6] = {0x8691EE, 0x8691EE, 0x6FFBF1, 0x6FFBF1, 0x6FFBF1, 0x8691EE};
static s32 sColors[6] = {0x08141CFF, 0x102834FF, 0x2060C400, 0x2060C400, (s32)0xADB6DD00, 0x040A0E00};

void* NewBladeTrail(s32 name, Matrix* matrix, s32 kind, s32 count) {
    BladeTrail* self;
    Vec4* edge;
    s32 texture, color;

    if (count > kMostStrips) {
        return NULL;
    }
    self = ActorNew(9, kActorNoLowMemory, 0xD8 + count * sizeof(Vec4), 0);
    if (self != NULL) {
        ActorSetFuncs(self, (ActorFunc)BladeTrailUpdate, (ActorFunc)BladeTrailEnd);
        self->mActor.mFlags |= 0x80;
        self->mActor.mSibling = NULL;
        self->mActor.mOwner = NULL;
        self->mActor.mChild = NULL;
        self->mActor.mMessage = ActorDefaultMessage;
        self->mName = name;
        self->mMatrix = matrix;
        edge = sEdges[kind];
        self->mEdge[0] = edge[0];
        self->mEdge[1] = edge[1];
        TransformSet(self->mMatrix);
        TransformPoints(self->mEdge, self->mNow, 2);
        self->mBefore[0] = self->mNow[0];
        self->mBefore[1] = self->mNow[1];
        texture = sTextures[kind];
        color = sColors[kind];
        self->mWay[0] = lbl_7F493220;
        self->mWay[1] = lbl_7F493220;
        self->mCount = count;
        self->mAlpha = 200.0f;
        if (BladeTrailMakePrim(self, count, color, texture) < 0) {
            ActorEnd(self);
            return NULL;
        }
    }
    return self;
}
