#include "Engine/Actor.h"
#include "Engine/Channel.h"
#include "Engine/Math.h"
#include "Engine/Matrix.h"
#include "Engine/Prim.h"
#include "Engine/Texture.h"
#include "Engine/Transform.h"
#include "Engine/Vector.h"
#include "Game/ClaymoreBlast.h"
#include "Game/Ground.h"
#include "Runtime/String.h"

/* The light of a Claymore while Snake holds it: four lines that open before it, on which a texture runs to and fro. */

enum { kPoints = 8 };

typedef struct ClaymoreBeam {
    Actor mActor;                   /* 0x00 */
    Prim* mPrim;                    /* 0x30 */
    Texture* mTexture;              /* 0x34 */
    Matrix* mHand;                  /* 0x38 */
    s32* mIsShown;                  /* 0x3C  its owner's, 0: hidden */
    f32 mScroll;                    /* 0x40  0 to 1 */
    s32 mSpeed;                     /* 0x44  -1 to 2 */
} ClaymoreBeam;
CHECK_SIZEOF(ClaymoreBeam, 0x48);

static Vec4 sOffset = {-15.0f, -200.0f, 0.0f, 0.0f};

static Vec4 sPoints[kPoints] = {
    {-90.0f, -90.0f, 90.0f, 0.0f},
    {-1025.0f, -350.0f, 750.0f, 0.0f},
    {-90.0f, -90.0f, -50.0f, 0.0f},
    {-1025.0f, -350.0f, -50.0f, 0.0f},
    {-90.0f, 90.0f, 90.0f, 0.0f},
    {-1025.0f, 350.0f, 750.0f, 0.0f},
    {-90.0f, 90.0f, -50.0f, 0.0f},
    {-1025.0f, 350.0f, -50.0f, 0.0f}
};

static void ClaymoreBeamPlace(ClaymoreBeam* self) {
    Matrix at;
    Matrix turn;
    Angles tilt = {0, 0, 0x155, 0};
    Matrix* hand = self->mHand;

    at = *hand;
    MatrixSetPlace(&lbl_7F493220, &at);
    TransformMake(&lbl_7F493220, &tilt);
    TransformGet2(&turn);
    PSMTX44Concat(&turn, &at, &at);
    MatrixSetPlace(&hand->mRow[3], &at);
    TransformSet(&at);
    TransformMove(&sOffset);
    TransformGetTurned(&self->mPrim->mMatrix);
    PrimUseTexture(self->mPrim, lbl_80580AA8);
}

/* Each line has another quarter of the way more behind it; the texture turns back at its ends. */
static void ClaymoreBeamScroll(ClaymoreBeam* self) {
    PrimVertex* vertices = self->mPrim->mVertices[self->mPrim->mBuffer];
    f32 v = self->mScroll;
    f32 step = 1.0f;
    s32 i;

    for (i = 0; i < kPoints / 2; i++) {
        vertices[i * 2].v = vertices[i * 2 + 1].v = 4096.0f * v;
        v += 0.25f * step;
        if (v >= 1.0f) {
            v = 1.0f - (v - 1.0f);
            step = -1.0f;
        } else if (v < 0.0f) {
            v = -v;
            step = 1.0f;
        }
    }
    self->mScroll += 1.0f / 256.0f * self->mSpeed;
    if (self->mScroll >= 1.0f) {
        self->mScroll = 1.0f - (self->mScroll - 1.0f);
        self->mSpeed = rand() % 2 - 1;
    } else if (self->mScroll < 0.0f) {
        self->mScroll = -self->mScroll;
        self->mSpeed = rand() % 2 + 1;
    }
}

static void ClaymoreBeamUpdate(ClaymoreBeam* self) {
    if (*self->mIsShown == 0) {
        self->mPrim->mFlags |= 0x3000;
        return;
    }
    self->mPrim->mBuffer ^= 1;
    self->mPrim->mFlags &= ~0x3000;
    ClaymoreBeamScroll(self);
    ClaymoreBeamPlace(self);
}

static void ClaymoreBeamEnd(ClaymoreBeam* self) {
    PrimDelete(self->mPrim);
}

static s32 ClaymoreBeamInit(ClaymoreBeam* self, Matrix* hand, s32* isShown) {
    Prim* prim;
    Texture* texture;
    PrimVertex* vertices;
    Vec4* points;
    s32 i, buffer;

    prim = self->mPrim = PrimNew(kPrimBlended2 | 0x10000 | kPrimTextured | kPrimLines, 1, kPoints, 0);
    if (prim == NULL) {
        return -1;
    }
    texture = self->mTexture = TextureFind(0x67A570);
    PrimSetTexture(prim, texture);
    prim->mAlpha = 0x48;
    for (buffer = 0; buffer < 2; buffer++) {
        vertices = prim->mVertices[buffer];
        points = prim->mPoints[buffer];
        for (i = 0; i < kPoints; i++) {
            if (i & 1) {
                vertices[i].u = 0x1000;
                vertices[i].v = 0;
                vertices[i].mFlags = 0xFFF;
            } else {
                vertices[i].u = 0;
                vertices[i].v = 0;
                vertices[i].mFlags = 0x8FFF;
            }
            vertices[i].r = 0x20;
            vertices[i].g = 0x20;
            vertices[i].b = 0x20;
            vertices[i].a = 0x60;
            vertices[i].q = 0x1000;
            points[i] = sPoints[i];
        }
    }
    self->mScroll = 0.0f;
    self->mSpeed = 1;
    self->mHand = hand;
    self->mIsShown = isShown;
    ClaymoreBeamPlace(self);
    prim->mFlags |= 0x3000;
    return 0;
}

void* fn_7F2591B0(Matrix* hand, s32* isShown) {
    ClaymoreBeam* self = ActorNew(5, 0x2000, sizeof(ClaymoreBeam), 0x18);

    if (self != NULL) {
        ActorSetFuncs(self, (ActorFunc)ClaymoreBeamUpdate, (ActorFunc)ClaymoreBeamEnd);
        self->mActor.mFlags |= 0x80;
        self->mActor.mSibling = NULL;
        self->mActor.mOwner = NULL;
        self->mActor.mChild = NULL;
        self->mActor.mMessage = ActorDefaultMessage;
        if (ClaymoreBeamInit(self, hand, isShown) < 0) {
            ActorEnd(self);
            return NULL;
        }
    }
    return self;
}
