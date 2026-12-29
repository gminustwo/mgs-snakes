#include "Engine/Actor.h"
#include "Engine/Prim.h"
#include "Engine/Transform.h"
#include "Game/HeadMarks.h"

/* A picture over a head for eight frames, as when somebody is startled (a guess). Its file has three pictures side by side. */

enum { kPictures = 3, kFrames = 8 };

typedef struct HeadFlash {
    Actor mActor;                   /* 0x00 */
    Prim* mPrim;                    /* 0x30 */
    Matrix* mMatrix;                /* 0x34 */
    s16 mLeft[kPictures];           /* 0x38  where each picture begins, 4096 = all three */
    s16 mRight[kPictures];          /* 0x3E */
    s16 mTime;                      /* 0x44 */
    s16 x46_;
} HeadFlash;
CHECK_SIZEOF(HeadFlash, 0x48);

static Vec4 sCorners[4] = {
    {-100.0f, 12.5f, 124.5f, 1.0f}, {100.0f, 12.5f, 124.5f, 1.0f}, {-100.0f, 62.5f, 124.5f, 1.0f}, {100.0f, 62.5f, 124.5f, 1.0f}
};

static void HeadFlashUpdate(HeadFlash* self) {
    Vec4* points;
    PrimVertex* vertices;

    self->mPrim->mFlags &= ~0x3000;
    PrimUseTexture(self->mPrim, gTextureSet);
    self->mPrim->mBuffer ^= 1;
    points = self->mPrim->mPoints[self->mPrim->mBuffer];
    vertices = self->mPrim->mVertices[self->mPrim->mBuffer];
    TransformSet(self->mMatrix);
    TransformPoints(sCorners, points, 4);
    if (self->mTime == 2 || self->mTime == 3) {
        vertices[0].u = self->mLeft[1];
        vertices[1].u = self->mRight[1];
        vertices[2].u = self->mLeft[1];
        vertices[3].u = self->mRight[1];
    } else if (self->mTime == 4 && self->mTime == 5) {      /* never: the third picture isn't seen */
        vertices[0].u = self->mLeft[2];
        vertices[1].u = self->mRight[2];
        vertices[2].u = self->mLeft[2];
        vertices[3].u = self->mRight[2];
    }
    if (++self->mTime >= kFrames) {
        self->mPrim->mFlags |= 0x3000;
        ActorEnd(self);
    }
}

static void HeadFlashEnd(HeadFlash* self) {
    if (self->mPrim != NULL) {
        PrimDelete(self->mPrim);
    }
}

static s32 HeadFlashInit(HeadFlash* self) {
    Prim* prim;
    Texture* texture;
    PrimVertex* vertex;
    PrimVertex* other;
    s32 size, i;
    s32 width, x;

    self->mTime = 0;
    self->x46_ = 0;
    if (self->mMatrix == NULL) {
        return -1;
    }
    if ((prim = self->mPrim = PrimNew(0xB0002, 1, 4, 0)) == NULL) {
        return -1;
    }
    texture = TextureFind(0x8DEC03);
    if (texture == NULL) {
        return -1;
    }
    PrimSetTexture(prim, texture);
    prim->mAlpha = 0x44;
    size = 1 << ((texture->mTex0 >> 26) & 0xF);
    TextureSize(&width, NULL, &x, NULL, texture);
    width /= kPictures;
    self->mLeft[0] = 4096.0f * ((0.5f + x) / size);
    self->mLeft[1] = 4096.0f * ((0.5f + (x + width)) / size);
    self->mLeft[2] = 4096.0f * ((0.5f + (x + width * 2)) / size);
    self->mRight[0] = 4096.0f * (((x + width) - 0.5f) / size);
    self->mRight[1] = 4096.0f * (((x + width * 2) - 0.5f) / size);
    self->mRight[2] = 4096.0f * (((x + width * 3) - 0.5f) / size);
    TransformSet(self->mMatrix);
    TransformPoints(sCorners, prim->mPoints[0], 4);
    TransformPoints(sCorners, prim->mPoints[1], 4);
    vertex = prim->mVertices[0];
    other = prim->mVertices[1];
    for (i = 0; i < 4; i++) {
        vertex->u = i & 1 ? self->mRight[0] : self->mLeft[0];
        vertex->v = i >> 1 & 1 ? 0 : 0x1000;
        vertex->mFlags = i < 2 ? 0x8FFF : 0xFFF;
        vertex->q = 0x1000;
        vertex->r = 0xA4;
        vertex->g = 0xA4;
        vertex->b = 0x70;
        vertex->a = 0x80;
        *other = *vertex;
        vertex++;
        other++;
    }
    return 0;
}

void* fn_7F227E18(Matrix* at) {
    HeadFlash* self = ActorNew(9, kActorNoLowMemory, sizeof(HeadFlash), 0);

    if (self != NULL) {
        self->mMatrix = at;
        ActorSetFuncs(self, (ActorFunc)HeadFlashUpdate, (ActorFunc)HeadFlashEnd);
        self->mActor.mFlags |= 0x80;
        self->mActor.mSibling = NULL;
        self->mActor.mOwner = NULL;
        self->mActor.mChild = NULL;
        self->mActor.mMessage = ActorDefaultMessage;
        if (HeadFlashInit(self) < 0) {
            ActorEnd(self);
            return NULL;
        }
    }
    return self;
}
